// cutsceneevents_check: the installed cutscene event assets, as the cutsceneevents loader gives them to the game (the
// native records cutscene::cutsceneEvent_s in one block, the end event last, game/cutscene/cutscene_types.h), against
// what stage 1 reads from the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/cutsceneevents.cpp, the loader assets/loaders/cutsceneevents.cpp).
//
// Stage 1's cutscene player (meEventsExec, cutsceneEventsFlush) steps an event list in place, each event its id's size
// on (the size table at 0x82BF7510), to the event of id 0, and each handler reads its event's members at their offsets
// (game/cutscene/cutscene_types.h, stage 1 and native alike). So for every cutsceneevents asset of the install's
// index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the
// installer's caff reader, steps it as stage 1 does beside the records stepped as the native player steps them
// (cutsceneEventsNext, the next record), and compares event by event: the id, the start and end times and every
// member of the id's structure where stage 1 reads it (floats by their bits, an aid as its eight bytes), and that the
// records end in their end event where the pack's events end.
//
// Usage: cutsceneevents_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1
// when anything differs, 77 (skipped, for ctest) when the game folder or the install has no cutsceneevents assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/cutscene/cutscene_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderCutsceneevents;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace cs = detip::native::cutscene;

constexpr int kSkipped = 77;

// The event size table (0x82BF7510), stage 1's step from an event of each id to the next.
constexpr uint32_t kEventSizes[] = {
    16, 24, 32, 80, 24, 16, 32, 16, 16, 24, 16, 16, 32, 16, 32, 296, 24, 48, 16, 40, 16, 88,
    24, 48, 48, 48, 24, 24, 40, 16, 24, 64, 32, 48, 32, 24, 40, 104, 32, 16, 40, 40, 16, 24,
};
constexpr uint32_t kEventIds = sizeof(kEventSizes) / sizeof(kEventSizes[0]);

// One event list compared: the pack's block beside the loader's records.
class Compare {
 public:
  Compare(const char* asset, const std::vector<uint8_t>& block, tests::Failures& failures) : asset_(asset), block_(block), failures_(failures) {}

  uint64_t values = 0;

  void Word(size_t event, size_t at, const char* name, uint32_t got) {
    ++values;
    if (at + 4 > block_.size()) return Past(event, name, at);
    const uint32_t want = install::LoadBigU32(block_.data() + at);
    if (want != got) failures_.Fail("%s: event %zu %s is 0x%08x, the pack's 0x%08x", asset_, event, name, got, want);
  }
  void Float(size_t event, size_t at, const char* name, float got) { Word(event, at, name, std::bit_cast<uint32_t>(got)); }
  void Half(size_t event, size_t at, const char* name, uint16_t got) {
    ++values;
    if (at + 2 > block_.size()) return Past(event, name, at);
    const uint16_t want = install::LoadBigU16(block_.data() + at);
    if (want != got) failures_.Fail("%s: event %zu %s is %u, the pack's %u", asset_, event, name, got, want);
  }
  void Byte(size_t event, size_t at, const char* name, uint8_t got) {
    ++values;
    if (at + 1 > block_.size()) return Past(event, name, at);
    if (block_[at] != got) failures_.Fail("%s: event %zu %s is %u, the pack's %u", asset_, event, name, got, block_[at]);
  }
  void Aid(size_t event, size_t at, const char* name, const uint8_t* got) {
    ++values;
    if (at + 8 > block_.size() || std::memcmp(block_.data() + at, got, 8) != 0) failures_.Fail("%s: event %zu %s differs from the pack's", asset_, event, name);
  }

 private:
  void Past(size_t event, const char* name, size_t at) { failures_.Fail("%s: event %zu %s at +%zu runs past the pack's %zu bytes", asset_, event, name, at, block_.size()); }

  const char* asset_;
  const std::vector<uint8_t>& block_;
  tests::Failures& failures_;
};

