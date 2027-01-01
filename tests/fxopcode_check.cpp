// fxopcode_check: the installed fx emitter or fx particle assets, as the fxemitter and fxparticle loaders give them to
// the game (one block of fx::fxNextGenOpCode_s records, game/fx/fx_opcode_types.h), against what stage 1 reads from the
// game's own pack (docs/native_install.md 10, Adding an asset type; the converters are
// install/converters/fxemitter.cpp and fxparticle.cpp, the loaders assets/loaders/fxemitter.cpp and
// fxparticle.cpp).
//
// Stage 1's readers (the emitter parser fxNextGenEmitterOpcodeReExecEmitter, the particle program
// fxNextGenParticleOpcodeExec, meOnHit, fxNextGenEmitterFindOpcode) step through the asset's big endian stream by the
// opcode table's sizes and read each record's words at fixed offsets. So for every asset of the type in the install's
// index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the
// installer's caff reader, loads content/<type>/<name>.json through the loader, and walks both: the pack's stream as
// stage 1 steps it, beside the records as the native readers step them (fxNextGenOpCodeNext). Record by record the
// opcode must be the same, and every member of the opcode's structure (assets/loaders/fx_opcodes.h) must hold the value
// stage 1 reads at its offset (words, halfwords and bytes by value, floats by their bits, aids and text by their bytes);
// every byte of the pack's record no member holds must be zero, the General_End must be the last record of both, and
// nothing may follow it in the pack.
//
// Usage: fxopcode_check <game folder holding Beta> <install content folder> <fxemitter or fxparticle>. Exits 0 when
// everything matches, 1 when anything differs, 77 (skipped, for ctest) when the game folder or the install has no
// assets of the type.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/fx_opcodes.h"
#include "assets/loaders/loader.h"
#include "game/fx/fx_opcode_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderFxemitter;
extern const Loader kLoaderFxparticle;
}  // namespace detip::native::assets

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace fx = detip::native::fx;
namespace ops = detip::native::assets::fxopcodes;

constexpr int kSkipped = 77;
constexpr uint32_t kOpcodeBytes = 4;

// Whether a member holds what stage 1 reads at its offset of the pack's record.
bool SameValue(const ops::Field& field, const uint8_t* pack, const uint8_t* record) {
  const uint8_t* wanted = pack + field.at;
  const uint8_t* got = record + field.member;
  switch (field.kind) {
    case ops::Kind::kU8:
      return *got == *wanted;
    case ops::Kind::kU16: {
      uint16_t value;
      std::memcpy(&value, got, sizeof(value));
      return value == install::LoadBigU16(wanted);
    }
    case ops::Kind::kI32:
    case ops::Kind::kU32:
    case ops::Kind::kF32: {
      uint32_t bits;
      std::memcpy(&bits, got, sizeof(bits));
      return bits == install::LoadBigU32(wanted);
    }
    case ops::Kind::kAid:
      return tests::AidOf(got) == tests::Pack::BigU64(wanted);
    case ops::Kind::kText:
      return std::memcmp(got, wanted, field.bytes) == 0;
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::printf("usage: fxopcode_check <game folder holding Beta> <install content folder> <fxemitter or fxparticle>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  const std::string type = argv[3];
  const native::assets::Loader* loader = type == "fxemitter" ? &native::assets::kLoaderFxemitter : type == "fxparticle" ? &native::assets::kLoaderFxparticle : nullptr;
  if (loader == nullptr) {
    std::printf("fxopcode_check: the type must be fxemitter or fxparticle, not %s\n", type.c_str());
    return 1;
  }
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType(type) == 0) {
    std::printf("fxopcode_check: skipped (no pack under %s or no %s assets in %s)\n", game.string().c_str(), type.c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t records = 0, values = 0;
  std::map<std::string_view, uint32_t> counts;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != type) continue;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<std::vector<uint8_t>> stream = pack.Asset(row.aid);
    if (!stream) {
      failures.Fail("%s: not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!loader->load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const size_t loadedCount = loaded.dataSize / sizeof(fx::fxNextGenOpCode_s);
    const fx::fxNextGenOpCode_s* first = static_cast<const fx::fxNextGenOpCode_s*>(loaded.data);
    const int before = failures.Count();

    // Stage 1's walk of the pack's stream, by the opcode table's sizes, beside the native walk of the records.
    size_t at = 0;
    size_t position = 0;
    const fx::fxNextGenOpCode_s* record = first;
    for (;;) {
      if (stream->size() - at < kOpcodeBytes) {
        failures.Fail("%s: the pack's stream ends at +0x%zX without its General_End", asset, at);
        break;
      }
      if (position >= loadedCount) {
        failures.Fail("%s: the records end after %zu, the pack's stream goes on at +0x%zX", asset, position, at);
        break;
      }
      const int32_t opcode = static_cast<int32_t>(install::LoadBigU32(stream->data() + at));
      const ops::OpCode* op = ops::FindOpCode(opcode);
      if (op == nullptr || stream->size() - at < op->size) {
        failures.Fail("%s: the pack's record at +0x%zX (opcode %d) has no structure or runs past the asset", asset, at, opcode);
        break;
      }
      ++records;
      ++counts[op->name];
      if (record->common.opCodeEnum != opcode) {
        failures.Fail("%s: record %zu is opcode %d, the pack's %s (%d)", asset, position, record->common.opCodeEnum, std::string(op->name).c_str(), opcode);
        break;
      }
      const uint8_t* packRecord = stream->data() + at;
      std::vector<bool> held(op->size, false);
      for (uint32_t i = 0; i < kOpcodeBytes; ++i) held[i] = true;
      for (const ops::Field& field : op->fields) {
        ++values;
        const uint32_t bytes = field.bytes;
        for (uint32_t i = 0; i < bytes; ++i) held[field.at + i] = true;
        if (!SameValue(field, packRecord, reinterpret_cast<const uint8_t*>(record))) {
          failures.Fail("%s: record %zu %s: %s differs from the pack's +%u", asset, position, std::string(op->name).c_str(), std::string(field.path).c_str(), field.at);
        }
      }
      for (uint32_t i = 0; i < op->size; ++i) {
        if (!held[i] && packRecord[i] != 0) {
          failures.Fail("%s: record %zu %s: the pack's byte +%u is 0x%02x, which no member holds", asset, position, std::string(op->name).c_str(), i, packRecord[i]);
        }
      }
      at += op->size;
      ++position;
      if (opcode == fx::opCode_General_End) {
        if (position != loadedCount) failures.Fail("%s: %zu records follow the General_End", asset, loadedCount - position);
        if (at != stream->size()) failures.Fail("%s: the pack holds %zu bytes after its General_End", asset, stream->size() - at);
        break;
      }
      record = fx::fxNextGenOpCodeNext(record);
    }
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::string list;
  for (const auto& [name, count] : counts) {
    if (name == "General_End") continue;
    list += std::string(list.empty() ? "" : ", ") + std::string(name) + " " + std::to_string(count);
  }
  std::printf("fxopcode_check: %u of %u %s assets the same as the pack (%llu records, %llu values compared)\n", same, assets, type.c_str(), static_cast<unsigned long long>(records), static_cast<unsigned long long>(values));
  std::printf("fxopcode_check: records by opcode: %s\n", list.c_str());
  if (failures.Count() != 0) {
    std::printf("fxopcode_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
