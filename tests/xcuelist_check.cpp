// xcuelist_check: the installed sound projects, as the xcuelist loader gives them to the game, against what stage 1 reads
// from the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is the audio converter,
// install/audio, the loader assets/loaders/xcuelist.cpp).
//
// Stage 1 hands an open xcuelist asset to audioLoad as fwaudio's audioDatabaseProject: its .data, big endian, its
// pointers relocated. So for both xcuelist assets of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, loads
// content/audio/project.json through the loader, and walks the two side by side, record by record, in the pack's
// order: the project; every wave bank (name, file name, id, streaming, compressed, padding); every sound bank (the XSB's
// size, name, id, cue count); and every cue record of fwaudio's, each of its fields (names, token, required wave banks,
// distances, category, priority, loop count, channels, the interactive byte and its padding, interactive value and
// variable, loudness, radius, speaker bleed, channel volumes, slider names, the distance curve, ducks, special effect,
// flags). Numbers are compared as the record's own words (a float by its bits), strings by their text and by whether
// the pointer is null, lists by their count, whether the pointer is null and every element. The XGS and XSB blocks are
// compared by size and presence only: the install does not keep their bytes (the loader's comment says why).
//
// Usage: xcuelist_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no xcuelist assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "install/asset_reader.h"
#include "install/caff.h"
#include "lib/fwaudio/bank_types.h"
#include "lib/fwaudio/cueinfo_types.h"

namespace detip::native::assets {
extern const Loader kLoaderXcuelist;
}

namespace {

namespace fs = std::filesystem;
namespace install = detip::install;
namespace native = detip::native;
namespace fwaudio = detip::native::fwaudio;

constexpr int kSkipped = 77;
constexpr size_t kFailuresShown = 30;
constexpr std::string_view kPackFile = "Beta/packed/debug_pack.bin";
constexpr std::string_view kHashFile = "Beta/packed/debug_hash.bin";

// fwaudio's record sizes on the guest (bank_types.h, cueinfo_types.h).
constexpr uint32_t kWavebankBytes = 16;
constexpr uint32_t kSoundbankBytes = 24;
constexpr uint32_t kCueBytes = 0xA0;
constexpr uint32_t kDuckBytes = 16;
constexpr uint32_t kGuestPointerBytes = 4;

int g_failures = 0;
uint64_t g_fields = 0;

template <typename... Args>
void Fail(const char* format, Args... args) {
  if (++g_failures <= int(kFailuresShown)) {
    std::printf("  FAIL ");
    std::printf(format, args...);
    std::printf("\n");
  }
}

std::optional<std::vector<uint8_t>> ReadFile(const fs::path& path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) return std::nullopt;
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(stream)), {});
}

// The pack's caffs by aid (debug_hash.bin: a count, that many 64 bit aids, that many 32 bit offsets, big endian).
std::unordered_map<uint64_t, uint32_t> PackOffsets(const std::vector<uint8_t>& hash) {
  std::unordered_map<uint64_t, uint32_t> offsets;
  if (hash.size() < 4) return offsets;
  const uint32_t count = install::LoadBigU32(hash.data());
  if (hash.size() != 4 + 12 * uint64_t(count)) return offsets;
  for (uint32_t i = 0; i < count; ++i) {
    const uint64_t aid = (uint64_t(install::LoadBigU32(hash.data() + 4 + 8 * i)) << 32) | install::LoadBigU32(hash.data() + 8 + 8 * i);
    offsets[aid] = install::LoadBigU32(hash.data() + 4 + 8 * uint64_t(count) + 4 * i);
  }
  return offsets;
}

