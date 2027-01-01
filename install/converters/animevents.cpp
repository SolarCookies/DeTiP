// The animevents converter (docs/native_install.md 10.4): the 4,949 anim events assets, aid_animevents_<name>, each to
// one json file, content/animevents/<name>.json. An anim events asset is an animation's event table: what happens at
// points of its cycle (a footstep, a sound, an effect, a camera shake, a time controller's flag), read by the mixer as
// the animation plays and by the time controllers (a species' timeline of its day).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of events, each the
// beta PDB's animEventUnit_s head (animEvent_Common_Structure_s: cycle, cycleEnd, eventId, flags; then the unit's extra
// word, 0 in every retail event) and its type's data, the beta's animEventExtra_<type>_s with each name an aid or a
// hash, padded to the size the event type table (0x82BF61D0, kEventTypes below) gives the type. An event of type 0
// (animEvent_Null) ends the run. 59 of the 99 types occur besides the end event, 29 of them with data; their layouts are
// below by the PDB's names (checked over every retail event: every byte is a member or zero).
//
// The json keeps the events in order, the end event last, each its type (eventId: the type's name without
// "animEvent_"), cycle, cycleEnd, flags and its data's members by the PDB's names (an aid as its asset's name, a cue
// hash as its number, text up to its zero):
//
//   {"asset": "aid_animevents_pinata_actor_animal_ant_cheer1", "aid": "0a36bbbe38e0bad4", "events": [
//    {"eventId": "PlayCue_Vocal", "cycle": 0.0254, "cycleEnd": 0.0, "flags": 0, "channel": 1, "cue": 3217611589, "prob": 1.0},
//    {"eventId": "Null", "cycle": 0.0, "cycleEnd": 0.0, "flags": 0}
//   ], "afterEnd": []}
//
// Two assets hold events after their end event (aid_animevents_pinata_actor_animal_foxnew_fight_hitmedium, an effect;
// _actor_helper_ruffian2_destroykick, a sound and a vandalise), each run ended by its own end event. No reader of the game
// reaches them; they are kept in "afterEnd" so nothing of the asset is lost.
//
// Refused: a type past the table, a type with data whose layout is not known here (no retail event has one), a byte no
// member holds that is not zero, text without its zero or with bytes after it, a run that does not end the asset.

#include <array>
#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Field;
using fields::Json;
using fields::Scalar;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"animevents"};
constexpr std::string_view kFolder = "animevents/";
constexpr uint32_t kHeadBytes = 16;  // animEventUnit_s
constexpr uint32_t kEventIdAt = 8;

