// The animevents loader: an anim events asset (aid_animevents_<name>), installed as content/animevents/<name>.json by
// the installer's animevents converter (install/converters/animevents.cpp, docs/native_install.md 10.4), given to
// the game as its events, the native records anim::animEvent_s (game/anim/anim_event_types.h) in one block, the end
// event last. The data assetManOpen gives is the first event's common part, as every holder of an event table keeps
// it; the mixer, the time controllers and the event handlers step to the next record and read an event's members
// through its type's structure.
//
// The json's "events", in order: each {"eventId": <the type's name without "animEvent_">, "cycle", "cycleEnd",
// "flags", <its data's members by the beta PDB's names>}, ending with the one "Null" event. "afterEnd" (events after
// the end event, which no reader reaches) is not loaded. Refused, naming the event: a type the event type table does
// not have, a type with data that has no record structure (no retail event table holds one), a missing member, a list
// without its end event or with one before its end.

#include <format>
#include <string>
#include <string_view>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"
#include "game/anim/anim_event_types.h"

namespace detip::native::assets {

namespace {

using namespace anim;

constexpr std::string_view kTypePrefix = "animEvent_";
constexpr uint32_t kHeadBytes = sizeof(animEventUnit_s);
constexpr uint32_t kNotFound = kAnimEventTypes;

// The type of an event by its name in the event type table, or kNotFound.
uint32_t TypeOf(std::string_view name) {
  for (uint32_t id = 0; id < kAnimEventTypes; ++id) {
    if (std::string_view(kAnimEventTypeTable[id].name).substr(kTypePrefix.size()) == name) {
      return id;
    }
  }
  return kNotFound;
}

// The four emitter types' members, their third one by its type.
void ReadEmitter(records::Json& fields, const Index& index, uint32_t id, animEventExtra_FxNextGen_CreateEmitter_s& extra) {
  fields.Aid("emitterAid", index, extra.emitterAid);
  if (id == 17) {
    fields.Read("locatorId", extra.locatorId);
  } else if (id == 39) {
    fields.Read("jointId", extra.jointId);
  } else {
    fields.Read("volumeMask", extra.volumeMask);
  }
  fields.Read("useEventDuration", extra.useEventDuration);
  fields.Read("adjustForModelScale", extra.adjustForModelScale);
  fields.Read("passOnAvatarRotation", extra.passOnAvatarRotation);
  fields.Read("prob", extra.prob);
  fields.Read("channel", extra.channel);
  fields.Read("cue", extra.cue);
  fields.Read("scale", extra.scale);
}

// An event's data members by its type; false for a type with data that has no record structure.
bool ReadData(records::Json& fields, const Index& index, uint32_t id, animEvent_s& event) {
  switch (id) {
    case 4:
      fields.Read("label", event.disableVolume.extra.label);
      fields.Read("mask", event.disableVolume.extra.mask);
      return true;
    case 6:
      fields.Read("leftRight", event.footDown.extra.leftRight);
      fields.Read("adjustForModelScale", event.footDown.extra.adjustForModelScale);
      fields.Read("which", event.footDown.extra.which);
      return true;
    case 12:
    case 17:
    case 38:
    case 39:
      ReadEmitter(fields, index, id, event.createEmitter.extra);
      return true;
    case 22: {
      animEventExtra_InsertCameraShake_s& shake = event.insertCameraShake.extra;
      fields.Read("dir", shake.dir);
      fields.Read("power", shake.power);
      fields.Read("decay", shake.decay);
      fields.Read("setSource", shake.setSource);
      fields.Read("radiusInner", shake.radiusInner);
      fields.Read("radiusOuter", shake.radiusOuter);
      fields.Read("adjustForModelScale", shake.adjustForModelScale);
      return true;
    }
    case 28:
    case 29:
    case 30:
    case 32:
    case 33:
    case 47:
    case 48:
      fields.Read("channel", event.playCue.extra.channel);
      fields.Read("cue", event.playCue.extra.cue.hash);
      fields.Read("prob", event.playCue.extra.prob);
      return true;
    case 31:
      fields.Read("channel", event.killCueLooping.channel);
      return true;
    case 34:
      fields.Read("flagId", event.setFlag.extra.flagId);
      fields.Read("set", event.setFlag.extra.set);
      return true;
    case 35:
      fields.Read("flagId", event.setFlagDuration.extra.flagId);
      fields.Read("set", event.setFlagDuration.extra.set);
      fields.Read("setOut", event.setFlagDuration.extra.setOut);
      return true;
    case 41:
      fields.Aid("rumbleAid", index, event.insertRumble.extra.rumbleAid);
      fields.Read("adjustForModelScale", event.insertRumble.extra.adjustForModelScale);
      fields.Read("privateFlag", event.insertRumble.extra.privateFlag);
      return true;
    case 49:
      fields.Read("switchId", event.setSwitch.extra.switchId);
      fields.Read("state", event.setSwitch.extra.state);
      return true;
    case 56:
      fields.Read("type", event.blink.extra.type);
      return true;
    case 57:
      fields.Read("type", event.mood.extra.type);
      fields.Read("timeOut", event.mood.extra.timeOut);
      return true;
    case 60:
      fields.Read("base", event.setColourDisplacement.extra.base);
      fields.Read("target", event.setColourDisplacement.extra.target);
      return true;
    case 62:
      fields.Read("calloutId", event.triggerCallout.extra.calloutId);
      fields.Read("passAvatarRotation", event.triggerCallout.extra.passAvatarRotation);
      return true;
    case 66:
      fields.Read("valueIncrease", event.valueIncrease.extra.valueIncrease);
      return true;
    case 67:
      fields.Read("enableGravity", event.toggleGravity.enableGravity);
      return true;
    case 74: {
      animEvent_Pinata_LaunchSweet_Structure_s& sweet = event.launchSweet;
      fields.Read("sweetTag", sweet.sweetTag);
      fields.Read("secondaryTag", sweet.secondaryTag);
      fields.Read("secondaryProbability", sweet.secondaryProbability);
      fields.Read("locatorId", sweet.locatorId);
      fields.Read("launchSpeed", sweet.launchSpeed);
      fields.Read("numSweets", sweet.numSweets);
      fields.Read("launchSpread", sweet.launchSpread);
      return true;
    }
    case 78:
      fields.Read("fadeStart", event.setAlphaFade.extra.fadeStart);
      fields.Read("fadeEnd", event.setAlphaFade.extra.fadeEnd);
      fields.Read("baseAlpha", event.setAlphaFade.extra.baseAlpha);
      fields.Read("targetAlpha", event.setAlphaFade.extra.targetAlpha);
      return true;
    case 87:
      fields.Read("msg", event.specialAbilityNotifyTarget.msg);
      return true;
    default:
      return kAnimEventTypeTable[id].size == kHeadBytes;
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const nlohmann::json* list = fields.List(document, "events");
  if (list == nullptr || list->empty()) {
    *problem = request.file.string() + " lacks the list \"events\" (with its end event) an event table needs";
    return false;
  }
  const size_t count = list->size();
  animEvent_s* events = NewArray<animEvent_s>(count);
  if (events == nullptr) {
    *problem = "out of memory";
    return false;
  }
  for (size_t i = 0; i < count; ++i) {
    fields.Begin((*list)[i], std::format("event {}", i));
    const std::string name = fields.Text("eventId");
    const uint32_t id = TypeOf(name);
    if (id == kNotFound) {
      fields.Refuse(std::format("event {}: \"{}\" is not a type of the event type table", i, name));
      continue;
    }
    if ((id == 0) != (i + 1 == count)) {
      fields.Refuse(std::format("event {}: the end event (Null) must be the last event, and only it", i));
    }
    animEventUnit_s& unit = events[i].unit;
    unit.common.eventId = static_cast<uint16_t>(id);
    fields.Read("cycle", unit.common.cycle);
    fields.Read("cycleEnd", unit.common.cycleEnd);
    fields.Read("flags", unit.common.flags);
    unit.extra = 0;
    if (!ReadData(fields, request.index, id, events[i])) {
      fields.Refuse(std::format("event {}: a {} event has data, and no record structure holds it (no retail event table has one)", i, name));
    }
  }
  if (!fields.Clean(problem)) {
    DeleteArray(events);
    return false;
  }
  out.kind = kKindRecords;
  out.data = &events[0].unit.common;
  out.dataSize = static_cast<uint32_t>(count * sizeof(animEvent_s));
  out.release = [](void* data) { DeleteArray(reinterpret_cast<animEvent_s*>(data)); };
  out.blocks = OneBlock;  // one block from NewArray
  return true;
}

}  // namespace

extern const Loader kLoaderAnimevents;
const Loader kLoaderAnimevents{
    .type = "animevents",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
