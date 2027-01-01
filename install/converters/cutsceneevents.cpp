// The cutsceneevents converter (docs/native_install.md 10.4, Cutscene and cutsceneevents): the 467 cutscene event
// assets, aid_cutsceneevents_<name>_camera, each to one json file, content/cutsceneevents/<name>.json. A cutscene event
// asset is a cutscene's own event list: the sounds, effects, camera shakes, rumbles, switches and screen effects that
// happen at points of its time line. The cutscene player opens it beside its cutscene (meOpenNamedEventForCutscene,
// 821F7F98) and runs the events due in each step (meEventsExec, 821F6698), each by the handler of its event id.
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of events, each
// the common part (cutsceneEvent_Common_Structure_s: startSeconds, endSeconds, eventId) and its id's members, the next
// event at the size the event size table (0x82BF7510) gives its id, ended by an event of id 0. Fifteen ids occur, their
// layouts below by the names the native handlers' structures give them (game/cutscene/cutscene_types.h; the beta PDB's
// where they are known, proposed for PlaySfx's pitch and the whole of SetDepthOfField, whose handler, 821F5CF8, writes
// the scene's four depth of field distances), checked over every retail event: every byte is a member or zero.
//
// The json keeps the events in order, one a line, each its id by name, its times and its members (an aid as its asset's
// name, a list for an array: a colour's three bytes, an envelope's eight keys); the end event is not written (the list
// ends where the events do):
//
//   {"asset": "aid_cutsceneevents_pinata_actor_animal_ant_appear_camera", "aid": "...", "events": [
//    {"eventId": "PlaySfx3D", "startSeconds": 0.2226, "endSeconds": 0.0, "cue": 31672966, "volume": 1.0, "pitch": 0.0, "tag": 0}
//   ]}
//
// Refused: an id past the size table, an id with members whose layout is not known here (no retail event has one), a
// byte no member holds that is not zero, a run that does not end in its end event at the asset's last byte.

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
constexpr std::string_view kTypes[] = {"cutsceneevents"};
constexpr std::string_view kFolder = "cutsceneevents/";
constexpr uint32_t kEventIdAt = 8;

// The event size table (0x82BF7510): the step from an event of each id to the next.
constexpr uint32_t kEventSizes[] = {
    16, 24, 32, 80, 24, 16, 32, 16, 16, 24, 16, 16, 32, 16, 32, 296, 24, 48, 16, 40, 16, 88,
    24, 48, 48, 48, 24, 24, 40, 16, 24, 64, 32, 48, 32, 24, 40, 104, 32, 16, 40, 40, 16, 24,
};
constexpr uint32_t kEventIds = sizeof(kEventSizes) / sizeof(kEventSizes[0]);

// Every event's times (its eventId is written as its name).
constexpr Field kCommon[] = {{"startSeconds", Scalar::kF32, 0}, {"endSeconds", Scalar::kF32, 4}};

