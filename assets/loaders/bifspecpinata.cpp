// The bifspecpinata loader: a bif spec (aid_bifspecpinata_<name>), a plant's or tree's growth description, installed as
// content/bifspecpinata/<name>.json by the installer's bifspecpinata converter (install/converters/
// bifspecpinata.cpp, docs/native_install.md 10.4), given to the game as the native record of game/bif/bif_types.h: its
// items in one block of bif::dbBifSpecItem_s, the Null item last, each its itemEnum and its kind's structure filled by
// the beta PDB's member names. The data assetManOpen gives is the first item; the spec parser (game/bif/bif_spec.cpp),
// the bif journal and the produce collection step to the next record.
//
// The json's "items": each {"itemEnum": <a dbBifSpecItem_e name without "dbBifSpecItem_">, <its members>}, a nested
// structure (animSettings, waterDropFx, headStats, headAnims, ownTemplate) a nested object, an aid an asset's name. An
// item of another kind, one lacking a member its kind has, or a Null item that is not the last is refused, naming it.

#include <cstring>
#include <format>
#include <string>
#include <string_view>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"
#include "game/bif/bif_types.h"

namespace detip::native::assets {

namespace {

using nlohmann::json;
namespace bif = detip::native::bif;

// The reads of one item, by the json object each member is in.
struct ItemReader {
  records::Json& fields;
  const Index& index;
  std::string where;  // "item 3"

  // A nested object of `parent`, the reads after it made from it; an empty object (every read of it then noted as
  // missing) when the parent lacks it.
  const json& Object(const json& parent, std::string_view name, const std::string& path) {
    static const json kEmpty = json::object();
    fields.Begin(parent, where);
    const json* found = fields.Find(name);
    if (found == nullptr || !found->is_object()) {
      fields.Refuse(std::format("{}: \"{}\" is missing or not an object", path, name));
      found = &kEmpty;
    }
    fields.Begin(*found, std::format("{} {}", where, path.empty() ? std::string(name) : std::format("{}.{}", path, name)));
    return *found;
  }

  void AnimSettings(const json& parent, const std::string& path, bif::dbBifSpec_AnimSettings_s& settings) {
    const std::string at = path.empty() ? "animSettings" : path + ".animSettings";
    const json& object = Object(parent, "animSettings", path);
    fields.Read("cycleDurationScale", settings.cycleDurationScale);
    fields.Read("spurtCycleDurationScale", settings.spurtCycleDurationScale);
    fields.Read("fruitBranchCycleDurationScale", settings.fruitBranchCycleDurationScale);
    Object(object, "cycleDurationVariation", at);
    fields.Read("x", settings.cycleDurationVariation.x);
    fields.Read("y", settings.cycleDurationVariation.y);
  }

  // ---- The templates, from the object that holds their members (a template item, or an item's ownTemplate) ----

  void BranchTemplate(const json& object, const std::string& path, bif::dbBifSpecItem_BranchTemplate_Structure_s& out) {
    out.common.itemEnum = bif::dbBifSpecItem_BranchTemplate;
    fields.Begin(object, where);
    fields.Read("stuntingProbability", out.stuntingProbability);
    fields.Read("minStuntCycle", out.minStuntCycle);
    fields.Read("stuntingImmunityDepth", out.stuntingImmunityDepth);
    fields.Read("extremityTickInterval", out.extremityTickInterval);
    fields.Read("startAnimsOnDemand", out.startAnimsOnDemand);
    AnimSettings(object, path, out.animSettings);
    Object(object, "waterDropFx", path);
    fields.Read("useBudLocators", out.waterDropFx.useBudLocators);
    fields.Aid("emitterFxAid", index, out.waterDropFx.emitterFxAid);
    fields.Read("emitterRateMin", out.waterDropFx.emitterRateMin);
    fields.Read("emitterRateMax", out.waterDropFx.emitterRateMax);
  }

