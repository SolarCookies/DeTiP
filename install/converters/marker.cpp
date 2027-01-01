// The marker converter (docs/native_install.md 2.4 and 10.4): every markers asset (type marker, 206 in the retail build:
// each level's placed objects, points, sounds, effects and spots) to one json file, content/marker/<name>.json. Each is
// the only asset of a plain caff, one .data section with no relocations: its markers back to back, big endian, each the
// 44 byte common part (type, unique id, child id, position, rotation, scale, the two network flags) and its type's own
// fields, its length fixed by its type (the marker size table at 0x82117420), up to a type 0 marker that ends it
// (docs/re/marker_lists.md).
//
// The game reads each asset as its native record (game/marker/marker_types.h: an array of marker::marker_s, one a
// marker, the type 0 marker last), which the marker loader (assets/loaders/marker.cpp) fills by name. So the
// json gives the markers in order, each its type by name (the beta's marker enum, retail's own named after their
// readers, "Type<n>" for the ones nothing names), its common part and its type's fields by the record's member names,
// each at its own width and kind; the type 0 marker is not written, the list ends after its last marker:
//
//   {"asset": "aid_marker_pinata_game_newfrontend_garden", "aid": "...",
//    "markers": [
//     {"type": "Avatar", "uniqueId": 12, "childId": 0, "pos": [1.5, 0, -3], "pyr": [0, 1.57, 0], "scale": 1,
//      "onlyCreateOnHost": 0, "createLocalInNetGame": 0, "modelAid": "aid_model_...", ...}]}
//
// Words are numbers (signed or not as the member is), floats the shortest decimal that reads back to the same float,
// asset ids the asset's name (16 hex digits for an aid no asset of the index has, empty for none), text as text.
// What a type's layout names nothing for (the common part's unused half word, the word before an 8 byte aligned aid,
// the padding at a marker's end) must be zero, and the converter refuses an asset where it is not, so the json holds
// the whole asset.

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/game_index.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"marker"};
constexpr std::string_view kFolder = "marker/";

// ---------------------------------------------------------------------------------------------------------------------
// The marker types
// ---------------------------------------------------------------------------------------------------------------------

// The bytes of each marker by its type, the retail marker size table at 0x82117420 (types 0 to 46).
constexpr uint32_t kMarkerSizes[] = {
    48, 48, 56, 88, 96, 128, 48, 136, 112, 48, 64, 48, 144, 56, 56, 48, 48, 64, 56, 120, 120, 64, 48, 64,
    96, 56, 80, 48, 88, 64, 96, 48, 56, 48, 48, 48, 48, 48, 64, 64, 48, 48, 48, 48, 48, 96, 96,
};
constexpr uint32_t kTypeCount = sizeof(kMarkerSizes) / sizeof(kMarkerSizes[0]);
static_assert(kTypeCount == 47);

constexpr uint32_t kEnd = 0;

// The common part every marker starts with (marker_Common_Structure_s), after its type half word.
constexpr std::string_view kCommonFields = "u16 uniqueId@2;u16 childId@4;f32[3] pos@8;f32[3] pyr@20;f32 scale@32;i32 onlyCreateOnHost@36;i32 createLocalInNetGame@40";

// The avatar marker's fields, which the race's helpers and the show's crowd hold too.
#define DETIP_MARKER_AVATAR "aid modelAid@48;aid animAid@56;aid animEventsAid@64;u32 modelOverride@72;i32 alwaysVisible@76;i32 dontAnimateWhenCulled@80"

// A type and its own fields as "<type> <name>@<offset>;" with the types u8 i8 u16 i32 u32 f32 f32[N] aid char[N]. The
// names are the native record's (game/marker/marker_types.h, kMarkerTypeNames and the members of each type's
// structure), at the offsets stage 1's readers read them. A type not listed has no fields of its own.
struct TypeLayout {
  uint32_t type;
  std::string_view name;
  std::string_view fields;
};

