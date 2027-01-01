// animevents_check: the installed anim events assets, as the animevents loader gives them to the game (the native
// records anim::animEvent_s, game/anim/anim_event_types.h, in one block), against what stage 1 reads from the game's own
// pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/animevents.cpp, the
// loader assets/loaders/animevents.cpp).
//
// Stage 1's readers (the mixer's event check, the catch up and flush, the time controllers, the avatar's, actor's and
// pinata body's event handlers) step an asset's events in place: the common part (cycle at +0, cycleEnd at +4, eventId
// at +8, flags at +10), then the next event at its type's size in the event type table, up to an event of type 0; each
// handler reads its type's members at their offsets from +16. So for every animevents asset of the install's index.csv
// this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff
// reader, steps it as stage 1 does, loads content/animevents/<name>.json through the loader, steps the records as the
// native readers do (animEventNext) and compares event by event: the type, the common part, and every member of the
// type's structure against the value at the offset stage 1 reads it (floats by their bits, aids as their 8 bytes, text
// up to its zero).
//
// Usage: animevents_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no animevents assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/anim/anim_event_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderAnimevents;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace an = detip::native::anim;

constexpr int kSkipped = 77;
constexpr size_t kMaxEvents = 4096;

// An event of the pack against its record, member by member at the offsets stage 1 reads them.
struct Compare {
  const uint8_t* event;  // the pack's event
  tests::Failures& failures;
  const char* asset;
  size_t index;
  uint64_t values = 0;

  void Word(const char* name, uint32_t offset, uint32_t got) {
    ++values;
    const uint32_t wanted = install::LoadBigU32(event + offset);
    if (got != wanted) failures.Fail("%s: event %zu %s is %u, the pack's %u", asset, index, name, got, wanted);
  }
  void Int(const char* name, uint32_t offset, int32_t got) { Word(name, offset, static_cast<uint32_t>(got)); }
  void Half(const char* name, uint32_t offset, uint32_t got) {
    ++values;
    const uint32_t wanted = install::LoadBigU16(event + offset);
    if (got != wanted) failures.Fail("%s: event %zu %s is %u, the pack's %u", asset, index, name, got, wanted);
  }
  void Byte(const char* name, uint32_t offset, uint32_t got) {
    ++values;
    if (got != event[offset]) failures.Fail("%s: event %zu %s is %u, the pack's %u", asset, index, name, got, event[offset]);
  }
  void Float(const char* name, uint32_t offset, float got) {
    ++values;
    const uint32_t wanted = install::LoadBigU32(event + offset);
    if (std::bit_cast<uint32_t>(got) != wanted) failures.Fail("%s: event %zu %s is %.9g, the pack's %.9g", asset, index, name, got, std::bit_cast<float>(wanted));
  }
  void Aid(const char* name, uint32_t offset, const uint8_t* got) {
    ++values;
    if (tests::AidOf(got) != tests::Pack::BigU64(event + offset)) failures.Fail("%s: event %zu %s is %016llx, the pack's %016llx", asset, index, name, static_cast<unsigned long long>(tests::AidOf(got)), static_cast<unsigned long long>(tests::Pack::BigU64(event + offset)));
  }
  void Text(const char* name, uint32_t offset, uint32_t bytes, const char* got) {
    ++values;
    const std::string wanted(reinterpret_cast<const char*>(event + offset), strnlen(reinterpret_cast<const char*>(event + offset), bytes));
    if (wanted != got) failures.Fail("%s: event %zu %s is \"%s\", the pack's \"%s\"", asset, index, name, got, wanted.c_str());
  }

  void Emitter(uint16_t id, const an::animEventExtra_FxNextGen_CreateEmitter_s& e) {
    Aid("emitterAid", 16, e.emitterAid);
    if (id == 17) {
      Half("locatorId", 24, e.locatorId);
    } else if (id == 39) {
      Int("jointId", 24, e.jointId);
    } else {
      Word("volumeMask", 24, e.volumeMask);
    }
    Int("useEventDuration", 28, e.useEventDuration);
    Int("adjustForModelScale", 32, e.adjustForModelScale);
    Int("passOnAvatarRotation", 36, e.passOnAvatarRotation);
    Float("prob", 40, e.prob);
    Int("channel", 44, e.channel);
    Text("cue", 48, 128, e.cue);
    Float("scale", 176, e.scale);
  }

