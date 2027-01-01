// The reqspinata converter (docs/native_install.md 2.4 and 10.4): every requirement asset (type reqspinata, 2,771 in the
// retail build: each species' and helper's requirements to visit, stay, mate and the rest, the awards', the shops'
// and the challenges' requirements) to one json file, content/reqspinata/<name>.json. Each is the only asset of a plain
// caff, one .data section with no relocations: a program of entries, big endian, each a test word and that test's
// operands, its size fixed by the test (reqsizeArray, 0x82BF7E00), up to the End entry (test 0) that ends it.
//
// The game reads each asset as its native record (game/requirements/requirements_types.h: an array of
// reqAnimal_Structure_s, one an entry, the End entry last), which the reqspinata loader
// (assets/loaders/reqspinata.cpp) fills by name. So the json gives the entries in order, each its test by name
// (RequirementsIdStrings) and its operands by the beta PDB's member names (reqAnimal_<Test>_Structure_s), each at its
// own width and kind; the End entry is not written, the program ends after the last entry:
//
//   {"asset": "aid_reqspinata_pinata_awards_shop_unlock_postoffice", "aid": "...",
//    "entries": [
//     {"test": "BeginSection"},
//     {"test": "PlayerHasAttainedLevel", "level": 3},
//     {"test": "GardenContainsTagGroup", "inForest": 0, ..., "taggroup": "aid_taggroup_pinata_...", ...},
//     {"test": "EndSection", "weightLimit": 0}]}
//
// Words are numbers (signed or not as the member is), floats the shortest decimal that reads back to the same float,
// asset ids the asset's name (16 hex digits for an aid no asset of the index has, empty for none), the award filter's
// pattern text. What an entry's layout names nothing for (the padding before an 8 byte aligned aid, the retail build's
// dropped words) must be zero, and the converter refuses an asset where it is not, so the json holds the whole asset.

#include <algorithm>
#include <array>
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
constexpr std::string_view kTypes[] = {"reqspinata"};
constexpr std::string_view kFolder = "reqspinata/";

// ---------------------------------------------------------------------------------------------------------------------
// The tests (requirementsAnimal_e; 40 to 43 are retail only)
// ---------------------------------------------------------------------------------------------------------------------

// A test's entry: its name, its size in the asset, and its operands as "<type> <name>@<offset>;" with the types i32 u32
// f32 u8 aid char[N]. The members are the native record's (game/requirements/requirements_types.h), by the same names.
struct TestLayout {
  std::string_view name;
  uint32_t size;
  std::string_view fields;
};

constexpr uint32_t kEnd = 0;