// clang-format off
constexpr TypeLayout kLayouts[] = {
    {3, "Avatar", DETIP_MARKER_AVATAR},
    {6, "SoundSource", "u32 cue@44"},
    {7, "Region", "u8 regionId@44;u8 flags@45;f32 radius@48;char[64] tag@52;i32 cameraMode@116;i32 distance@120;i32 pivot@124;i32 alert@128"},
    {8, "Emitter", "aid aid@48;aid secondAid@56;f32[3] unknown40@64;f32 unknown4C@76;u32 unknown50@80;f32[4] unknown54@84;f32[3] unknown64@100"},
    {11, "CameraStart", "i32 id@44"},
    {12, "RegionBox", "u8 regionId@44;u8 flags@45;f32 radiusX@48;f32 radiusY@52;f32 radiusZ@56;char[64] tag@60;i32 cameraMode@124;i32 distance@128;i32 pivot@132;i32 alert@136"},
    {13, "AvatarParams", "aid aid@48"},
    {14, "FakeTarget", "f32 height@44;f32 radius@48"},
    {19, "CameraMoveTo", "char[64] moveName@44;f32[3] posFocal@108"},
    {21, "PinataSpawn", "u16 spawnPoint@44;f32 unknown30@48;u32 kind@52;i32 entryType@56"},
    {25, "PinataPlaceObj", "f32 radius@44;aid groupAid@48"},
    {26, "PinataCutsceneAnimal", "aid modelAid@48;aid animAid@56;aid animName@64;u32 cutsceneNum@72"},
    {27, "PinataPlaceTag", "i32 tag@44"},
    {28, "PinataBackgroundProp", "u32 chance@44;i32 tag1@48;i32 tag2@52;i32 tag3@56"},
    {31, "Live_StartingPos", "i8 group@44"},
    {32, "PinataRacePodium", "u8 playerIndex@44;u32 racePos@48"},
    {37, "MapProp", "i32 tag@44"},
    {38, "GardenFeature", "aid aid@48;u32 snap@56"},
    {39, "ShowContender", "aid nameAid@48;i32 rank@56"},
    {45, "RaceHelper", DETIP_MARKER_AVATAR ";i32 helperTag@88"},
    {46, "ShowCrowd", DETIP_MARKER_AVATAR ";i32 competitor@88"},
};
// clang-format on

#undef DETIP_MARKER_AVATAR

// The names of the types with no fields of their own (the beta's enum, retail's own), by type.
constexpr std::string_view kTypeNames[kTypeCount] = {
    "Null", "Dummy", "Player", "Avatar", "Actor", "Weapon", "SoundSource", "Region", "Emitter", "WalkInCamera", "Destination", "CameraStart",
    "RegionBox", "AvatarParams", "FakeTarget", "ThrowTo", "EvadeDestination", "Collectable", "ClimbPole", "CameraMoveTo", "BotCommandHint",
    "PinataSpawn", "PinataDestination", "Vehicle", "Gate", "PinataPlaceObj", "PinataCutsceneAnimal", "PinataPlaceTag", "PinataBackgroundProp",
    "VehicleBlock", "DestructibleProp", "Live_StartingPos", "PinataRacePodium", "PinataChallengeCrate", "PinataGardenFeatureAnimalPen",
    "PinataGardenFeatureFlowerBed", "PinataGardenFeaturePond", "MapProp", "GardenFeature", "ShowContender", "Type40", "RaceRacerFan",
    "RaceAnimalFan", "Type43", "Type44", "RaceHelper", "ShowCrowd",
};

enum class Scalar { kU8, kI8, kU16, kU32, kI32, kF32, kAid, kChar };

struct Field {
  std::string_view name;
  Scalar scalar = Scalar::kU32;
  uint32_t count = 1;  // floats in a row for f32[N]
  uint32_t width = 4;  // bytes in all
  uint32_t offset = 0;
};

struct Type {
  std::string_view name;
  uint32_t size = 0;
  std::vector<Field> fields;  // the common part's, then the type's own
};

struct Types {
  std::vector<Type> types;  // by type number
  std::string problem;      // a layout that does not parse or overlaps: a bug of this file
};

