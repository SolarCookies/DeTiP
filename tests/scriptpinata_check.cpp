// scriptpinata_check: the installed pinata script assets, as the pinata script loader gives them to the game (the native
// record pinatascript::pinatascriptAsset_s, game/pinatascript/pinatascript_callback_types.h), against what stage 1 reads
// from the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/scriptpinata.cpp, the loader assets/loaders/scriptpinata.cpp).
//
// Stage 1's script system steps a script's commands in place: each command's opcode (+4), the next command at the
// opcode's size on (the opcode table at 0x82BBBA08), until the command of opcode 0. Each handler reads its command as
// the record its opcode names, each member at its offset. The native records keep those offsets, so for every pinata
// script asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through
// debug_hash.bin) with the installer's caff reader, steps it as stage 1 does, loads content/scriptpinata/<name>.json
// through the loader, and compares each command with the loader's command of the same place: its opcode, then every
// byte of its record past the header where stage 1 reads them (words and floats by their bits, an aid as its eight
// bytes, a text as strncpy copies it: up to its zero within its room, the rest zero), and that the loader's commands end
// with the end command where the pack's do. The size word (+0), which no handler reads, is not compared.
//
// Usage: scriptpinata_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no pinata script assets.

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/pinatascript/pinatascript_callback_types.h"
#include "game/pinatascript/pinatascript_opcode_names.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderScriptpinata;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace ps = detip::native::pinatascript;

constexpr int kSkipped = 77;
constexpr uint32_t kHeadBytes = 8;
constexpr uint32_t kAidBytes = 8;

// The retail opcode sizes (0x82BBBA08), by opcode.
constexpr uint32_t kOpcodeBytes[] = {
    8, 40, 40, 40, 40, 48, 152, 8, 48, 248, 48, 48, 48, 48, 40, 104, 48, 104, 16, 248,                // 0 to 19
    24, 32, 8, 144, 16, 40, 80, 56, 48, 8, 40, 8, 16, 24, 8, 8, 40, 48, 16, 16,                       // 20 to 39
    40, 8, 16, 16, 48, 8, 8, 8, 40, 16, 24, 8, 16, 8, 152, 16, 272, 16, 48, 8,                        // 40 to 59
    16, 56, 8, 40, 40, 16, 16, 8, 8, 16, 16, 8, 32, 48, 56, 56, 16, 16, 8, 8,                         // 60 to 79
    8, 16, 8, 16, 24, 16, 16, 24, 24, 16, 24, 16, 8, 8, 40, 16, 8, 16, 32, 16,                        // 80 to 99
    24, 16, 16, 8, 40, 8, 8, 8, 16, 16, 144, 136, 40, 24, 16, 40, 280, 32, 16,                        // 100 to 118
};
static_assert(std::size(kOpcodeBytes) == std::size(ps::kPinataScriptOpcodeNames));
static_assert(sizeof(ps::pinatascriptCommand_s) >= 280);

// A member stage 1 reads as bytes rather than words: a text (up to its zero within its room) or an aid.
struct Span {
  uint32_t at;
  uint32_t bytes;
  bool text;
};

#define TEXT_OF(member) Span{static_cast<uint32_t>(offsetof(ps::pinatascriptCommand_s, member)), static_cast<uint32_t>(sizeof(std::declval<ps::pinatascriptCommand_s&>().member)), true}
#define AID_OF(member) Span{static_cast<uint32_t>(offsetof(ps::pinatascriptCommand_s, member)), kAidBytes, false}

// The texts and aids of an opcode's record (its handler's), from the native records' own offsets.
std::vector<Span> SpansOf(uint32_t code) {
  switch (code) {
    case 1: case 2: case 3: case 4: case 14: case 25: case 30: case 63: case 64: case 94: case 104: case 112: return {TEXT_OF(name.name)};
    case 5: case 8: case 10: case 11: case 12: case 13: case 16: case 28: case 44: return {TEXT_OF(nameWords.name)};
    case 6: return {TEXT_OF(triggerCharacter.name), AID_OF(triggerCharacter.line), TEXT_OF(triggerCharacter.speaker), TEXT_OF(triggerCharacter.subject)};
    case 9: return {TEXT_OF(addPhrase.name), TEXT_OF(addPhrase.phrase), TEXT_OF(addPhrase.strategy)};
    case 15: case 17: return {TEXT_OF(strategy.name), TEXT_OF(strategy.strategy)};
    case 19: return {TEXT_OF(talkToPlayer.name), TEXT_OF(talkToPlayer.speech), TEXT_OF(talkToPlayer.strategy)};
    case 20: case 21: return {AID_OF(targetInGroup.group)};
    case 23: return {TEXT_OF(playOneShot.cue)};
    case 26: return {TEXT_OF(avatarPlace.name)};
    case 27: return {TEXT_OF(avatarSetPosition.name)};
    case 54: return {AID_OF(cutscenePlay.cutscene), TEXT_OF(cutscenePlay.cue)};
    case 60: case 65: case 77: return {AID_OF(aidOnly.aid)};
    case 61: return {AID_OF(ifEnd.subroutine), TEXT_OF(ifEnd.label)};
    case 75: return {AID_OF(tagGroupCount.group)};
    case 110: return {TEXT_OF(playLocVideo.aid)};
    case 111: return {TEXT_OF(playVideo.name)};
    case 116: return {AID_OF(cutsceneCamera.cutscene), TEXT_OF(cutsceneCamera.cue), TEXT_OF(cutsceneCamera.caption)};
    case 117: return {AID_OF(showPip.pip)};
    default: return {};
  }
}