// The members of the retail ids, from +12. A name given twice is a list; "list.member" a member of a list of objects.
constexpr Field kPlaySfx[] = {{"cue", Scalar::kU32, 12}, {"volume", Scalar::kF32, 16}, {"pitch", Scalar::kF32, 20}};
constexpr Field kPlaySfx3D[] = {{"cue", Scalar::kU32, 12}, {"volume", Scalar::kF32, 16}, {"pitch", Scalar::kF32, 20}, {"tag", Scalar::kI32, 24}};
constexpr Field kLoopSfx[] = {{"channel", Scalar::kI32, 12}, {"cue", Scalar::kU32, 16}, {"volume", Scalar::kF32, 20}, {"pitch", Scalar::kF32, 24}, {"tag", Scalar::kI32, 28}};
constexpr Field kCreateEmitter[] = {
    {"tag", Scalar::kU8, 12}, {"emitterAid", Scalar::kAid, 16}, {"locator", Scalar::kU32, 24}, {"timed", Scalar::kU32, 28},
    {"scale", Scalar::kF32, 32}, {"probability", Scalar::kF32, 36}, {"sfx", Scalar::kU32, 40}, {"sfxCue", Scalar::kU32, 44},
};
constexpr Field kInsertRumble[] = {{"tag", Scalar::kU8, 12}, {"rumbleAid", Scalar::kAid, 16}};
constexpr Field kInsertCameraShake[] = {
    {"tag", Scalar::kU8, 12}, {"dir", Scalar::kU32, 16}, {"power", Scalar::kF32, 20}, {"decay", Scalar::kF32, 24}, {"setSource", Scalar::kU32, 28},
    {"radiusInner", Scalar::kF32, 32}, {"radiusOuter", Scalar::kF32, 36}, {"adjustForModelScale", Scalar::kU32, 40},
};
constexpr Field kSetGrayscaleRemapping[] = {{"tag", Scalar::kU8, 12}, {"startValue", Scalar::kF32, 16}, {"endValue", Scalar::kF32, 20}};
constexpr Field kSetColourDisplacement[] = {
    {"tag", Scalar::kU8, 12}, {"targetState", Scalar::kU32, 16}, {"blend", Scalar::kF32, 20}, {"enable", Scalar::kU32, 24},
    {"previousTargetState", Scalar::kU32, 28}, {"previousFrameTargetState", Scalar::kU32, 32},
};
constexpr Field kInsertCameraShakeEnvelope[] = {
    {"tag", Scalar::kU8, 12}, {"dir", Scalar::kU32, 16}, {"power", Scalar::kF32, 20},
    {"envelope.keyCycle", Scalar::kF32, 24}, {"envelope.rate", Scalar::kF32, 28}, {"envelope.keyCycle", Scalar::kF32, 32}, {"envelope.rate", Scalar::kF32, 36},
    {"envelope.keyCycle", Scalar::kF32, 40}, {"envelope.rate", Scalar::kF32, 44}, {"envelope.keyCycle", Scalar::kF32, 48}, {"envelope.rate", Scalar::kF32, 52},
    {"envelope.keyCycle", Scalar::kF32, 56}, {"envelope.rate", Scalar::kF32, 60}, {"envelope.keyCycle", Scalar::kF32, 64}, {"envelope.rate", Scalar::kF32, 68},
    {"envelope.keyCycle", Scalar::kF32, 72}, {"envelope.rate", Scalar::kF32, 76}, {"envelope.keyCycle", Scalar::kF32, 80}, {"envelope.rate", Scalar::kF32, 84},
    {"setSource", Scalar::kU32, 88}, {"radiusInner", Scalar::kF32, 92}, {"radiusOuter", Scalar::kF32, 96}, {"adjustForModelScale", Scalar::kU32, 100},
};
constexpr Field kSetDepthOfField[] = {{"nearBoundDistance", Scalar::kF32, 12}, {"nearFocusDistance", Scalar::kF32, 16}, {"farBoundDistance", Scalar::kF32, 20}, {"farFocusDistance", Scalar::kF32, 24}};
constexpr Field kSetSwitch[] = {{"tag", Scalar::kU8, 12}, {"id", Scalar::kU8, 13}, {"state", Scalar::kU8, 14}};
constexpr Field kSetDesaturation[] = {
    {"initialDesaturateScalar", Scalar::kF32, 12}, {"initialGainScalar", Scalar::kF32, 16}, {"initialRgb", Scalar::kU8, 20}, {"initialRgb", Scalar::kU8, 21}, {"initialRgb", Scalar::kU8, 22},
    {"finalDesaturateScalar", Scalar::kF32, 24}, {"finalGainScalar", Scalar::kF32, 28}, {"finalRgb", Scalar::kU8, 32}, {"finalRgb", Scalar::kU8, 33}, {"finalRgb", Scalar::kU8, 34},
    {"fadeOut", Scalar::kU32, 36},
};
constexpr Field kSetBackgroundSwitch[] = {{"id", Scalar::kU8, 12}, {"state", Scalar::kU8, 13}};

// An event id the retail lists hold: its name in the json (the beta's event name without "cutsceneEvent_") and its
// members.
struct EventType {
  uint32_t id;
  std::string_view name;
  std::span<const Field> fields;
};
constexpr EventType kEventTypes[] = {
    {0, "Null", {}},
    {1, "PlaySfx", kPlaySfx},
    {2, "PlaySfx3D", kPlaySfx3D},
    {12, "LoopSfx", kLoopSfx},
    {23, "FxNextGen_CreateEmitterLocatorId", kCreateEmitter},
    {24, "FxNextGen_CreateEmitterVolumeMask", kCreateEmitter},
    {25, "FxNextGen_CreateEmitterJointId", kCreateEmitter},
    {26, "InsertRumble", kInsertRumble},
    {33, "InsertCameraShake", kInsertCameraShake},
    {35, "SetGrayscaleRemapping", kSetGrayscaleRemapping},
    {36, "SetColourDisplacement", kSetColourDisplacement},
    {37, "InsertCameraShakeEnvelope", kInsertCameraShakeEnvelope},
    {38, "SetDepthOfField", kSetDepthOfField},
    {39, "SetSwitch", kSetSwitch},
    {40, "SetDesaturation", kSetDesaturation},
    {42, "SetBackgroundSwitch", kSetBackgroundSwitch},
};

