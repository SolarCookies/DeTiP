// The taggroup converter (docs/native_install.md 10.4): the 1,030 tag group assets, aid_taggroup_<name>, each to one
// json file, content/taggroup/<name>.json. A tag group is a list of tags the game asks whether a tag is in: an
// animal's food and home, what it reacts to, a garden feature's plants, a shop's stock, a bag's bait
// (game/support/support_pinata_taggroup_types.h; meReadAsset reads it into a group's sorted lists).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of items, each
// the beta PDB's supportPinataTagGroup_<type>_Structure_s for its common.typeId, the retail sizes of the item size
// table meReadAsset steps by (16 bytes but for the three below), ended by a TagNull item:
//
//   TagId (0), RuntimeEatTag (3), RuntimeTagEat (4),      typeId, tagDb (+4, the tag's number where the beta had its
//   RuntimeEatTagProduce (5), RuntimeUseHome (8)          256 byte name), mask (+8)
//   TagClass (10), RuntimeAllUsableClass (7)              typeId, classDb (+4, likewise a number), mask (+8)
//   TagIdRuntime (6), TagClassRuntime (11)                typeId, tag or tagClass (+4), mask (+8)
//   Asset (1), 24 bytes                                   typeId, taggroup (+8, the included group's 8 byte aid
//                                                         where the beta had its 128 byte name), mask (+16)
//   LinkIndex (9), 8 bytes                                typeId, index (+4)
//   TagNull (2), 8 bytes                                  typeId, and a word no reader reads
//
// The json keeps the items in order by the PDB's names, one a line, an included group by its asset's name, and the
// TagNull item's second word as "tagNullIndex" (a name proposed after the LinkIndex item of the same size: 1 in 987
// assets, 0 in 43):
//
//   {"asset": "aid_taggroup_pinata_basic_animal_ant", "aid": "...", "tagNullIndex": 1, "items": [
//    {"typeId": "TagId", "tagDb": 3, "mask": 0},
//    {"typeId": "TagId", "tagDb": 31, "mask": 0}
//   ]}
//
// Refused: a type past TagClassRuntime, an item past the asset's end, a byte no member holds that is not zero, an
// asset whose items do not end in a TagNull item at its last byte.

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
constexpr std::string_view kTypes[] = {"taggroup"};
constexpr std::string_view kFolder = "taggroup/";

// The members of each item layout, after its typeId (+0).
constexpr Field kTag[] = {{"tagDb", Scalar::kI32, 4}, {"mask", Scalar::kU32, 8}};
constexpr Field kClass[] = {{"classDb", Scalar::kI32, 4}, {"mask", Scalar::kU32, 8}};
constexpr Field kTagRuntime[] = {{"tag", Scalar::kI32, 4}, {"mask", Scalar::kU32, 8}};
constexpr Field kClassRuntime[] = {{"tagClass", Scalar::kI32, 4}, {"mask", Scalar::kU32, 8}};
constexpr Field kAsset[] = {{"taggroup", Scalar::kAid, 8}, {"mask", Scalar::kU32, 16}};
constexpr Field kLinkIndex[] = {{"index", Scalar::kU32, 4}};
constexpr Field kTagNull[] = {{"tagNullIndex", Scalar::kU32, 4}};

// Each typeId's name, its item's size (the console's item size table) and its members.
struct ItemType {
  std::string_view name;
  uint32_t size;
  std::span<const Field> fields;
};
constexpr ItemType kItemTypes[] = {
    {"TagId", 16, kTag},
    {"Asset", 24, kAsset},
    {"TagNull", 8, kTagNull},
    {"RuntimeEatTag", 16, kTag},
    {"RuntimeTagEat", 16, kTag},
    {"RuntimeEatTagProduce", 16, kTag},
    {"TagIdRuntime", 16, kTagRuntime},
    {"RuntimeAllUsableClass", 16, kClass},
    {"RuntimeUseHome", 16, kTag},
    {"LinkIndex", 8, kLinkIndex},
    {"TagClass", 16, kClass},
    {"TagClassRuntime", 16, kClassRuntime},
};
constexpr uint32_t kTypeCount = sizeof(kItemTypes) / sizeof(kItemTypes[0]);
constexpr uint32_t kTypeTagNull = 2;

std::string GroupFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({GroupFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = GroupFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a taggroup caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> items;
  std::map<std::string, uint32_t> counts;
  Json head = Json::object();
  for (size_t at = 0;;) {
    if (data.size() - at < 8) return fail(std::format("its items end at +0x{:X} without a TagNull item", at));
    const uint32_t type = LoadBigU32(data.data() + at);
    if (type >= kTypeCount) return fail(std::format("its item at +0x{:X} has typeId {}, which no item type has", at, type));
    const ItemType& kind = kItemTypes[type];
    if (data.size() - at < kind.size) return fail(std::format("its {} item at +0x{:X} runs past the asset's end", kind.name, at));
    const std::span<const uint8_t> record = data.subspan(at, kind.size);
    std::string why;
    Json item = {{"typeId", kind.name}};
    if (!fields::Write(kind.fields, record, work.aid_names, type == kTypeTagNull ? head : item, &why) || !fields::RestZero(kind.fields, record, 4, &why)) return fail(std::format("its {} item at +0x{:X}: {}", kind.name, at, why));
    if (type == kTypeTagNull) {
      if (at + kind.size != data.size()) return fail(std::format("{} bytes follow its TagNull item", data.size() - at - kind.size));
      break;
    }
    items.push_back(std::move(item));
    ++counts[std::string(kind.name)];
    at += kind.size;
  }

  file.bytes = fields::Document(work.owner, head, {{"items", items}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"items", items.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "items"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("items", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  for (const OutputRecord* record : outputs) {
    if (!record->facts.contains("types")) continue;
    for (const auto& [name, count] : record->facts["types"].items()) counts[name] += count.get<uint64_t>();
  }
  std::string list;
  for (const auto& [name, count] : counts) list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  summary.lines.push_back(std::format("Tag groups: {} assets, items {}", outputs.size(), list));
}

}  // namespace

extern const Converter kTagGroupConverter;
const Converter kTagGroupConverter{
    .name = "taggroup",
    .option = "taggroups",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"taggroup.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