// The whole caff at `offset` of the pack.
std::optional<install::Caff> PackCaff(std::ifstream& pack, uint32_t offset, std::string* why) {
  std::vector<uint8_t> bytes(install::kCaffHeaderBytes);
  pack.clear();
  pack.seekg(offset);
  if (!pack.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) return std::nullopt;
  const std::optional<install::CaffHeader> header = install::CaffHeader::Parse(bytes);
  if (!header) return std::nullopt;
  bytes.resize(header->BytesThroughLookup());
  if (!pack.read(reinterpret_cast<char*>(bytes.data() + install::kCaffHeaderBytes), std::streamsize(bytes.size() - install::kCaffHeaderBytes))) return std::nullopt;
  const std::optional<install::CaffContents> contents = install::ReadCaffContents(bytes, why);
  if (!contents) return std::nullopt;
  bytes.resize(contents->stored_bytes);
  pack.clear();
  pack.seekg(offset);
  if (!pack.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) return std::nullopt;
  return install::ReadCaff(bytes, why);
}

// The pack's asset and the loader's records side by side, with the place being compared for the messages.
class Compare {
 public:
  Compare(const install::AssetReader& pack, std::string where) : pack_(pack), where_(std::move(where)) {}

  const install::AssetReader& pack() const { return pack_; }

  // A number of the record: the pack's big endian value at `at` against the loader's.
  void Number(const char* field, uint32_t at, uint32_t width, uint32_t loaded) {
    const uint32_t expected = width == 1 ? pack_.U8(at) : width == 2 ? pack_.U16(at) : pack_.U32(at);
    ++g_fields;
    if (expected != loaded) Fail("%s %s: the pack has 0x%X, the loader 0x%X", where_.c_str(), field, expected, loaded);
  }

  void Float(const char* field, uint32_t at, float loaded) { Number(field, at, 4, std::bit_cast<uint32_t>(loaded)); }

  // A string pointer slot: null in both, or the same text in both.
  void String(const char* field, uint32_t at, const char* loaded) {
    ++g_fields;
    const bool null = !pack_.Pointer(at).has_value();
    if (null != (loaded == nullptr)) {
      Fail("%s %s: the pack's pointer is %s, the loader's %s", where_.c_str(), field, null ? "null" : "set", loaded == nullptr ? "null" : "set");
      return;
    }
    if (!null && pack_.StringAt(at) != loaded) Fail("%s %s: the pack has \"%s\", the loader \"%s\"", where_.c_str(), field, pack_.StringAt(at).c_str(), loaded);
  }

  // A list's pointer slot: null in both or set in both. Returns the pack's offset of the list when set.
  std::optional<uint32_t> List(const char* field, uint32_t at, const void* loaded) {
    ++g_fields;
    const bool null = !pack_.Pointer(at).has_value();
    if (null != (loaded == nullptr)) {
      Fail("%s %s: the pack's pointer is %s, the loader's %s", where_.c_str(), field, null ? "null" : "set", loaded == nullptr ? "null" : "set");
      return std::nullopt;
    }
    if (null) return std::nullopt;
    const std::optional<uint32_t> offset = pack_.DataPointer(at);
    if (!offset) Fail("%s %s: the pack's pointer leaves the asset's .data", where_.c_str(), field);
    return offset;
  }

  // Words of a fixed array of the record, host order in the loader's.
  void Words(const char* field, uint32_t at, const void* loaded, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
      uint32_t word = 0;
      std::memcpy(&word, static_cast<const uint8_t*>(loaded) + i * 4, 4);
      Number(field, at + i * 4, 4, word);
    }
  }

 private:
  const install::AssetReader& pack_;
  std::string where_;
};