// The members stage 1's handlers read of an event of its id, at the event's offset `at` of the pack's block.
void CompareMembers(Compare& c, size_t i, size_t at, const cs::cutsceneEvent_s& event) {
  switch (event.common.eventId) {
    case 1:
      c.Word(i, at + 12, "cue", event.playSfx.cue);
      c.Float(i, at + 16, "volume", event.playSfx.volume);
      c.Float(i, at + 20, "pitch", event.playSfx.pitch);
      break;
    case 2:
      c.Word(i, at + 12, "cue", event.playSfx3D.cue);
      c.Float(i, at + 16, "volume", event.playSfx3D.volume);
      c.Float(i, at + 20, "pitch", event.playSfx3D.pitch);
      c.Word(i, at + 24, "tag", static_cast<uint32_t>(event.playSfx3D.tag));
      break;
    case 12:
      c.Word(i, at + 12, "channel", static_cast<uint32_t>(event.loopSfx.channel));
      c.Word(i, at + 16, "cue", event.loopSfx.cue);
      c.Float(i, at + 20, "volume", event.loopSfx.volume);
      c.Float(i, at + 24, "pitch", event.loopSfx.pitch);
      c.Word(i, at + 28, "tag", static_cast<uint32_t>(event.loopSfx.tag));
      break;
    case 23:
    case 24:
    case 25: {
      const cs::cutsceneEvent_CreateEmitter_Structure_s& e = event.createEmitter;
      c.Byte(i, at + 12, "tag", e.tag);
      c.Aid(i, at + 16, "emitterAid", e.emitterAid);
      c.Word(i, at + 24, "locator", e.locator);
      c.Word(i, at + 28, "timed", e.timed);
      c.Float(i, at + 32, "scale", e.scale);
      c.Float(i, at + 36, "probability", e.probability);
      c.Word(i, at + 40, "sfx", e.sfx);
      c.Word(i, at + 44, "sfxCue", e.sfxCue);
      break;
    }
    case 26:
      c.Byte(i, at + 12, "tag", event.insertRumble.tag);
      c.Aid(i, at + 16, "rumbleAid", event.insertRumble.rumbleAid);
      break;
    case 33: {
      const cs::cutsceneEvent_InsertCameraShake_Structure_s& e = event.insertCameraShake;
      c.Byte(i, at + 12, "tag", e.tag);
      c.Word(i, at + 16, "dir", e.dir);
      c.Float(i, at + 20, "power", e.power);
      c.Float(i, at + 24, "decay", e.decay);
      c.Word(i, at + 28, "setSource", e.setSource);
      c.Float(i, at + 32, "radiusInner", e.radiusInner);
      c.Float(i, at + 36, "radiusOuter", e.radiusOuter);
      c.Word(i, at + 40, "adjustForModelScale", e.adjustForModelScale);
      break;
    }
    case 35:
      c.Byte(i, at + 12, "tag", event.setGrayscaleRemapping.tag);
      c.Float(i, at + 16, "startValue", event.setGrayscaleRemapping.startValue);
      c.Float(i, at + 20, "endValue", event.setGrayscaleRemapping.endValue);
      break;
    case 36: {
      const cs::cutsceneEvent_SetColourDisplacement_Structure_s& e = event.setColourDisplacement;
      c.Byte(i, at + 12, "tag", e.tag);
      c.Word(i, at + 16, "targetState", e.targetState);
      c.Float(i, at + 20, "blend", e.blend);
      c.Word(i, at + 24, "enable", e.enable);
      c.Word(i, at + 28, "previousTargetState", e.previousTargetState);
      c.Word(i, at + 32, "previousFrameTargetState", e.previousFrameTargetState);
      break;
    }
    case 37: {
      const cs::cutsceneEvent_InsertCameraShakeEnvelope_Structure_s& e = event.insertCameraShakeEnvelope;
      c.Byte(i, at + 12, "tag", e.tag);
      c.Word(i, at + 16, "dir", e.dir);
      c.Float(i, at + 20, "power", e.power);
      for (size_t k = 0; k < std::size(e.envelope); ++k) {
        c.Float(i, at + 24 + 8 * k, "envelope keyCycle", e.envelope[k].keyCycle);
        c.Float(i, at + 28 + 8 * k, "envelope rate", e.envelope[k].rate);
      }
      c.Word(i, at + 88, "setSource", e.setSource);
      c.Float(i, at + 92, "radiusInner", e.radiusInner);
      c.Float(i, at + 96, "radiusOuter", e.radiusOuter);
      c.Word(i, at + 100, "adjustForModelScale", e.adjustForModelScale);
      break;
    }
    case 38: {
      const cs::cutsceneEvent_SetDepthOfField_Structure_s& e = event.setDepthOfField;
      c.Float(i, at + 12, "nearBoundDistance", e.nearBoundDistance);
      c.Float(i, at + 16, "nearFocusDistance", e.nearFocusDistance);
      c.Float(i, at + 20, "farBoundDistance", e.farBoundDistance);
      c.Float(i, at + 24, "farFocusDistance", e.farFocusDistance);
      break;
    }
    case 39:
      c.Byte(i, at + 12, "tag", event.setSwitch.tag);
      c.Byte(i, at + 13, "id", event.setSwitch.id);
      c.Byte(i, at + 14, "state", event.setSwitch.state);
      break;
    case 40: {
      const cs::cutsceneEvent_SetDesaturation_Structure_s& e = event.setDesaturation;
      c.Float(i, at + 12, "initialDesaturateScalar", e.initialDesaturateScalar);
      c.Float(i, at + 16, "initialGainScalar", e.initialGainScalar);
      for (size_t k = 0; k < 3; ++k) c.Byte(i, at + 20 + k, "initialRgb", e.initialRgb[k]);
      c.Float(i, at + 24, "finalDesaturateScalar", e.finalDesaturateScalar);
      c.Float(i, at + 28, "finalGainScalar", e.finalGainScalar);
      for (size_t k = 0; k < 3; ++k) c.Byte(i, at + 32 + k, "finalRgb", e.finalRgb[k]);
      c.Word(i, at + 36, "fadeOut", e.fadeOut);
      break;
    }
    case 42:
      c.Byte(i, at + 12, "id", event.setBackgroundSwitch.id);
      c.Byte(i, at + 13, "state", event.setBackgroundSwitch.state);
      break;
    default:
      break;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: cutsceneevents_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("cutsceneevents") == 0) {
    std::printf("cutsceneevents_check: skipped (no pack under %s or no cutsceneevents assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t events = 0, values = 0;
  std::map<uint32_t, uint64_t> byId;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "cutsceneevents") continue;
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
    if (!native::assets::kLoaderCutsceneevents.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    Compare compare(asset, *block, failures);

    // Stage 1's walk (each event its id's size on, to the event of id 0) beside the native one (the next record).
    const auto* record = reinterpret_cast<const cs::cutsceneEvent_s*>(loaded.data);
    size_t at = 0;
    size_t i = 0;
    for (;; ++i, ++record) {
      if (at + 12 > block->size()) {
        failures.Fail("%s: the pack's event %zu at +%zu runs past its %zu bytes", asset, i, at, block->size());
        break;
      }
      const uint16_t id = install::LoadBigU16(block->data() + at + 8);
      compare.Half(i, at + 8, "eventId", record->common.eventId);
      if (record->common.eventId != id || id >= kEventIds) break;
      if (id == 0) {
        if (at + kEventSizes[0] != block->size()) failures.Fail("%s: the pack's end event at +%zu is not at its end", asset, at);
        break;
      }
      compare.Float(i, at, "startSeconds", record->common.startSeconds);
      compare.Float(i, at + 4, "endSeconds", record->common.endSeconds);
      CompareMembers(compare, i, at, *record);
      ++byId[id];
      at += kEventSizes[id];
    }
    events += i;
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::string list;
  for (const auto& [id, count] : byId) list += std::format("{}{}: {}", list.empty() ? "" : ", ", id, count);
  std::printf("cutsceneevents_check: %u of %u event lists the same as the pack (%llu events by id {%s}; %llu values compared)\n", same, assets, static_cast<unsigned long long>(events), list.c_str(), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("cutsceneevents_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