  void FruitPointTemplate(const json& object, const std::string& path, bif::dbBifSpecItem_FruitPointTemplate_Structure_s& out) {
    out.common.itemEnum = bif::dbBifSpecItem_FruitPointTemplate;
    fields.Begin(object, where);
    fields.Read("typeDb", out.typeDb);
    fields.Read("immatureDuration", out.immatureDuration);
    fields.Read("productionTimeEach", out.productionTimeEach);
    fields.Read("pausedDuration", out.pausedDuration);
    Object(object, "immatureDurationVariation", path);
    fields.Read("x", out.immatureDurationVariation.x);
    fields.Read("y", out.immatureDurationVariation.y);
    Object(object, "pausedDurationVariation", path);
    fields.Read("x", out.pausedDurationVariation.x);
    fields.Read("y", out.pausedDurationVariation.y);
  }

  void HeadTemplate(const json& object, const std::string& path, bif::dbBifSpecItem_HeadTemplate_Structure_s& out) {
    out.common.itemEnum = bif::dbBifSpecItem_HeadTemplate;
    fields.Begin(object, where);
    fields.Read("startAnimsOnDemand", out.startAnimsOnDemand);
    fields.Read("seedTypeDb", out.seedTypeDb);
    fields.Read("flowerHeadTypeDb", out.flowerHeadTypeDb);
    AnimSettings(object, path, out.animSettings);
    const json& stats = Object(object, "headStats", path);
    fields.Read("budOpenDuration", out.headStats.budOpenDuration);
    fields.Read("flowerOpenDelay", out.headStats.flowerOpenDelay);
    fields.Read("flowerClosedDelay", out.headStats.flowerClosedDelay);
    fields.Read("stateTimerVariation", out.headStats.stateTimerVariation);
    Object(stats, "flowerClosedPeriod", path.empty() ? "headStats" : path + ".headStats");
    fields.Read("start", out.headStats.flowerClosedPeriod.start);
    fields.Read("finish", out.headStats.flowerClosedPeriod.finish);
  }

  void VegBoostTemplate(const json& object, const std::string& path, bif::dbBifSpecItem_VegBoostTemplate_Structure_s& out) {
    out.common.itemEnum = bif::dbBifSpecItem_VegBoostTemplate;
    fields.Begin(object, where);
    fields.Read("startAnimsOnDemand", out.startAnimsOnDemand);
    AnimSettings(object, path, out.animSettings);
  }

  void BudTemplate(const json& object, bif::dbBifSpecItem_BudTemplate_Structure_s& out) {
    out.common.itemEnum = bif::dbBifSpecItem_BudTemplate;
    fields.Begin(object, where);
    fields.Read("avatarTagDb", out.avatarTagDb);
    fields.Read("animCycleDurationScale", out.animCycleDurationScale);
  }

  void VegetableTemplate(const json& object, bif::dbBifSpecItem_VegetableTemplate_Structure_s& out) {
    out.common.itemEnum = bif::dbBifSpecItem_VegetableTemplate;
    fields.Begin(object, where);
    fields.Read("typeDb", out.typeDb);
  }

  // An item's ownTemplate object, its reads made from it.
  const json& OwnTemplate(const json& item) { return Object(item, "ownTemplate", ""); }

  // ---- One item by its kind; false for a kind this loader does not know ----