// One "<type> <name>@<offset>" into a field; false when it does not parse.
bool ParseField(std::string_view item, Field& field) {
  const size_t space = item.find(' ');
  const size_t at = item.rfind('@');
  if (space == std::string_view::npos || at == std::string_view::npos || at < space) return false;
  const std::string_view type = item.substr(0, space);
  field.name = item.substr(space + 1, at - space - 1);
  const std::string_view offset = item.substr(at + 1);
  std::from_chars(offset.data(), offset.data() + offset.size(), field.offset);
  if (type == "u8" || type == "i8") {
    field.scalar = type == "u8" ? Scalar::kU8 : Scalar::kI8;
    field.width = 1;
  } else if (type == "u16") {
    field.scalar = Scalar::kU16;
    field.width = 2;
  } else if (type == "u32") {
    field.scalar = Scalar::kU32;
  } else if (type == "i32") {
    field.scalar = Scalar::kI32;
  } else if (type == "f32") {
    field.scalar = Scalar::kF32;
  } else if (type == "aid") {
    field.scalar = Scalar::kAid;
    field.width = 8;
  } else if (type.starts_with("f32[") && type.ends_with("]")) {
    field.scalar = Scalar::kF32;
    std::from_chars(type.data() + 4, type.data() + type.size() - 1, field.count);
    field.width = 4 * field.count;
  } else if (type.starts_with("char[") && type.ends_with("]")) {
    field.scalar = Scalar::kChar;
    std::from_chars(type.data() + 5, type.data() + type.size() - 1, field.width);
  } else {
    return false;
  }
  return field.width != 0;
}

// The fields of a layout string added to a type, each checked to lie within it and overlap no other.
void AddFields(std::string_view fields, Type& type, std::vector<bool>& covered, std::string& problem) {
  for (size_t at = 0; at < fields.size();) {
    const size_t end = std::min(fields.find(';', at), fields.size());
    const std::string_view item = fields.substr(at, end - at);
    Field field;
    const bool parsed = ParseField(item, field) && field.offset + field.width <= type.size;
    for (uint32_t i = 0; parsed && i < field.width; ++i) {
      if (covered[field.offset + i] && problem.empty()) problem = std::format("the type {}'s field {} overlaps another", type.name, field.name);
      covered[field.offset + i] = true;
    }
    if (!parsed && problem.empty()) problem = std::format("the type {} does not parse at \"{}\"", type.name, item);
    if (field.name == "type" && problem.empty()) problem = std::format("the type {} has a field named type, the json's key of the marker's type", type.name);
    type.fields.push_back(field);
    at = end + 1;
  }
}

const Types& AllTypes() {
  static const Types parsed = [] {
    Types out;
    out.types.resize(kTypeCount);
    for (uint32_t number = 0; number < kTypeCount; ++number) {
      Type& type = out.types[number];
      type.name = kTypeNames[number];
      type.size = kMarkerSizes[number];
      std::vector<bool> covered(type.size, false);
      covered[0] = covered[1] = true;  // the type half word
      AddFields(kCommonFields, type, covered, out.problem);
      for (const TypeLayout& layout : kLayouts) {
        if (layout.type == number) {
          if (layout.name != type.name && out.problem.empty()) out.problem = std::format("the type {} is named {} in its layout", type.name, layout.name);
          AddFields(layout.fields, type, covered, out.problem);
        }
      }
    }
    return out;
  }();
  return parsed;
}

// ---------------------------------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------------------------------

using Json = nlohmann::ordered_json;

uint64_t LoadBigU64(const uint8_t* p) { return (uint64_t(LoadBigU32(p)) << 32) | LoadBigU32(p + 4); }
uint32_t LoadBigU16(const uint8_t* p) { return (uint32_t(p[0]) << 8) | p[1]; }

// An f32 as json: the shortest decimal that reads back to the same float, or a value that is not a finite number as
// the string of its bits.
Json FloatJson(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::strtod(std::string(text, end).c_str(), nullptr);
}