// The event type table (0x82BF61D0): each type's name without "animEvent_" and its events' size.
struct EventType {
  std::string_view name;
  uint32_t size;
};
constexpr EventType kEventTypes[] = {
    {"Null", 0x10},  // 0
    {"AtomicSection1", 0x10},  // 1
    {"AttackVolume1", 0x18},  // 2
    {"DebugPrint", 0x50},  // 3
    {"DisableVolume", 0x18},  // 4
    {"FadeOutStream", 0x18},  // 5
    {"FootDown", 0x20},  // 6
    {"Invulnerability", 0x18},  // 7
    {"LookAtDisable", 0x18},  // 8
    {"VelocityBoost", 0x18},  // 9
    {"VelocityBoostToYaw", 0x18},  // 10
    {"WeaponAttackVolume1", 0x18},  // 11
    {"FxNextGen_CreateEmitter", 0xB8},  // 12
    {"SetActorFlag", 0x40},  // 13
    {"BodyImpactFloor", 0x10},  // 14
    {"BodyImpactWall", 0x10},  // 15
    {"CreateAndAttachProjectile", 0x18},  // 16
    {"FxNextGen_CreateEmitterLocatorId", 0xB8},  // 17
    {"Breath", 0x10},  // 18
    {"InsertScare", 0x10},  // 19
    {"DeleteWeapon", 0x18},  // 20
    {"CreateAndAttachWeapon", 0x18},  // 21
    {"InsertCameraShake", 0x30},  // 22
    {"WeaponSwing", 0x10},  // 23
    {"InsertFright", 0x18},  // 24
    {"ActorLimbChange", 0x18},  // 25
    {"ActorProjectileThrow", 0x18},  // 26
    {"ActorWeaponPlace", 0x10},  // 27
    {"PlayCue_Impact", 0x20},  // 28
    {"PlayCue_Looping", 0x20},  // 29
    {"PlayCue_Vocal", 0x20},  // 30
    {"KillCue_Looping", 0x18},  // 31
    {"PlayCue_Vocal2", 0x20},  // 32
    {"PlayCue_FootStep", 0x20},  // 33
    {"PinataTime_SetFlag", 0x18},  // 34
    {"PinataTime_SetFlagDuration", 0x20},  // 35
    {"ExecAsset", 0x18},  // 36
    {"InsertMotionBlur", 0x20},  // 37
    {"FxNextGen_CreateEmitterVolumeMask", 0xB8},  // 38
    {"FxNextGen_CreateEmitterJointId", 0xB8},  // 39
    {"KickedUp", 0x28},  // 40
    {"InsertRumble", 0x20},  // 41
    {"InsertFxCustom", 0x18},  // 42
    {"TriggerWeaponCallout", 0x50},  // 43
    {"TriggerProjectileCallout", 0x50},  // 44
    {"CreateAndAttachProjectileToLocator", 0x20},  // 45
    {"DisableInput", 0x18},  // 46
    {"PlayCue_VocalIfNotActive", 0x20},  // 47
    {"PlayCue_MultiChannel", 0x20},  // 48
    {"SetSwitch", 0x18},  // 49
    {"Pinata_AvatarShake", 0x18},  // 50
    {"Pinata_Soil", 0x18},  // 51
    {"Pinata_SetTargetYOffset", 0x18},  // 52
    {"Pinata_SetSwitch", 0x20},  // 53
    {"Pinata_SetScale", 0x18},  // 54
    {"Pinata_TriggerProduce", 0x10},  // 55
    {"Pinata_Blink", 0x18},  // 56
    {"Pinata_Mood", 0x18},  // 57
    {"SetActorFlagNotFlushed", 0x40},  // 58
    {"PinataTime_SetResidencyCheck", 0x10},  // 59
    {"SetColourDisplacement", 0x18},  // 60
    {"CreateAndAttachPinataProjectile", 0x10},  // 61
    {"TriggerCallout", 0x58},  // 62
    {"PlayCue_Bif", 0x18},  // 63
    {"WalkLeap", 0x10},  // 64
    {"Pinata_Fly_Flap", 0x10},  // 65
    {"Pinata_ValueIncrease", 0x18},  // 66
    {"Pinata_ToggleGravity", 0x18},  // 67
    {"Pinata_CheckForSameSpecies", 0x10},  // 68
    {"Pinata_Eat", 0x10},  // 69
    {"Pinata_SwitchPlantForVeg", 0x10},  // 70
    {"Pinata_ConfiscateTool", 0x10},  // 71
    {"Pinata_Water", 0x10},  // 72
    {"Pinata_ClickFingers", 0x10},  // 73
    {"Pinata_LaunchSweet", 0x228},  // 74
    {"Pinata_OpenGate", 0x10},  // 75
    {"Pinata_CloseGate", 0x10},  // 76
    {"Pinata_DastardosKillAnimal", 0x10},  // 77
    {"Pinata_SetAlphaFade", 0x20},  // 78
    {"Pinata_Drink", 0x10},  // 79
    {"Pinata_Scare", 0x10},  // 80
    {"Pinata_WaterStart", 0x10},  // 81
    {"Pinata_WaterEnd", 0x10},  // 82
    {"Pinata_Talk", 0x10},  // 83
    {"Pinata_ProduceSeed", 0x10},  // 84
    {"Pinata_ThrowSeed", 0x10},  // 85
    {"Pinata_SpecialAbilityEffect", 0x10},  // 86
    {"Pinata_SpecialAbilityNotifyTarget", 0x18},  // 87
    {"PinataTime_RechargeSpecialAbility", 0x10},  // 88
    {"Pinata_RuffianVandalise", 0x10},  // 89
    {"FreezeJoint", 0x18},  // 90
    {"Pinata_ProfessorLookedAround", 0x10},  // 91
    {"Pinata_StartSuck", 0x10},  // 92
    {"Pinata_LatchGate", 0x10},  // 93
    {"Pinata_RotTarget", 0x10},  // 94
    {"Pinata_DryUpTarget", 0x10},  // 95
    {"Pinata_CoughUpSoilRaiseDS", 0x10},  // 96
    {"Pinata_RemoveSurface", 0x10},  // 97
    {"Pinata_ToyPodRequestResponse", 0x10},  // 98
};
constexpr uint32_t kEventTypeCount = sizeof(kEventTypes) / sizeof(kEventTypes[0]);
static_assert(kEventTypeCount == 99);

// Every event's head: its common part (the eventId is written as its type's name).
constexpr Field kCommon[] = {{"cycle", Scalar::kF32, 0}, {"cycleEnd", Scalar::kF32, 4}, {"flags", Scalar::kU16, 10}};