// clang-format off
constexpr TestLayout kTests[] = {
    {"Null", 8, ""},
    {"TimeIsBetween", 16, "f32 after@4;f32 before@8;i32 weight@12"},
    {"DoesNotJustComeIn", 8, ""},
    {"BeginSection", 8, ""},
    {"EndSection", 8, "i32 weightLimit@4"},
    {"And", 8, ""},
    {"Or", 8, ""},
    {"Not", 8, ""},
    {"GardenSurfaceCoverMultipleTagGroup", 32, "u32 area@4;u32 numberPatchesReq@8;u32 minimumPatchSize@12;i32 unoccupied@16;aid surfaceTagGroup@24"},
    {"PlayerHasAttainedLevel", 8, "i32 level@4"},
    {"TargetIsOfType", 40, "i32 residency@4;i32 myResidency@8;i32 state@12;u32 maturityMask@16;i32 when@20;i32 tag@24;i32 unknown28@28;i32 maxEatenToday@32;i32 variant@36"},
    {"TargetIsLogicallySmaller", 24, "i32 residency@4;i32 state@8;u32 maturityMask@12;u8 smallerThan@16;i32 weight@20"},
    {"TargetIsLogicallyLarger", 24, "i32 residency@4;i32 state@8;u32 maturityMask@12;u8 largerThan@16;i32 weight@20"},
    {"TargetIsOfClass", 40, "i32 residency@4;i32 myResidency@8;i32 state@12;u32 maturityMask@16;i32 when@20;i32 tagClass@24;i32 unknown28@28;i32 maxEatenToday@32;i32 variant@36"},
    {"GardenContainsTagGroup", 80, "i32 inForest@4;i32 inPerimeter@8;i32 inGarden@12;i32 number@16;i32 residency@20;i32 state@24;u32 maturity@28;i32 value@32;i32 level@36;i32 size@40;aid taggroup@48;aid altTaggroup@56;i32 owner@64;i32 countType@68;i32 accessoryTag@72;i32 weight@76"},
    {"PlayerPoints", 16, "i32 operatorOption@4;u32 points@8;i32 weight@12"},
    {"PlayerHasAward", 16, "aid aidRequirements@8"},
    {"PlayerHasCredits", 16, "i32 operatorOption@4;u32 credits@8;i32 weight@12"},
    {"ActorHasEatenRequiredAmountOfAvatars", 16, "i32 number@4;i32 tag@8;i32 weight@12"},
    {"GardenHasEnoughSpace", 8, "u32 number@4"},
    {"InsertRequirementAsset", 16, "aid reqAid@8"},
    {"AnimalHasAccessory", 8, "i32 tag@4"},
    {"AnimalCheckEvents", 56, "u32 maturity@4;i32 state@8;i32 eventId@12;i32 number@16;aid taggroup@24;i32 thisVisit@32;i32 value@36;i32 level@40;i32 size@44;i32 variant@48;i32 weight@52"},
    {"GameTimeReached", 24, "u32 days@4;u32 weeks@8;u32 years@12;i32 onlyAtNight@16;i32 weight@20"},
    {"GamePlayTimeReached", 16, "u32 minutes@4;u32 hours@8;i32 weight@12"},
    {"GardenSurfaceCoverSingle", 16, "u32 area@4;i32 unoccupied@8;i32 tag@12"},
    {"GardenValue", 8, "u32 value@4"},
    {"GardenSurfaceCoverMultiple", 24, "u32 area@4;u32 numberPatchesReq@8;u32 minimumPatchSize@12;i32 unoccupied@16;i32 tag@20"},
    {"PlayerHasEvent", 16, "i32 eventId@4;u32 count@8;i32 tag@12"},
    {"TargetIsOfTagGroup", 56, "i32 residency@4;i32 myResidency@8;i32 state@12;u32 maturityMask@16;i32 when@20;aid taggroup@24;i32 variant@32;aid altTaggroup@40;i32 unknown48@48;i32 maxEatenToday@52"},
    {"PlayerHasAwardFilter", 136, "i32 count@4;char[128] aidRequirements@8"},
    {"PlayerHasStat", 16, "i32 stat@4;u32 count@8;i32 weight@12"},
    {"AnimalGeneratorFlagSet", 16, "i32 tag@4;i32 resident@8;i32 weight@12"},
    {"LocalPlayerPoints", 16, "i32 operatorOption@4;u32 points@8;i32 weight@12"},
    {"LocalPlayerHasAttainedLevel", 8, "i32 level@4"},
    {"PlayerIsClient", 8, "i32 weight@4"},
    {"LocalPlayerHasCredits", 16, "i32 operatorOption@4;u32 credits@8;i32 weight@12"},
    {"LocalGamePlayTimeReached", 16, "u32 minutes@4;u32 hours@8;i32 weight@12"},
    {"CurrentGardenIsOfType", 8, "i32 id@4"},
    {"Dummy", 8, "i32 tag@4"},
    {"OnlineGamePlayTimeReached", 16, "u32 minutes@4;u32 hours@8;i32 weight@12"},
    {"CouchSocialGamePlayTimeReached", 16, "u32 seconds@4;u32 minutes@8;i32 weight@12"},
    {"SelfIsOfTag", 8, "i32 tag@4"},
    {"LearntTrick", 8, "i32 tricks@4"},
};
// clang-format on

enum class Scalar { kU8, kU32, kI32, kF32, kAid, kChar };

struct Field {
  std::string_view name;
  Scalar scalar = Scalar::kU32;
  uint32_t width = 4;  // bytes
  uint32_t offset = 0;
};

struct Test {
  std::string_view name;
  uint32_t size = 0;
  std::vector<Field> fields;
};

struct Tests {
  std::vector<Test> tests;
  std::string problem;  // a layout that does not parse or overlaps: a bug of this file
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
  if (type == "u8") {
    field.scalar = Scalar::kU8;
    field.width = 1;
  } else if (type == "u32") {
    field.scalar = Scalar::kU32;
  } else if (type == "i32") {
    field.scalar = Scalar::kI32;
  } else if (type == "f32") {
    field.scalar = Scalar::kF32;
  } else if (type == "aid") {
    field.scalar = Scalar::kAid;
    field.width = 8;
  } else if (type.starts_with("char[") && type.ends_with("]")) {
    field.scalar = Scalar::kChar;
    std::from_chars(type.data() + 5, type.data() + type.size() - 1, field.width);
  } else {
    return false;
  }
  return field.width != 0;
}

