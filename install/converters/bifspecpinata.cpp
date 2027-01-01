// The bifspecpinata converter (docs/native_install.md 10.4, Bifspecpinata): the 47 bif specs, aid_bifspecpinata_<name>,
// each to one json file, content/bifspecpinata/<name>.json. A bif spec is a plant's or tree's growth description: the
// branches, buds, flower heads, fruit points, vegetable boosts, vegetables and perch paths its parts are made from, the
// templates they take their fields from and the child sections that hang parts on a parent (game/bif/bif_types.h,
// dbBifSpecItem_s; the spec parser of game/bif/bif_spec.cpp hands each item to its handler).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of items, each the
// beta PDB's dbBifSpecItem_<item>_Structure_s for its itemEnum with the retail sizes below, ended by a Null item: the
// common part (itemEnum, sizeOf: the step to the next item, always the kind's size) and the item's members. Retail holds
// an asset as its 8 byte aid (on an 8 byte boundary) and a tag as its number where the beta held their names, dropped the
// beta's reverseCycleDurationScale (anim settings), the branch's and the vegetable boost's catalystMask, put the bud's
// growthStage before its catalystMask, added the branch's keepAnimOnClient and the two vegetable items (18 and 19,
// names proposed). An item that can have its own template holds it whole (ownTemplate, its common part the template's
// itemEnum and the item's own size), used when useOwnTemplate is set; it is written whether used or not, so nothing of
// the asset is left behind.
//
// The json keeps the items in order, one a line, the Null item last, each its itemEnum by name (without
// "dbBifSpecItem_") and its members by the PDB's names, a member of a nested structure as a nested object, an aid by its
// asset's name, a head's five anims by bifPartHeadAnim_e's names:
//
//   {"asset": "aid_bifspecpinata_pinata_biftree_fir", "aid": "...", "items": [
//    {"itemEnum": "HeaderSectionBegin"},
//    {"itemEnum": "BranchTemplate", "stuntingProbability": 0, "minStuntCycle": 1, "stuntingImmunityDepth": 1, "animSettings": {...}, ...},
//    {"itemEnum": "Branch", "anim": "aid_anim_...", ..., "useOwnTemplate": 0, "ownTemplate": {...}},
//    ...
//    {"itemEnum": "Null"}
//   ]}
//
// Refused: an itemEnum past the vegetable, a sizeOf not its kind's, an item past the asset's end, an own template whose
// common part is not its template kind and the item's size, a byte no member holds that is not zero, anything after the
// Null item.

#include <algorithm>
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
constexpr std::string_view kTypes[] = {"bifspecpinata"};
constexpr std::string_view kFolder = "bifspecpinata/";

constexpr uint32_t kCommonBytes = 8;  // itemEnum, sizeOf