  bool Item(const json& item, bif::dbBifSpecItem_e kind, bif::dbBifSpecItem_s& out) {
    fields.Begin(item, where);
    switch (kind) {
      case bif::dbBifSpecItem_Null:
      case bif::dbBifSpecItem_ChildSectionEnd:
      case bif::dbBifSpecItem_HeaderSectionBegin:
      case bif::dbBifSpecItem_HeaderSectionEnd:
      case bif::dbBifSpecItem_MainSectionBegin:
      case bif::dbBifSpecItem_MainSectionEnd:
        return true;
      case bif::dbBifSpecItem_ChildSectionBegin:
        fields.Read("childStage", out.childSectionBegin.childStage);
        return true;
      case bif::dbBifSpecItem_BranchTemplate:
        BranchTemplate(item, "", out.branchTemplate);
        return true;
      case bif::dbBifSpecItem_Branch: {
        bif::dbBifSpecItem_Branch_Structure_s& branch = out.branch;
        fields.Aid("anim", index, branch.anim);
        fields.Aid("animEvent", index, branch.animEvent);
        fields.Aid("preGrowthAnim", index, branch.preGrowthAnim);
        fields.Read("extremityJoint", branch.extremityJoint);
        fields.Read("checkDiggableSurfaceHits", branch.checkDiggableSurfaceHits);
        fields.Read("requiresCatalyst", branch.requiresCatalyst);
        fields.Read("growthStage", branch.growthStage);
        fields.Read("value", branch.value);
        fields.Read("vertexPathBifUID", branch.vertexPathBifUID);
        fields.Read("stopAnimAtEnd", branch.stopAnimAtEnd);
        fields.Read("keepAnimOnClient", branch.keepAnimOnClient);
        fields.Read("useOwnTemplate", branch.useOwnTemplate);
        BranchTemplate(OwnTemplate(item), "ownTemplate", branch.ownTemplate);
        return true;
      }
      case bif::dbBifSpecItem_FruitPointTemplate:
        FruitPointTemplate(item, "", out.fruitPointTemplate);
        return true;
      case bif::dbBifSpecItem_FruitPoint: {
        bif::dbBifSpecItem_FruitPoint_Structure_s& point = out.fruitPoint;
        fields.Read("fruitLocator", point.fruitLocator);
        fields.Read("growthStage", point.growthStage);
        fields.Read("value", point.value);
        fields.Read("useOwnTemplate", point.useOwnTemplate);
        FruitPointTemplate(OwnTemplate(item), "ownTemplate", point.ownTemplate);
        return true;
      }
      case bif::dbBifSpecItem_Head: {
        bif::dbBifSpecItem_Head_Structure_s& head = out.head;
        fields.Aid("attachedBranchAnimAid", index, head.attachedBranchAnimAid);
        fields.Read("foodSourceJoint", head.foodSourceJoint);
        fields.Read("useLocator", head.useLocator);
        fields.Read("foodSourceLocator", head.foodSourceLocator);
        fields.Read("positionalLocator", head.positionalLocator);
        fields.Read("dirLocator", head.dirLocator);
        fields.Read("growthStage", head.growthStage);
        fields.Read("useOwnTemplate", head.useOwnTemplate);
        fields.Read("switchId", head.switchId);
        const json& anims = Object(item, "headAnims", "");
        for (uint32_t which = 0; which < bif::bifPartHeadAnim_MAX; ++which) {
          Object(anims, bif::kBifPartHeadAnimNames[which], "headAnims");
          fields.Aid("headAnimAid", index, head.headAnims.names[which].headAnimAid);
          fields.Aid("headAnimEventAid", index, head.headAnims.names[which].headAnimEventAid);
        }
        HeadTemplate(OwnTemplate(item), "ownTemplate", head.ownTemplate);
        return true;
      }
      case bif::dbBifSpecItem_HeadTemplate:
        HeadTemplate(item, "", out.headTemplate);
        return true;
      case bif::dbBifSpecItem_PerchPath:
        fields.Read("pathID", out.perchPath.pathID);
        fields.Read("destBifID", out.perchPath.destBifID);
        return true;
      case bif::dbBifSpecItem_VegBoostTemplate:
        VegBoostTemplate(item, "", out.vegBoostTemplate);
        return true;
      case bif::dbBifSpecItem_VegBoost: {
        bif::dbBifSpecItem_VegBoost_Structure_s& boost = out.vegBoost;
        fields.Aid("boostAnimAid", index, boost.boostAnimAid);
        fields.Aid("boostAnimEventAid", index, boost.boostAnimEventAid);
        fields.Aid("matureAnimAid", index, boost.matureAnimAid);
        fields.Aid("matureAnimEventAid", index, boost.matureAnimEventAid);
        fields.Read("useOwnTemplate", boost.useOwnTemplate);
        VegBoostTemplate(OwnTemplate(item), "ownTemplate", boost.ownTemplate);
        return true;
      }
      case bif::dbBifSpecItem_BudTemplate:
        BudTemplate(item, out.budTemplate);
        return true;
      case bif::dbBifSpecItem_Bud: {
        bif::dbBifSpecItem_Bud_Structure_s& bud = out.bud;
        fields.Read("locator", bud.locator);
        fields.Read("requiresCatalyst", bud.requiresCatalyst);
        fields.Read("growthStage", bud.growthStage);
        fields.Read("catalystMask", bud.catalystMask);
        fields.Read("useOwnTemplate", bud.useOwnTemplate);
        BudTemplate(OwnTemplate(item), bud.ownTemplate);
        return true;
      }
      case bif::dbBifSpecItem_VegetableTemplate:
        VegetableTemplate(item, out.vegetableTemplate);
        return true;
      case bif::dbBifSpecItem_Vegetable: {
        bif::dbBifSpecItem_Vegetable_Structure_s& vegetable = out.vegetable;
        fields.Read("locatorFrom", vegetable.locatorFrom);
        fields.Read("locatorTo", vegetable.locatorTo);
        fields.Read("switchId", vegetable.switchId);
        fields.Read("useOwnTemplate", vegetable.useOwnTemplate);
        VegetableTemplate(OwnTemplate(item), vegetable.ownTemplate);
        return true;
      }
      case bif::dbBifSpecItem_MAX:
        break;
    }
    return false;
  }
};

// The item kind of a name, dbBifSpecItem_MAX for none.
bif::dbBifSpecItem_e KindOf(std::string_view name) {
  for (uint32_t kind = 0; kind < bif::dbBifSpecItem_MAX; ++kind) {
    if (name == bif::kBifSpecItemNames[kind]) {
      return static_cast<bif::dbBifSpecItem_e>(kind);
    }
  }
  return bif::dbBifSpecItem_MAX;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const json* list = fields.List(document, "items");
  if (list == nullptr || list->empty()) {
    *problem = request.file.string() + " lacks the list \"items\" (with its Null item) a bif spec needs";
    return false;
  }
  const size_t count = list->size();
  bif::dbBifSpecItem_s* items = NewArray<bif::dbBifSpecItem_s>(count);
  if (items == nullptr) {
    *problem = "out of memory";
    return false;
  }
  for (size_t i = 0; i < count; ++i) {
    std::memset(&items[i], 0, sizeof(items[i]));
    ItemReader reader{fields, request.index, std::format("item {}", i)};
    fields.Begin((*list)[i], reader.where);
    const std::string name = fields.Text("itemEnum");
    const bif::dbBifSpecItem_e kind = KindOf(name);
    if (kind == bif::dbBifSpecItem_MAX) {
      fields.Refuse(std::format("item {}: \"{}\" is not a kind of dbBifSpecItem_e", i, name));
      continue;
    }
    if ((kind == bif::dbBifSpecItem_Null) != (i + 1 == count)) {
      fields.Refuse(std::format("item {}: the Null item must be the last item, and only it", i));
    }
    items[i].common.itemEnum = kind;
    reader.Item((*list)[i], kind, items[i]);
  }
  if (!fields.Clean(problem)) {
    DeleteArray(items);
    return false;
  }
  out.kind = kKindRecords;
  out.data = items;
  out.dataSize = static_cast<uint32_t>(count * sizeof(bif::dbBifSpecItem_s));
  out.release = [](void* data) { DeleteArray(static_cast<bif::dbBifSpecItem_s*>(data)); };
  out.blocks = OneBlock;  // one block from NewArray
  return true;
}

}  // namespace

extern const Loader kLoaderBifspecpinata;
const Loader kLoaderBifspecpinata{
    .type = "bifspecpinata",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