const EventType* FindType(uint32_t id) {
  for (const EventType& type : kEventTypes) {
    if (type.id == id) return &type;
  }
  return nullptr;
}

// One member's value into the event: a name given more than once becomes a list of its values, "list.member" a member
// of the list's last object (a new object when that one has the member already).
void Put(Json& event, std::span<const Field> fields, std::string_view name, Json value) {
  const size_t dot = name.find('.');
  if (dot != std::string_view::npos) {
    Json& list = event[std::string(name.substr(0, dot))];
    const std::string member(name.substr(dot + 1));
    if (list.empty() || list.back().contains(member)) list.push_back(Json::object());
    list.back()[member] = std::move(value);
    return;
  }
  size_t uses = 0;
  for (const Field& field : fields) uses += field.name == name ? 1 : 0;
  if (uses > 1) {
    event[std::string(name)].push_back(std::move(value));
  } else {
    event[std::string(name)] = std::move(value);
  }
}

std::string EventsFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({EventsFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = EventsFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a cutsceneevents caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> events;
  std::map<std::string, uint32_t> counts;
  size_t at = 0;
  for (;;) {
    if (data.size() < at + kEventSizes[0]) return fail(std::format("the events end at +0x{:X} without their end event", at));
    const uint32_t id = LoadBigU16(data.data() + at + kEventIdAt);
    if (id >= kEventIds) return fail(std::format("its event at +0x{:X} has id {}, past the event size table", at, id));
    const EventType* type = FindType(id);
    if (type == nullptr) return fail(std::format("its event at +0x{:X} has id {}, whose members are not known (no retail event has it)", at, id));
    const uint32_t size = kEventSizes[id];
    if (data.size() < at + size) return fail(std::format("its {} event at +0x{:X} runs past the asset", type->name, at));
    const std::span<const uint8_t> record = data.subspan(at, size);
    std::vector<Field> all(std::begin(kCommon), std::end(kCommon));
    all.push_back({"eventId", Scalar::kU16, kEventIdAt});
    all.insert(all.end(), type->fields.begin(), type->fields.end());
    std::string why;
    if (!fields::RestZero(all, record, 0, &why)) return fail(std::format("its {} event at +0x{:X}: {}", type->name, at, why));
    if (id == 0) {
      if (at + size != data.size()) return fail(std::format("its end event at +0x{:X} is not at its end ({} bytes)", at, data.size()));
      break;
    }
    Json event = {{"eventId", type->name}};
    if (!fields::Write(kCommon, record, work.aid_names, event, &why)) return fail(std::format("its {} event at +0x{:X}: {}", type->name, at, why));
    for (const Field& field : type->fields) {
      Json value;
      if (!fields::FieldJson(field, record, work.aid_names, value, &why)) return fail(std::format("its {} event at +0x{:X}: {}", type->name, at, why));
      Put(event, type->fields, field.name, std::move(value));
    }
    events.push_back(std::move(event));
    ++counts[std::string(type->name)];
    at += size;
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"events", events}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"events", events.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "events"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("events", 0))}; }

// The run's events by id.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  for (const OutputRecord* record : outputs) {
    if (!record->facts.contains("types")) continue;
    for (const auto& [name, count] : record->facts["types"].items()) counts[name] += count.get<uint64_t>();
  }
  uint64_t total = 0;
  std::string list;
  for (const auto& [name, count] : counts) {
    total += count;
    list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  }
  summary.lines.push_back(std::format("Cutscene events: {} lists, {} events ({})", outputs.size(), total, list));
}

}  // namespace

extern const Converter kCutsceneEventsConverter;
const Converter kCutsceneEventsConverter{
    .name = "cutsceneevents",
    .option = "cutsceneevents",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"cutsceneevents.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