// The members of each item's structure after its common part, at their retail offsets. A template's offsets are from
// its own start, so its table serves the template item and every item's ownTemplate.
constexpr Field kBranchTemplate[] = {
    {"stuntingProbability", Scalar::kF32, 8}, {"minStuntCycle", Scalar::kF32, 12}, {"stuntingImmunityDepth", Scalar::kI32, 16},
    {"animSettings.cycleDurationScale", Scalar::kF32, 20}, {"animSettings.cycleDurationVariation.x", Scalar::kF32, 24}, {"animSettings.cycleDurationVariation.y", Scalar::kF32, 28},
    {"animSettings.spurtCycleDurationScale", Scalar::kF32, 32}, {"animSettings.fruitBranchCycleDurationScale", Scalar::kF32, 36},
    {"waterDropFx.useBudLocators", Scalar::kI32, 40}, {"waterDropFx.emitterFxAid", Scalar::kAid, 48}, {"waterDropFx.emitterRateMin", Scalar::kF32, 56}, {"waterDropFx.emitterRateMax", Scalar::kF32, 60},
    {"extremityTickInterval", Scalar::kF32, 64}, {"startAnimsOnDemand", Scalar::kI32, 68},
};
constexpr Field kBranch[] = {
    {"anim", Scalar::kAid, 8}, {"animEvent", Scalar::kAid, 16}, {"preGrowthAnim", Scalar::kAid, 24}, {"extremityJoint", Scalar::kI16, 32},
    {"checkDiggableSurfaceHits", Scalar::kI32, 36}, {"requiresCatalyst", Scalar::kI32, 40}, {"growthStage", Scalar::kI32, 44}, {"value", Scalar::kI32, 48},
    {"vertexPathBifUID", Scalar::kI32, 52}, {"stopAnimAtEnd", Scalar::kI32, 56}, {"keepAnimOnClient", Scalar::kI32, 60}, {"useOwnTemplate", Scalar::kI32, 64},
};
constexpr Field kFruitPointTemplate[] = {
    {"typeDb", Scalar::kI32, 8}, {"immatureDuration", Scalar::kF32, 12}, {"immatureDurationVariation.x", Scalar::kF32, 16}, {"immatureDurationVariation.y", Scalar::kF32, 20},
    {"productionTimeEach", Scalar::kF32, 24}, {"pausedDuration", Scalar::kF32, 28}, {"pausedDurationVariation.x", Scalar::kF32, 32}, {"pausedDurationVariation.y", Scalar::kF32, 36},
};
constexpr Field kFruitPoint[] = {{"fruitLocator", Scalar::kU16, 8}, {"growthStage", Scalar::kI32, 12}, {"value", Scalar::kI32, 16}, {"useOwnTemplate", Scalar::kI32, 20}};
constexpr Field kHeadTemplate[] = {
    {"animSettings.cycleDurationScale", Scalar::kF32, 8}, {"animSettings.cycleDurationVariation.x", Scalar::kF32, 12}, {"animSettings.cycleDurationVariation.y", Scalar::kF32, 16},
    {"animSettings.spurtCycleDurationScale", Scalar::kF32, 20}, {"animSettings.fruitBranchCycleDurationScale", Scalar::kF32, 24},
    {"startAnimsOnDemand", Scalar::kI32, 28}, {"seedTypeDb", Scalar::kI32, 32}, {"flowerHeadTypeDb", Scalar::kI32, 36},
    {"headStats.budOpenDuration", Scalar::kF32, 40}, {"headStats.flowerOpenDelay", Scalar::kF32, 44}, {"headStats.flowerClosedDelay", Scalar::kF32, 48},
    {"headStats.stateTimerVariation", Scalar::kF32, 52}, {"headStats.flowerClosedPeriod.start", Scalar::kF32, 56}, {"headStats.flowerClosedPeriod.finish", Scalar::kF32, 60},
};
constexpr Field kHead[] = {
    {"attachedBranchAnimAid", Scalar::kAid, 8}, {"foodSourceJoint", Scalar::kI16, 16}, {"useLocator", Scalar::kI32, 20},
    {"foodSourceLocator", Scalar::kU16, 24}, {"positionalLocator", Scalar::kU16, 26}, {"dirLocator", Scalar::kU16, 28},
    {"headAnims.BudOpen.headAnimAid", Scalar::kAid, 32}, {"headAnims.BudOpen.headAnimEventAid", Scalar::kAid, 40},
    {"headAnims.FlowerOpen.headAnimAid", Scalar::kAid, 48}, {"headAnims.FlowerOpen.headAnimEventAid", Scalar::kAid, 56},
    {"headAnims.FlowerClose.headAnimAid", Scalar::kAid, 64}, {"headAnims.FlowerClose.headAnimEventAid", Scalar::kAid, 72},
    {"headAnims.FlowerClosed.headAnimAid", Scalar::kAid, 80}, {"headAnims.FlowerClosed.headAnimEventAid", Scalar::kAid, 88},
    {"headAnims.FlowerWilt.headAnimAid", Scalar::kAid, 96}, {"headAnims.FlowerWilt.headAnimEventAid", Scalar::kAid, 104},
    {"growthStage", Scalar::kI32, 112}, {"useOwnTemplate", Scalar::kI32, 116}, {"switchId", Scalar::kI32, 184},
};
constexpr Field kPerchPath[] = {{"pathID", Scalar::kI32, 8}, {"destBifID", Scalar::kI32, 12}};
constexpr Field kChildSectionBegin[] = {{"childStage", Scalar::kI32, 8}};
constexpr Field kVegBoostTemplate[] = {
    {"animSettings.cycleDurationScale", Scalar::kF32, 8}, {"animSettings.cycleDurationVariation.x", Scalar::kF32, 12}, {"animSettings.cycleDurationVariation.y", Scalar::kF32, 16},
    {"animSettings.spurtCycleDurationScale", Scalar::kF32, 20}, {"animSettings.fruitBranchCycleDurationScale", Scalar::kF32, 24}, {"startAnimsOnDemand", Scalar::kI32, 28},
};
constexpr Field kVegBoost[] = {{"boostAnimAid", Scalar::kAid, 8}, {"boostAnimEventAid", Scalar::kAid, 16}, {"matureAnimAid", Scalar::kAid, 24}, {"matureAnimEventAid", Scalar::kAid, 32}, {"useOwnTemplate", Scalar::kI32, 40}};
constexpr Field kBudTemplate[] = {{"avatarTagDb", Scalar::kI32, 8}, {"animCycleDurationScale", Scalar::kF32, 12}};
constexpr Field kBud[] = {{"locator", Scalar::kU16, 8}, {"requiresCatalyst", Scalar::kI32, 12}, {"growthStage", Scalar::kI32, 16}, {"catalystMask", Scalar::kU32, 20}, {"useOwnTemplate", Scalar::kI32, 24}};
constexpr Field kVegetableTemplate[] = {{"typeDb", Scalar::kI32, 8}};
constexpr Field kVegetable[] = {{"locatorFrom", Scalar::kU16, 8}, {"locatorTo", Scalar::kU16, 10}, {"switchId", Scalar::kI32, 12}, {"useOwnTemplate", Scalar::kI32, 16}};