void CheckCue(const install::AssetReader& pack, uint32_t at, const fwaudio::audioDatabaseCue_s& cue, const std::string& where) {
  Compare c(pack, where);
  c.String("name", at, cue.name);
  c.String("idString", at + 0x04, cue.idString);
  c.Number("id", at + 0x08, 4, cue.id);
  c.Number("numRequiredWavebanks", at + 0x0C, 2, cue.numRequiredWavebanks);
  c.Number("pad_0E", at + 0x0E, 2, cue.pad_0E);
  if (const std::optional<uint32_t> list = c.List("requiredWavebanks", at + 0x10, cue.requiredWavebanks)) {
    for (uint32_t i = 0; i < cue.numRequiredWavebanks; ++i) c.Number("requiredWavebanks[]", *list + i * 4, 4, cue.requiredWavebanks[i]);
  }
  c.Float("minDist", at + 0x14, cue.minDist);
  c.Float("maxDist", at + 0x18, cue.maxDist);
  c.String("category", at + 0x1C, cue.category);
  c.Number("priority", at + 0x20, 4, cue.priority);
  c.Number("loopCount", at + 0x24, 2, cue.loopCount);
  c.Number("channelNum", at + 0x26, 2, cue.channelNum);
  c.Number("interactive", at + 0x28, 1, cue.interactive);
  for (uint32_t i = 0; i < 3; ++i) c.Number("pad_29", at + 0x29 + i, 1, cue.pad_29[i]);
  c.Float("interactiveValue", at + 0x2C, cue.interactiveValue);
  c.String("interactiveVar", at + 0x30, cue.interactiveVar);
  c.Number("loudness", at + 0x34, 4, std::bit_cast<uint32_t>(cue.loudness));
  c.Float("radius", at + 0x38, cue.radius);
  c.Words("speakerBleed", at + 0x3C, cue.speakerBleed, sizeof(cue.speakerBleed) / 4);
  c.Words("channelVolumes", at + 0x5C, cue.channelVolumes, sizeof(cue.channelVolumes) / 4);
  c.Number("slidersNum", at + 0x70, 4, cue.slidersNum);
  if (const std::optional<uint32_t> list = c.List("sliders", at + 0x74, cue.sliders)) {
    for (uint32_t i = 0; i < cue.slidersNum; ++i) c.String("sliders[]", *list + i * kGuestPointerBytes, cue.sliders[i]);
  }
  c.Number("distCurvePointsNum", at + 0x78, 4, cue.distCurvePointsNum);
  if (const std::optional<uint32_t> list = c.List("distCurvePoints", at + 0x7C, cue.distCurvePoints)) {
    for (uint32_t i = 0; i < cue.distCurvePointsNum * 2; ++i) c.Float("distCurvePoints[]", *list + i * 4, cue.distCurvePoints[i]);
  }
  c.Number("numDucks", at + 0x80, 4, cue.numDucks);
  if (const std::optional<uint32_t> list = c.List("ducks", at + 0x84, cue.ducks)) {
    const auto* ducks = static_cast<const fwaudio::audioDatabaseDuck_s*>(cue.ducks.get());
    for (uint32_t i = 0; i < cue.numDucks; ++i) {
      const uint32_t duck = *list + i * kDuckBytes;
      c.String("ducks[].category", duck, ducks[i].category);
      c.Float("ducks[].volume", duck + 4, ducks[i].volume);
      c.Float("ducks[].fadeIn", duck + 8, ducks[i].fadeIn);
      c.Float("ducks[].fadeOut", duck + 12, ducks[i].fadeOut);
    }
  }
  c.Words("specialEffect", at + 0x88, cue.specialEffect, sizeof(cue.specialEffect) / 4);
  c.Number("flags", at + 0x9C, 4, cue.flags);
}