#undef TEXT_OF
#undef AID_OF

// One command compared: the pack's bytes beside the loader's record, member by member past the header.
uint64_t CompareCommand(const char* asset, size_t index, const uint8_t* pack, const ps::pinatascriptCommand_s& command, tests::Failures& failures) {
  const uint32_t code = command.op.code;
  const char* const name = ps::kPinataScriptOpcodeNames[code].data();
  const auto* record = reinterpret_cast<const uint8_t*>(&command);
  const std::vector<Span> spans = SpansOf(code);
  uint64_t values = 0;
  uint32_t at = kHeadBytes;
  while (at < kOpcodeBytes[code]) {
    const Span* span = nullptr;
    for (const Span& candidate : spans) {
      if (candidate.at == at) span = &candidate;
    }
    ++values;
    if (span == nullptr) {
      uint32_t got = 0;
      std::memcpy(&got, record + at, sizeof(got));
      const uint32_t want = install::LoadBigU32(pack + at);
      if (got != want) failures.Fail("%s: command %zu (%s): the word at +%u is 0x%08X, the pack's 0x%08X", asset, index, name, at, got, want);
      at += 4;
      continue;
    }
    if (span->text) {
      const size_t length = strnlen(reinterpret_cast<const char*>(pack + at), span->bytes);
      std::vector<uint8_t> want(span->bytes, 0);
      std::memcpy(want.data(), pack + at, length);
      if (std::memcmp(want.data(), record + at, span->bytes) != 0) failures.Fail("%s: command %zu (%s): the text at +%u is \"%.*s\", the pack's \"%.*s\"", asset, index, name, at, static_cast<int>(span->bytes), reinterpret_cast<const char*>(record + at), static_cast<int>(length), reinterpret_cast<const char*>(pack + at));
    } else if (std::memcmp(pack + at, record + at, kAidBytes) != 0) {
      failures.Fail("%s: command %zu (%s): the aid at +%u differs from the pack's", asset, index, name, at);
    }
    at += span->bytes;
  }
  return values;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: scriptpinata_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("scriptpinata") == 0) {
    std::printf("scriptpinata_check: skipped (no pack under %s or no pinata script assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t commands = 0, values = 0;
  uint64_t byOpcode[std::size(kOpcodeBytes)] = {};
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "scriptpinata") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (row.file.empty() || !block) {
      failures.Fail("%s: not installed or not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderScriptpinata.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto& script = *static_cast<const ps::pinatascriptAsset_s*>(loaded.data);

    // Stage 1's walk: each command its opcode's size on, to the command of opcode 0 (compared too).
    size_t at = 0, command = 0;
    for (;;) {
      if (at + kHeadBytes > block->size()) {
        failures.Fail("%s: the pack's command at +%zu runs past its %zu bytes", asset, at, block->size());
        break;
      }
      const uint32_t code = install::LoadBigU32(block->data() + at + 4);
      if (code >= std::size(kOpcodeBytes) || at + kOpcodeBytes[code] > block->size()) {
        failures.Fail("%s: the pack's command at +%zu has opcode %u", asset, at, code);
        break;
      }
      if (command >= script.commands.size()) {
        failures.Fail("%s: the loader gives %zu commands, the pack's go on at +%zu", asset, script.commands.size(), at);
        break;
      }
      const ps::pinatascriptCommand_s& mine = script.commands[command];
      ++values;
      if (mine.op.code != code) {
        failures.Fail("%s: command %zu is %s, the pack's %s", asset, command, mine.op.code < std::size(kOpcodeBytes) ? ps::kPinataScriptOpcodeNames[mine.op.code].data() : "past the table", ps::kPinataScriptOpcodeNames[code].data());
        break;
      }
      ++byOpcode[code];
      values += CompareCommand(asset, command, block->data() + at, mine, failures);
      ++command;
      if (code == 0) break;
      at += kOpcodeBytes[code];
    }
    if (command != script.commands.size()) failures.Fail("%s: the loader gives %zu commands, the pack %zu", asset, script.commands.size(), command);
    commands += command;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  uint32_t used = 0;
  for (const uint64_t count : byOpcode) used += count != 0 ? 1 : 0;
  std::printf("scriptpinata_check: %u of %u pinata script assets the same as the pack (%llu commands of %u opcodes, end commands included; %llu values compared)\n", same, assets, static_cast<unsigned long long>(commands), used, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("scriptpinata_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