constexpr std::span<const Field> kNoFields{};

// An item kind: its name, its retail size, its members, and for an item that can have its own template, the template's
// kind and where its ownTemplate starts.
struct ItemKind {
  std::string_view name;
  uint32_t size;
  std::span<const Field> fields;
  uint32_t ownTemplate = 0;  // the template's itemEnum, 0 for none
  uint32_t ownTemplateAt = 0;
};

// By itemEnum (dbBifSpecItem_e).
constexpr ItemKind kItemKinds[] = {
    {"Null", 8, kNoFields},
    {"ChildSectionBegin", 16, kChildSectionBegin},
    {"ChildSectionEnd", 8, kNoFields},
    {"BranchTemplate", 72, kBranchTemplate},
    {"Branch", 144, kBranch, 3, 72},
    {"FruitPointTemplate", 40, kFruitPointTemplate},
    {"FruitPoint", 64, kFruitPoint, 5, 24},
    {"Head", 192, kHead, 8, 120},
    {"HeadTemplate", 64, kHeadTemplate},
    {"PerchPath", 16, kPerchPath},
    {"HeaderSectionBegin", 8, kNoFields},
    {"HeaderSectionEnd", 8, kNoFields},
    {"MainSectionBegin", 8, kNoFields},
    {"MainSectionEnd", 8, kNoFields},
    {"VegBoostTemplate", 32, kVegBoostTemplate},
    {"VegBoost", 80, kVegBoost, 14, 44},
    {"BudTemplate", 16, kBudTemplate},
    {"Bud", 48, kBud, 16, 28},
    {"VegetableTemplate", 16, kVegetableTemplate},
    {"Vegetable", 32, kVegetable, 18, 20},
};
constexpr uint32_t kKindCount = sizeof(kItemKinds) / sizeof(kItemKinds[0]);

std::string SpecFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({SpecFile(owner), owner.name});
}