// One project, the loader's against the pack's. Returns the number of cue records compared.
uint32_t CheckProject(const install::AssetReader& pack, const fwaudio::audioDatabaseProject_s& project, const std::string& name) {
  Compare c(pack, name);
  c.Number("xgsSize", 0x00, 4, project.xgsSize);
  c.List("xgsData", 0x04, project.xgsData);
  c.Number("numWavebanks", 0x08, 4, project.numWavebanks);
  if (const std::optional<uint32_t> list = c.List("wavebanks", 0x0C, project.wavebanks); list && pack.U32(0x08) == project.numWavebanks) {
    for (uint32_t i = 0; i < project.numWavebanks; ++i) {
      const uint32_t at = *list + i * kWavebankBytes;
      const fwaudio::audioDatabaseWavebank_s& bank = project.wavebanks[i];
      Compare b(pack, name + " wave bank " + std::to_string(i));
      b.String("name", at, bank.name);
      b.String("filename", at + 0x04, bank.filename);
      b.Number("id", at + 0x08, 4, bank.id);
      b.Number("isStreaming", at + 0x0C, 1, bank.isStreaming);
      b.Number("isCompressed", at + 0x0D, 1, bank.isCompressed);
      b.Number("pad_0E", at + 0x0E, 1, bank.pad_0E[0]);
      b.Number("pad_0F", at + 0x0F, 1, bank.pad_0E[1]);
    }
  }
  uint32_t cues = 0;
  c.Number("numSoundbanks", 0x10, 4, project.numSoundbanks);
  if (const std::optional<uint32_t> list = c.List("soundbanks", 0x14, project.soundbanks); list && pack.U32(0x10) == project.numSoundbanks) {
    for (uint32_t i = 0; i < project.numSoundbanks; ++i) {
      const uint32_t at = *list + i * kSoundbankBytes;
      const fwaudio::audioDatabaseSoundbank_s& bank = project.soundbanks[i];
      const std::string where = name + " sound bank " + pack.StringAt(at + 0x08);
      Compare b(pack, where);
      b.Number("xsbSize", at, 4, bank.xsbSize);
      b.List("xsbData", at + 0x04, bank.xsbData);
      b.String("name", at + 0x08, bank.name);
      b.Number("id", at + 0x0C, 4, bank.id);
      b.Number("numCues", at + 0x10, 4, bank.numCues);
      const std::optional<uint32_t> records = b.List("cues", at + 0x14, bank.cues);
      if (!records || pack.U32(at + 0x10) != bank.numCues) continue;
      for (uint32_t j = 0; j < bank.numCues; ++j) {
        const uint32_t record = *records + j * kCueBytes;
        CheckCue(pack, record, bank.cues[j], where + " cue " + pack.StringAt(record));
        ++cues;
      }
    }
  }
  return cues;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: xcuelist_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  const std::optional<std::vector<uint8_t>> hash = ReadFile(game / kHashFile);
  std::ifstream pack(game / kPackFile, std::ios::binary);
  native::assets::Index index;
  std::string why;
  if (!hash || !pack || !index.Load(content, &why) || index.CountOfType("xcuelist") == 0) {
    std::printf("xcuelist_check: skipped (no pack under %s or no xcuelist assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }
  const std::unordered_map<uint64_t, uint32_t> offsets = PackOffsets(*hash);

  uint32_t projects = 0, cues = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "xcuelist") continue;
    ++projects;
    if (row.file.empty()) {
      Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const auto offset = offsets.find(row.aid);
    const std::optional<install::Caff> caff = offset != offsets.end() ? PackCaff(pack, offset->second, &why) : std::nullopt;
    if (!caff || caff->assets.empty()) {
      Fail("%s: not read from the pack", row.name.c_str());
      continue;
    }
    const install::AssetReader reader(*caff, 0);
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderXcuelist.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto* project = static_cast<const fwaudio::audioDatabaseProject_s*>(loaded.data);
    const uint64_t before = g_fields;
    const uint32_t checked = CheckProject(reader, *project, row.name);
    cues += checked;
    std::printf("%s: %u wave banks, %u sound banks, %u cue records, %llu fields compared (the loader's block %u bytes, the pack's .data %zu)\n", row.name.c_str(), project->numWavebanks, project->numSoundbanks, checked, static_cast<unsigned long long>(g_fields - before), loaded.dataSize, reader.data().size());
    native::Free(loaded.data);
  }

  std::printf("xcuelist: %u projects, %u cue records, %llu fields compared\n", projects, cues, static_cast<unsigned long long>(g_fields));
  if (g_failures > 0) {
    std::printf("xcuelist_check: %d failed\n", g_failures);
    return 1;
  }
  std::printf("xcuelist_check: all match\n");
  return 0;
}