const Tests& AllTests() {
  static const Tests parsed = [] {
    Tests out;
    for (const TestLayout& layout : kTests) {
      Test test{layout.name, layout.size, {}};
      std::vector<bool> covered(layout.size, false);
      covered[0] = covered[1] = covered[2] = covered[3] = true;  // the test word
      for (size_t at = 0; at < layout.fields.size();) {
        const size_t end = std::min(layout.fields.find(';', at), layout.fields.size());
        const std::string_view item = layout.fields.substr(at, end - at);
        Field field;
        const bool parsed = ParseField(item, field) && field.offset + field.width <= layout.size;
        for (uint32_t i = 0; parsed && i < field.width; ++i) {
          if (covered[field.offset + i] && out.problem.empty()) out.problem = std::format("the test {}'s field {} overlaps another", layout.name, field.name);
          covered[field.offset + i] = true;
        }
        if (!parsed && out.problem.empty()) out.problem = std::format("the test {} does not parse at \"{}\"", layout.name, item);
        test.fields.push_back(field);
        at = end + 1;
      }
      out.tests.push_back(std::move(test));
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

// An f32 as json: the shortest decimal that reads back to the same float, or a value that is not a finite number as
// the string of its bits.
Json FloatJson(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::strtod(std::string(text, end).c_str(), nullptr);
}

// One field of an entry as json; false with *why set when its bytes are not what its type holds.
bool FieldJson(const Field& field, const uint8_t* p, const AidNames& aids, Json& out, std::string* why) {
  switch (field.scalar) {
    case Scalar::kU8: out = p[0]; return true;
    case Scalar::kU32: out = LoadBigU32(p); return true;
    case Scalar::kI32: out = int32_t(LoadBigU32(p)); return true;
    case Scalar::kF32: out = FloatJson(LoadBigU32(p)); return true;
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

// What a program's conversion found: its entries as json, how many there are of each test, or why it was refused.
struct Program {
  Json entries = Json::array();
  std::map<std::string_view, uint32_t> tests;
  std::string problem;
};

Program ConvertProgram(std::span<const uint8_t> data, const AidNames& aids) {
  const Tests& tests = AllTests();
  Program program;
  if (!tests.problem.empty()) {
    program.problem = tests.problem;
    return program;
  }
  for (size_t at = 0;;) {
    if (at + 4 > data.size()) {
      program.problem = std::format("the program has no End entry (it ends at +0x{:X})", data.size());
      return program;
    }
    const uint32_t type = LoadBigU32(data.data() + at);
    if (type >= tests.tests.size()) {
      program.problem = std::format("the entry at +0x{:X} is of test {}, which no test is", at, type);
      return program;
    }
    const Test& test = tests.tests[type];
    if (at + test.size > data.size()) {
      program.problem = std::format("the {} entry at +0x{:X} runs past the asset's end", test.name, at);
      return program;
    }
    const uint8_t* entry = data.data() + at;
    std::vector<bool> covered(test.size, false);
    covered[0] = covered[1] = covered[2] = covered[3] = true;
    Json object = {{"test", test.name}};
    for (const Field& field : test.fields) {
      std::string why;
      if (!FieldJson(field, entry + field.offset, aids, object[std::string(field.name)], &why)) {
        program.problem = std::format("the {} entry at +0x{:X}: {}", test.name, at, why);
        return program;
      }
      std::fill(covered.begin() + field.offset, covered.begin() + field.offset + field.width, true);
    }
    for (uint32_t i = 0; i < test.size; ++i) {
      if (!covered[i] && entry[i] != 0) {
        program.problem = std::format("the {} entry at +0x{:X} has a byte no field names that is not zero (+{})", test.name, at, i);
        return program;
      }
    }
    at += test.size;
    if (type == kEnd) {
      if (at != data.size()) program.problem = std::format("the program ends at +0x{:X}, before the asset's end (+0x{:X})", at, data.size());
      return program;
    }
    ++program.tests[test.name];
    program.entries.push_back(std::move(object));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string RequirementFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({RequirementFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = RequirementFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("a requirement caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  Program program = ConvertProgram(data, work.aid_names);
  if (!program.problem.empty()) {
    file.problem = std::move(program.problem);
    files.push_back(std::move(file));
    return;
  }
  const size_t entries = program.entries.size();
  Json json = {{"asset", work.owner.name}, {"aid", work.owner.aid}};
  json["entries"] = std::move(program.entries);
  const std::string text = json.dump(1) + "\n";
  file.bytes.assign(text.begin(), text.end());
  Json tests = Json::object();
  for (const auto& [name, count] : program.tests) tests[std::string(name)] = count;
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"entries", entries}, {"tests", std::move(tests)}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "entries"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("entries", 0))};
}

// The programs, their entries and how many of each test.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> tests;
  uint64_t entries = 0, bytes = 0;
  for (const OutputRecord* record : outputs) {
    entries += record->facts.value("entries", 0);
    bytes += record->facts.value("size", 0);
    if (const auto found = record->facts.find("tests"); found != record->facts.end() && found->is_object()) {
      for (const auto& [name, count] : found->items()) tests[name] += count.get<uint64_t>();
    }
  }
  summary.lines.push_back(std::format("Requirements: {} programs, {} entries of {} tests, {} bytes", outputs.size(), entries, tests.size(), bytes));
  summary.notes_title = "requirement tests (entries)";
  for (const auto& [name, count] : tests) summary.notes.push_back(std::format("{}: {}", name, count));
}

}  // namespace

extern const Converter kReqsPinataConverter;
const Converter kReqsPinataConverter{
    .name = "reqspinata",
    .option = "reqspinata",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"reqspinata.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
