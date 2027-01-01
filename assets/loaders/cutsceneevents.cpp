// The cutsceneevents loader: a cutscene event asset (aid_cutsceneevents_<name>_camera), installed as
// content/cutsceneevents/<name>.json by the installer's cutsceneevents converter (install/converters/
// cutsceneevents.cpp, docs/native_install.md 10.4), given to the game as its events, the native records
// cutscene::cutsceneEvent_s (game/cutscene/cutscene_types.h) in one block, an end event (eventId 0) after the json's
// last. The data assetManOpen gives is the first event's common part, as the cutscene player keeps an event list; it
// steps to the next record (cutsceneEventsNext) and each handler reads its id's structure.
//
// The json's "events", in order: each {"eventId": <its name>, "startSeconds", "endSeconds", <its id's members by name>}
// (a colour's three bytes a list, the camera shake envelope a list of eight {keyCycle, rate}). Refused, naming the
// event: an id this does not know, an end event ("Null") among the events, a missing member, a value out of its
// member's range.

#include <format>
#include <iterator>
#include <string>
#include <string_view>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"
#include "game/cutscene/cutscene_types.h"

namespace detip::native::assets {

namespace {

using namespace cutscene;

// The event ids the retail lists hold, by their names in the json (the end event is not written there).
struct EventType {
  std::string_view name;
  uint16_t id;
};
constexpr EventType kEventTypes[] = {
    {"PlaySfx", 1},
    {"PlaySfx3D", 2},
    {"LoopSfx", 12},
    {"FxNextGen_CreateEmitterLocatorId", 23},
    {"FxNextGen_CreateEmitterVolumeMask", 24},
    {"FxNextGen_CreateEmitterJointId", 25},
    {"InsertRumble", 26},
    {"InsertCameraShake", 33},
    {"SetGrayscaleRemapping", 35},
    {"SetColourDisplacement", 36},
    {"InsertCameraShakeEnvelope", 37},
    {"SetDepthOfField", 38},
    {"SetSwitch", 39},
    {"SetDesaturation", 40},
    {"SetBackgroundSwitch", 42},
};
constexpr uint16_t kNotFound = 0;

uint16_t IdOf(std::string_view name) {
  for (const EventType& type : kEventTypes) {
    if (type.name == name) {
      return type.id;
    }
  }
  return kNotFound;
}

// The camera shake envelope: eight {keyCycle, rate}, each key read as an object of its own (so the event's other
// members are read before it).
void ReadEnvelope(records::Json& fields, size_t at, ml::mlEnvelope_s (&envelope)[8]) {
  const nlohmann::json* list = fields.Find("envelope");
  if (list == nullptr || !list->is_array() || list->size() != std::size(envelope)) {
    fields.Refuse(std::format("event {}: \"envelope\" is not a list of {} keys", at, std::size(envelope)));
    return;
  }
  for (size_t k = 0; k < std::size(envelope); ++k) {
    fields.Begin((*list)[k], std::format("event {} envelope key {}", at, k));
    fields.Read("keyCycle", envelope[k].keyCycle);
    fields.Read("rate", envelope[k].rate);
  }
}

// An event's members by its id.
void ReadMembers(records::Json& fields, const Index& index, size_t at, cutsceneEvent_s& event) {
  switch (event.common.eventId) {
    case 1:
      fields.Read("cue", event.playSfx.cue);
      fields.Read("volume", event.playSfx.volume);
      fields.Read("pitch", event.playSfx.pitch);
      break;
    case 2:
      fields.Read("cue", event.playSfx3D.cue);
      fields.Read("volume", event.playSfx3D.volume);
      fields.Read("pitch", event.playSfx3D.pitch);
      fields.Read("tag", event.playSfx3D.tag);
      break;
    case 12:
      fields.Read("channel", event.loopSfx.channel);
      fields.Read("cue", event.loopSfx.cue);
      fields.Read("volume", event.loopSfx.volume);
      fields.Read("pitch", event.loopSfx.pitch);
      fields.Read("tag", event.loopSfx.tag);
      break;
    case 23:
    case 24:
    case 25: {
      cutsceneEvent_CreateEmitter_Structure_s& emitter = event.createEmitter;
      fields.Read("tag", emitter.tag);
      fields.Aid("emitterAid", index, emitter.emitterAid);
      fields.Read("locator", emitter.locator);
      fields.Read("timed", emitter.timed);
      fields.Read("scale", emitter.scale);
      fields.Read("probability", emitter.probability);
      fields.Read("sfx", emitter.sfx);
      fields.Read("sfxCue", emitter.sfxCue);
      break;
    }
    case 26:
      fields.Read("tag", event.insertRumble.tag);
      fields.Aid("rumbleAid", index, event.insertRumble.rumbleAid);
      break;
    case 33: {
      cutsceneEvent_InsertCameraShake_Structure_s& shake = event.insertCameraShake;
      fields.Read("tag", shake.tag);
      fields.Read("dir", shake.dir);
      fields.Read("power", shake.power);
      fields.Read("decay", shake.decay);
      fields.Read("setSource", shake.setSource);
      fields.Read("radiusInner", shake.radiusInner);
      fields.Read("radiusOuter", shake.radiusOuter);
      fields.Read("adjustForModelScale", shake.adjustForModelScale);
      break;
    }
    case 35:
      fields.Read("tag", event.setGrayscaleRemapping.tag);
      fields.Read("startValue", event.setGrayscaleRemapping.startValue);
      fields.Read("endValue", event.setGrayscaleRemapping.endValue);
      break;
    case 36: {
      cutsceneEvent_SetColourDisplacement_Structure_s& displacement = event.setColourDisplacement;
      fields.Read("tag", displacement.tag);
      fields.Read("targetState", displacement.targetState);
      fields.Read("blend", displacement.blend);
      fields.Read("enable", displacement.enable);
      fields.Read("previousTargetState", displacement.previousTargetState);
      fields.Read("previousFrameTargetState", displacement.previousFrameTargetState);
      break;
    }
    case 37: {
      cutsceneEvent_InsertCameraShakeEnvelope_Structure_s& shake = event.insertCameraShakeEnvelope;
      fields.Read("tag", shake.tag);
      fields.Read("dir", shake.dir);
      fields.Read("power", shake.power);
      fields.Read("setSource", shake.setSource);
      fields.Read("radiusInner", shake.radiusInner);
      fields.Read("radiusOuter", shake.radiusOuter);
      fields.Read("adjustForModelScale", shake.adjustForModelScale);
      ReadEnvelope(fields, at, shake.envelope);
      break;
    }
    case 38: {
      cutsceneEvent_SetDepthOfField_Structure_s& dof = event.setDepthOfField;
      fields.Read("nearBoundDistance", dof.nearBoundDistance);
      fields.Read("nearFocusDistance", dof.nearFocusDistance);
      fields.Read("farBoundDistance", dof.farBoundDistance);
      fields.Read("farFocusDistance", dof.farFocusDistance);
      break;
    }
    case 39:
      fields.Read("tag", event.setSwitch.tag);
      fields.Read("id", event.setSwitch.id);
      fields.Read("state", event.setSwitch.state);
      break;
    case 40: {
      cutsceneEvent_SetDesaturation_Structure_s& desaturation = event.setDesaturation;
      fields.Read("initialDesaturateScalar", desaturation.initialDesaturateScalar);
      fields.Read("initialGainScalar", desaturation.initialGainScalar);
      fields.Read("initialRgb", desaturation.initialRgb);
      fields.Read("finalDesaturateScalar", desaturation.finalDesaturateScalar);
      fields.Read("finalGainScalar", desaturation.finalGainScalar);
      fields.Read("finalRgb", desaturation.finalRgb);
      fields.Read("fadeOut", desaturation.fadeOut);
      break;
    }
    case 42:
      fields.Read("id", event.setBackgroundSwitch.id);
      fields.Read("state", event.setBackgroundSwitch.state);
      break;
    default:
      break;
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const nlohmann::json* list = fields.List(document, "events");
  if (!fields.Clean(problem)) {
    return false;
  }
  const size_t count = list->size() + 1;  // and the end event
  cutsceneEvent_s* events = NewArray<cutsceneEvent_s>(count);
  if (events == nullptr) {
    *problem = "out of memory";
    return false;
  }
  for (size_t i = 0; i + 1 < count; ++i) {
    fields.Begin((*list)[i], std::format("event {}", i));
    const std::string name = fields.Text("eventId");
    const uint16_t id = IdOf(name);
    if (id == kNotFound) {
      fields.Refuse(std::format("event {}: \"{}\" is not an event of the retail lists", i, name));
      continue;
    }
    cutsceneEvent_Common_Structure_s& common = events[i].common;
    common.eventId = id;
    fields.Read("startSeconds", common.startSeconds);
    fields.Read("endSeconds", common.endSeconds);
    ReadMembers(fields, request.index, i, events[i]);
  }
  if (!fields.Clean(problem)) {
    DeleteArray(events);
    return false;
  }
  out.kind = kKindRecords;
  out.data = &events[0].common;
  out.dataSize = static_cast<uint32_t>(count * sizeof(cutsceneEvent_s));
  out.release = [](void* data) { DeleteArray(reinterpret_cast<cutsceneEvent_s*>(data)); };
  out.blocks = OneBlock;  // one block from NewArray
  return true;
}

}  // namespace

extern const Loader kLoaderCutsceneevents;
const Loader kLoaderCutsceneevents{
    .type = "cutsceneevents",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