// The data of the retail types, from +16 (animEventExtra_<type>_s and the members the PDB puts in the structure itself).
constexpr Field kDisableVolume[] = {{"label", Scalar::kI16, 16}, {"mask", Scalar::kU32, 20}};
constexpr Field kFootDown[] = {{"leftRight", Scalar::kU32, 16}, {"adjustForModelScale", Scalar::kI32, 20}, {"which", Scalar::kI32, 24}};
// The four emitter types differ in their third member only: where the emitter is made.
constexpr std::array<Field, 9> EmitterFields(std::string_view third, Scalar scalar) {
  return {{{"emitterAid", Scalar::kAid, 16}, {third, scalar, 24}, {"useEventDuration", Scalar::kI32, 28}, {"adjustForModelScale", Scalar::kI32, 32}, {"passOnAvatarRotation", Scalar::kI32, 36}, {"prob", Scalar::kF32, 40}, {"channel", Scalar::kI32, 44}, {"cue", Scalar::kText, 48, 128}, {"scale", Scalar::kF32, 176}}};
}
constexpr std::array<Field, 9> kCreateEmitter = EmitterFields("volumeMask", Scalar::kU32);
constexpr std::array<Field, 9> kCreateEmitterLocatorId = EmitterFields("locatorId", Scalar::kU16);
constexpr std::array<Field, 9> kCreateEmitterJointId = EmitterFields("jointId", Scalar::kI32);
constexpr Field kInsertCameraShake[] = {
    {"dir", Scalar::kI32, 16}, {"power", Scalar::kF32, 20}, {"decay", Scalar::kF32, 24}, {"setSource", Scalar::kI32, 28},
    {"radiusInner", Scalar::kF32, 32}, {"radiusOuter", Scalar::kF32, 36}, {"adjustForModelScale", Scalar::kI32, 40},
};
constexpr Field kPlayCue[] = {{"channel", Scalar::kI32, 16}, {"cue", Scalar::kU32, 20}, {"prob", Scalar::kF32, 24}};
constexpr Field kChannel[] = {{"channel", Scalar::kI32, 16}};
constexpr Field kSetFlag[] = {{"flagId", Scalar::kI32, 16}, {"set", Scalar::kI32, 20}};
constexpr Field kSetFlagDuration[] = {{"flagId", Scalar::kI32, 16}, {"set", Scalar::kI32, 20}, {"setOut", Scalar::kI32, 24}};
constexpr Field kInsertRumble[] = {{"rumbleAid", Scalar::kAid, 16}, {"adjustForModelScale", Scalar::kI32, 24}, {"privateFlag", Scalar::kI32, 28}};
constexpr Field kSetSwitch[] = {{"switchId", Scalar::kI32, 16}, {"state", Scalar::kI32, 20}};
constexpr Field kType[] = {{"type", Scalar::kI32, 16}};
constexpr Field kMood[] = {{"type", Scalar::kI32, 16}, {"timeOut", Scalar::kF32, 20}};
constexpr Field kColourDisplacement[] = {{"base", Scalar::kI32, 16}, {"target", Scalar::kI32, 20}};
constexpr Field kTriggerCallout[] = {{"calloutId", Scalar::kText, 16, 64}, {"passAvatarRotation", Scalar::kI32, 80}};
constexpr Field kValueIncrease[] = {{"valueIncrease", Scalar::kF32, 16}};
constexpr Field kToggleGravity[] = {{"enableGravity", Scalar::kI32, 16}};
constexpr Field kLaunchSweet[] = {
    {"sweetTag", Scalar::kText, 16, 256}, {"secondaryTag", Scalar::kText, 272, 256}, {"secondaryProbability", Scalar::kF32, 528}, {"locatorId", Scalar::kU16, 532},
    {"launchSpeed", Scalar::kF32, 536}, {"numSweets", Scalar::kU8, 540}, {"launchSpread", Scalar::kF32, 544},
};
constexpr Field kSetAlphaFade[] = {{"fadeStart", Scalar::kF32, 16}, {"fadeEnd", Scalar::kF32, 20}, {"baseAlpha", Scalar::kF32, 24}, {"targetAlpha", Scalar::kF32, 28}};
constexpr Field kNotifyTarget[] = {{"msg", Scalar::kU32, 16}};