  // The members of the record's type; false for a type with data that has no record structure.
  bool Data(uint16_t id, const an::animEvent_s& r) {
    switch (id) {
      case 4: Half("label", 16, static_cast<uint16_t>(r.disableVolume.extra.label)); Word("mask", 20, r.disableVolume.extra.mask); return true;
      case 6: Word("leftRight", 16, r.footDown.extra.leftRight); Int("adjustForModelScale", 20, r.footDown.extra.adjustForModelScale); Int("which", 24, r.footDown.extra.which); return true;
      case 12: case 17: case 38: case 39: Emitter(id, r.createEmitter.extra); return true;
      case 22: {
        const an::animEventExtra_InsertCameraShake_s& e = r.insertCameraShake.extra;
        Int("dir", 16, e.dir); Float("power", 20, e.power); Float("decay", 24, e.decay); Int("setSource", 28, e.setSource);
        Float("radiusInner", 32, e.radiusInner); Float("radiusOuter", 36, e.radiusOuter); Int("adjustForModelScale", 40, e.adjustForModelScale);
        return true;
      }
      case 28: case 29: case 30: case 32: case 33: case 47: case 48: Int("channel", 16, r.playCue.extra.channel); Word("cue", 20, r.playCue.extra.cue.hash); Float("prob", 24, r.playCue.extra.prob); return true;
      case 31: Int("channel", 16, r.killCueLooping.channel); return true;
      case 34: Int("flagId", 16, r.setFlag.extra.flagId); Int("set", 20, r.setFlag.extra.set); return true;
      case 35: Int("flagId", 16, r.setFlagDuration.extra.flagId); Int("set", 20, r.setFlagDuration.extra.set); Int("setOut", 24, r.setFlagDuration.extra.setOut); return true;
      case 41: Aid("rumbleAid", 16, r.insertRumble.extra.rumbleAid); Int("adjustForModelScale", 24, r.insertRumble.extra.adjustForModelScale); Int("privateFlag", 28, r.insertRumble.extra.privateFlag); return true;
      case 49: Int("switchId", 16, r.setSwitch.extra.switchId); Int("state", 20, r.setSwitch.extra.state); return true;
      case 56: Int("type", 16, r.blink.extra.type); return true;
      case 57: Int("type", 16, r.mood.extra.type); Float("timeOut", 20, r.mood.extra.timeOut); return true;
      case 60: Int("base", 16, r.setColourDisplacement.extra.base); Int("target", 20, r.setColourDisplacement.extra.target); return true;
      case 62: Text("calloutId", 16, 64, r.triggerCallout.extra.calloutId); Int("passAvatarRotation", 80, r.triggerCallout.extra.passAvatarRotation); return true;
      case 66: Float("valueIncrease", 16, r.valueIncrease.extra.valueIncrease); return true;
      case 67: Int("enableGravity", 16, r.toggleGravity.enableGravity); return true;
      case 74: {
        const an::animEvent_Pinata_LaunchSweet_Structure_s& e = r.launchSweet;
        Text("sweetTag", 16, 256, e.sweetTag); Text("secondaryTag", 272, 256, e.secondaryTag); Float("secondaryProbability", 528, e.secondaryProbability);
        Half("locatorId", 532, e.locatorId); Float("launchSpeed", 536, e.launchSpeed); Byte("numSweets", 540, e.numSweets); Float("launchSpread", 544, e.launchSpread);
        return true;
      }
      case 78: {
        const an::animEventExtra_Pinata_SetAlphaFade_s& e = r.setAlphaFade.extra;
        Float("fadeStart", 16, e.fadeStart); Float("fadeEnd", 20, e.fadeEnd); Float("baseAlpha", 24, e.baseAlpha); Float("targetAlpha", 28, e.targetAlpha);
        return true;
      }
      case 87: Word("msg", 16, r.specialAbilityNotifyTarget.msg); return true;
      default: return an::kAnimEventTypeTable[id].size == sizeof(an::animEventUnit_s);
    }
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: animevents_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("animevents") == 0) {
    std::printf("animevents_check: skipped (no pack under %s or no animevents assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t events = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "animevents") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block) {
      failures.Fail("%s: not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderAnimevents.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();

    // The pack's events stepped by the event type table's sizes, the records by animEventNext, both to the end event.
    const an::animEvent_Common_Structure_s* record = static_cast<const an::animEvent_Common_Structure_s*>(loaded.data);
    size_t at = 0, count = 0;
    for (; count < kMaxEvents; ++count) {
      if (block->size() < at + sizeof(an::animEventUnit_s)) {
        failures.Fail("%s: the pack's events run past its end", asset);
        break;
      }
      const uint8_t* const event = block->data() + at;
      const uint16_t id = install::LoadBigU16(event + 8);
      if (id >= an::kAnimEventTypes || block->size() < at + an::kAnimEventTypeTable[id].size) {
        failures.Fail("%s: the pack's event %zu (type %u) runs past the table or the asset", asset, count, id);
        break;
      }
      Compare compare{event, failures, asset, count};
      compare.Half("eventId", 8, record->eventId);
      compare.Float("cycle", 0, record->cycle);
      compare.Float("cycleEnd", 4, record->cycleEnd);
      compare.Half("flags", 10, record->flags);
      compare.Word("extra", 12, an::animEventAs<an::animEventUnit_s>(record)->extra);
      if (record->eventId == id && !compare.Data(id, *an::animEventAs<an::animEvent_s>(record))) {
        failures.Fail("%s: event %zu is a %s event, which has data and no record structure", asset, count, an::kAnimEventTypeTable[id].name);
      }
      values += compare.values;
      if (id == 0 || record->eventId == 0) {
        if (id != record->eventId) failures.Fail("%s: the records end at event %zu where the pack's do not, or the other way round", asset, count);
        ++count;
        break;
      }
      at += an::kAnimEventTypeTable[id].size;
      record = an::animEventNext(record);
    }
    events += count;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("animevents_check: %u of %u animevents assets the same as the pack (%llu events with their end events, %llu values compared)\n", same, assets, static_cast<unsigned long long>(events), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("animevents_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