// One field of a marker as json; false with *why set when its bytes are not what its type holds.
bool FieldJson(const Field& field, const uint8_t* p, const AidNames& aids, Json& out, std::string* why) {
  switch (field.scalar) {
    case Scalar::kU8: out = p[0]; return true;
    case Scalar::kI8: out = int8_t(p[0]); return true;
    case Scalar::kU16: out = LoadBigU16(p); return true;
    case Scalar::kU32: out = LoadBigU32(p); return true;
    case Scalar::kI32: out = int32_t(LoadBigU32(p)); return true;
    case Scalar::kF32:
      if (field.count == 1) {
        out = FloatJson(LoadBigU32(p));
      } else {
        out = Json::array();
        for (uint32_t i = 0; i < field.count; ++i) out.push_back(FloatJson(LoadBigU32(p + 4 * i)));
      }
      return true;
    case Scalar::kAid: {
      const uint64_t aid = LoadBigU64(p);
      const auto found = aid != 0 ? aids.find(aid) : aids.end();
      out = aid == 0 ? std::string() : found != aids.end() ? found->second : AidText(aid);
      return true;
    }
    case Scalar::kChar: {
      const auto end = std::find(p, p + field.width, uint8_t(0));
      if (end == p + field.width || !std::all_of(end, p + field.width, [](uint8_t b) { return b == 0; }) || !std::all_of(p, end, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) {
        *why = std::format("{}: its bytes are not text ended in zeros", field.name);
        return false;
      }
      out = std::string(p, end);
      return true;
    }
  }
  return false;
}

// What a list's conversion found: its markers as json, how many there are of each type, or why it was refused.
struct List {
  Json markers = Json::array();
  std::map<std::string, uint32_t> counts;
  std::string problem;
};

List ConvertList(std::span<const uint8_t> data, const AidNames& aids) {
  const Types& types = AllTypes();
  List list;
  if (!types.problem.empty()) {
    list.problem = types.problem;
    return list;
  }
  for (size_t at = 0;;) {
    if (at + 2 > data.size()) {
      list.problem = std::format("the list has no type 0 marker (it ends at +0x{:X})", data.size());
      return list;
    }
    const uint32_t number = LoadBigU16(data.data() + at);
    if (number >= types.types.size()) {
      list.problem = std::format("the marker at +0x{:X} is of type {}, past the size table", at, number);
      return list;
    }
    const Type& type = types.types[number];
    if (at + type.size > data.size()) {
      list.problem = std::format("the {} marker at +0x{:X} runs past the asset's end", type.name, at);
      return list;
    }
    const uint8_t* bytes = data.data() + at;
    std::vector<bool> covered(type.size, false);
    covered[0] = covered[1] = true;
    Json object = {{"type", type.name}};
    for (const Field& field : type.fields) {
      std::string why;
      if (!FieldJson(field, bytes + field.offset, aids, object[std::string(field.name)], &why)) {
        list.problem = std::format("the {} marker at +0x{:X}: {}", type.name, at, why);
        return list;
      }
      std::fill(covered.begin() + field.offset, covered.begin() + field.offset + field.width, true);
    }
    for (uint32_t i = 0; i < type.size; ++i) {
      if (!covered[i] && bytes[i] != 0) {
        list.problem = std::format("the {} marker at +0x{:X} has a byte no field names that is not zero (+{})", type.name, at, i);
        return list;
      }
    }
    at += type.size;
    if (number == kEnd) {
      if (at != data.size()) list.problem = std::format("the list ends at +0x{:X}, before the asset's end (+0x{:X})", at, data.size());
      return list;
    }
    ++list.counts[std::string(type.name)];
    list.markers.push_back(std::move(object));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string MarkerFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({MarkerFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = MarkerFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("a markers caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  List list = ConvertList(data, work.aid_names);
  if (!list.problem.empty()) {
    file.problem = std::move(list.problem);
    files.push_back(std::move(file));
    return;
  }
  const size_t count = list.markers.size();
  Json json = {{"asset", work.owner.name}, {"aid", work.owner.aid}};
  json["markers"] = std::move(list.markers);
  const std::string text = json.dump(1) + "\n";
  file.bytes.assign(text.begin(), text.end());
  Json counts = Json::object();
  for (const auto& [name, n] : list.counts) counts[name] = n;
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"markers", count}, {"counts", std::move(counts)}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "markers"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("markers", 0))};
}

// The lists, their markers and how many of each type.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  uint64_t markers = 0, bytes = 0;
  for (const OutputRecord* record : outputs) {
    markers += record->facts.value("markers", 0);
    bytes += record->facts.value("size", 0);
    if (const auto found = record->facts.find("counts"); found != record->facts.end() && found->is_object()) {
      for (const auto& [name, count] : found->items()) counts[name] += count.get<uint64_t>();
    }
  }
  summary.lines.push_back(std::format("Markers: {} lists, {} markers of {} types, {} bytes", outputs.size(), markers, counts.size(), bytes));
  summary.notes_title = "marker types (markers)";
  for (const auto& [name, count] : counts) summary.notes.push_back(std::format("{}: {}", name, count));
}

}  // namespace

extern const Converter kMarkerConverter;
const Converter kMarkerConverter{
    .name = "marker",
    .option = "markers",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"marker.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