// The data fields of a type; none (and false) for a type with data this does not know.
bool DataFields(uint32_t id, std::span<const Field>* fields) {
  switch (id) {
    case 4: *fields = kDisableVolume; return true;
    case 6: *fields = kFootDown; return true;
    case 12: case 38: *fields = kCreateEmitter; return true;
    case 17: *fields = kCreateEmitterLocatorId; return true;
    case 39: *fields = kCreateEmitterJointId; return true;
    case 22: *fields = kInsertCameraShake; return true;
    case 28: case 29: case 30: case 32: case 33: case 47: case 48: *fields = kPlayCue; return true;
    case 31: *fields = kChannel; return true;
    case 34: *fields = kSetFlag; return true;
    case 35: *fields = kSetFlagDuration; return true;
    case 41: *fields = kInsertRumble; return true;
    case 49: *fields = kSetSwitch; return true;
    case 56: *fields = kType; return true;
    case 57: *fields = kMood; return true;
    case 60: *fields = kColourDisplacement; return true;
    case 62: *fields = kTriggerCallout; return true;
    case 66: *fields = kValueIncrease; return true;
    case 67: *fields = kToggleGravity; return true;
    case 74: *fields = kLaunchSweet; return true;
    case 78: *fields = kSetAlphaFade; return true;
    case 87: *fields = kNotifyTarget; return true;
    default:
      *fields = {};
      return kEventTypes[id].size == kHeadBytes;
  }
}

std::string EventsFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({EventsFile(owner), owner.name});
}

// One run of events from `at` to its end event, into out; false with *why set for an event this refuses.
bool ReadRun(std::span<const uint8_t> data, size_t& at, const AidNames& aids, std::vector<Json>& out, std::map<std::string, uint32_t>& counts, std::string* why) {
  for (;;) {
    if (data.size() - at < kHeadBytes) {
      *why = std::format("the events end at +0x{:X} without their end event", at);
      return false;
    }
    const uint32_t id = LoadBigU16(data.data() + at + kEventIdAt);
    if (id >= kEventTypeCount) {
      *why = std::format("its event at +0x{:X} is of type {}, past the event type table", at, id);
      return false;
    }
    const EventType& type = kEventTypes[id];
    std::span<const Field> data_fields;
    if (!DataFields(id, &data_fields)) {
      *why = std::format("its event at +0x{:X} is a {} event, a type with data whose layout is not known", at, type.name);
      return false;
    }
    if (data.size() - at < type.size) {
      *why = std::format("its {} event at +0x{:X} runs past the asset", type.name, at);
      return false;
    }
    const std::span<const uint8_t> record = data.subspan(at, type.size);
    std::vector<Field> all(std::begin(kCommon), std::end(kCommon));
    all.push_back({"eventId", Scalar::kU16, kEventIdAt});
    all.insert(all.end(), data_fields.begin(), data_fields.end());
    Json event = {{"eventId", type.name}};
    if (!fields::Write(kCommon, record, aids, event, why) || !fields::Write(data_fields, record, aids, event, why) || !fields::RestZero(all, record, 0, why)) {
      *why = std::format("its {} event at +0x{:X}: {}", type.name, at, *why);
      return false;
    }
    out.push_back(std::move(event));
    ++counts[std::string(type.name)];
    at += type.size;
    if (id == 0) return true;
  }
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = EventsFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an animevents caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> events, after_end;
  std::map<std::string, uint32_t> counts, after_counts;
  std::string why;
  size_t at = 0;
  if (!ReadRun(data, at, work.aid_names, events, counts, &why)) return fail(why);
  while (at < data.size()) {
    if (!ReadRun(data, at, work.aid_names, after_end, after_counts, &why)) return fail("after its end event, " + why);
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"events", events}, {"afterEnd", after_end}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"events", events.size()}, {"after_end", after_end.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "events", "after_end"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("events", 0)), std::to_string(facts.value("after_end", 0))};
}

// The run's events by type, the end events left out.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  uint64_t after_end = 0;
  for (const OutputRecord* record : outputs) {
    after_end += record->facts.value("after_end", 0u);
    if (!record->facts.contains("types")) continue;
    for (const auto& [name, count] : record->facts["types"].items()) counts[name] += count.get<uint64_t>();
  }
  uint64_t total = 0;
  std::string list;
  for (const auto& [name, count] : counts) {
    if (name == "Null") continue;
    total += count;
    list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  }
  summary.lines.push_back(std::format("Anim events: {} tables, {} events ({}), {} events after an end event", outputs.size(), total, list, after_end));
}

}  // namespace

extern const Converter kAnimEventsConverter;
const Converter kAnimEventsConverter{
    .name = "animevents",
    .option = "animevents",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"animevents.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