// An item's own template into its json, after checking its common part: the template's kind and the item's size.
bool WriteOwnTemplate(const ItemKind& kind, std::span<const uint8_t> record, const AidNames& aids, Json& out, std::string* why) {
  const ItemKind& form = kItemKinds[kind.ownTemplate];
  const std::span<const uint8_t> own = record.subspan(kind.ownTemplateAt, std::min(form.size, kind.size - kind.ownTemplateAt));
  const uint32_t itemEnum = LoadBigU32(own.data());
  const uint32_t sizeOf = LoadBigU32(own.data() + 4);
  if (itemEnum != kind.ownTemplate || sizeOf != kind.size) {
    *why = std::format("its ownTemplate starts {} {}, not {} {} (its template's kind and its own size)", itemEnum, sizeOf, kind.ownTemplate, kind.size);
    return false;
  }
  Json flat = Json::object();
  if (!fields::Write(form.fields, own, aids, flat, why) || !fields::RestZero(form.fields, own, kCommonBytes, why)) return false;
  out = fields::Nested(flat);
  return true;
}

// One item into its json: its kind by name, its members in order with its own template after useOwnTemplate.
bool WriteItem(const ItemKind& kind, std::span<const uint8_t> record, const AidNames& aids, Json& item, std::string* why) {
  Json flat = {{"itemEnum", kind.name}};
  std::vector<Field> covered(kind.fields.begin(), kind.fields.end());
  Json own;
  if (kind.ownTemplate != 0) {
    if (!WriteOwnTemplate(kind, record, aids, own, why)) return false;
    covered.push_back({"ownTemplate", Scalar::kText, kind.ownTemplateAt, std::min(kItemKinds[kind.ownTemplate].size, kind.size - kind.ownTemplateAt)});
  }
  for (const Field& field : kind.fields) {
    Json value;
    if (!fields::FieldJson(field, record, aids, value, why)) return false;
    flat[std::string(field.name)] = std::move(value);
    if (field.name == "useOwnTemplate") flat["ownTemplate"] = own;
  }
  if (!fields::RestZero(covered, record, kCommonBytes, why)) return false;
  item = fields::Nested(flat);
  return true;
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = SpecFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a bifspecpinata caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> items;
  std::map<std::string, uint32_t> counts;
  for (size_t at = 0;;) {
    if (data.size() - at < kCommonBytes) return fail(std::format("its items end at +0x{:X} without a Null item", at));
    const uint32_t itemEnum = LoadBigU32(data.data() + at);
    const uint32_t sizeOf = LoadBigU32(data.data() + at + 4);
    if (itemEnum >= kKindCount) return fail(std::format("its item at +0x{:X} has itemEnum {}, which no item kind has", at, itemEnum));
    const ItemKind& kind = kItemKinds[itemEnum];
    if (sizeOf != kind.size) return fail(std::format("its {} item at +0x{:X} has sizeOf {}, not its kind's {}", kind.name, at, sizeOf, kind.size));
    if (data.size() - at < kind.size) return fail(std::format("its {} item at +0x{:X} runs past the asset's end", kind.name, at));
    std::string why;
    Json item;
    if (!WriteItem(kind, data.subspan(at, kind.size), work.aid_names, item, &why)) return fail(std::format("its {} item at +0x{:X}: {}", kind.name, at, why));
    items.push_back(std::move(item));
    ++counts[std::string(kind.name)];
    at += kind.size;
    if (itemEnum == 0) {
      if (at != data.size()) return fail(std::format("{} bytes follow its Null item", data.size() - at));
      break;
    }
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"items", items}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"items", items.size()}, {"kinds", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "items"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("items", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  for (const OutputRecord* record : outputs) {
    if (!record->facts.contains("kinds")) continue;
    for (const auto& [name, count] : record->facts["kinds"].items()) counts[name] += count.get<uint64_t>();
  }
  std::string list;
  for (const auto& [name, count] : counts) list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  summary.lines.push_back(std::format("Bif specs: {} assets, items {}", outputs.size(), list));
}

}  // namespace

extern const Converter kBifSpecPinataConverter;
const Converter kBifSpecPinataConverter{
    .name = "bifspecpinata",
    .option = "bifspecpinata",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"bifspecpinata.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
