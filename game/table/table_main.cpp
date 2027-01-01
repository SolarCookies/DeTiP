// table_main, native: the workspace that holds every data table a scene uses, built and released together.

#include "game/table/table.h"

#include <cstring>

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kLogicalBreakName = "tablelogicalbreak";
constexpr const char* kAngerWeightsName = "stingAngerTable";
constexpr const char* kTauntName = "tauntbasedonaggression";
constexpr const char* kFightWateredName = "fightwatered";
constexpr const char* kInteractAnimalActionName = "tableinteractanimalaction";
constexpr const char* kInteractAnimalResponseName = "tableinteractanimalresponse";
constexpr const char* kInteractHelperResponseName = "tableinteracthelperresponse";

constexpr int kStrategyWeightTables = 6;

// The asset of name opened: gameAssetRefGetAid inlined (a name without an aid string gets the null aid), then
// assetManOpen. tag is the aid text buffer the original shares between the calls.
void* OpenAsset(const char* name, char* tag) {
  uint8_t aid[kAidSize];
  if (game::gameAssetRefGetAidString(name, tag) != 0) {
    asset::statsCommonGetStatsAidFromTag(tag, aid);
  } else {
    std::memset(aid, 0, sizeof(aid));
  }
  return asset::assetManOpen_821D1CD0(aid);
}

// An asset a table keeps open, closed and forgotten.
template <typename T>
void CloseTableAsset(Ptr<T>& asset) {
  assetManCloseData(asset.get());
  asset = nullptr;
}

}  // namespace

// tableMainInit(workspace): every table built and every table asset opened.
void tableMainInit(tableMainWorkspace_s* workspace) {
  char tag[kAidTextSize];
  uint8_t logicalBreakAid[kAidSize];
  game::gameAssetRefGetAid(kLogicalBreakName, logicalBreakAid);
  workspace->logicalBreak = asset::assetManOpen_821D1CD0(logicalBreakAid);
  for (int id = 0; id < kStrategyWeightTables; ++id) {
    tableStrategyWeightsInit(&workspace->strategyWeights[id], id);
  }
  tableJointEffectsInit(&workspace->jointEffects);
  workspace->angerWeights = static_cast<const asset::assetMiscFloats_s*>(OpenAsset(kAngerWeightsName, tag));
  tableInterruptMethodsInit(&workspace->interruptMethods);
  tableAnimWeightsInit(&workspace->animWeights);
  tableBreakCountInit(&workspace->breakCount);
  tableAnimalImpactInit(&workspace->animalImpact);
  workspace->tauntTable = static_cast<const asset::assetMiscFloats_s*>(OpenAsset(kTauntName, tag));
  workspace->fightWateredTable = static_cast<const asset::assetMiscFloats_s*>(OpenAsset(kFightWateredName, tag));
  tableAnimPerchesInit(&workspace->animPerches);
  workspace->interactAnimalAction = static_cast<const tableInteractWeights_s*>(OpenAsset(kInteractAnimalActionName, tag));
  workspace->interactAnimalResponse = static_cast<const tableInteractResponses_s*>(OpenAsset(kInteractAnimalResponseName, tag));
  workspace->interactHelperResponse = static_cast<const tableInteractWeights_s*>(OpenAsset(kInteractHelperResponseName, tag));
}
DETIP_NATIVE(sub_825A8AF0, tableMainInit);

// tableMainRelease(workspace): every table freed and every table asset closed, each table's release inlined. The anim
// weights and anim perches lists and labels are freed but not cleared, as in the original.
void tableMainRelease(tableMainWorkspace_s* workspace) {
  CloseTableAsset(workspace->logicalBreak);
  for (int id = 0; id < kStrategyWeightTables; ++id) {
    ds::dsList2_s& list = workspace->strategyWeights[id].list;
    FreeEntryRows(list.base, list.top);
    List2Destruct(&list);
  }
  ds::dsList2_s& joints = workspace->jointEffects.list;
  FreeEntryRows(joints.base, joints.top);
  if (workspace->jointEffects.animLabels) {
    gl::glMemFree(workspace->jointEffects.animLabels);
  }
  List2Destruct(&joints);
  CloseTableAsset(workspace->angerWeights);
  // tableInterruptMethodsRelease, inlined; its null check of the field's own address has no host meaning.
  if (workspace->interruptMethods) {
    gl::glMemFree(workspace->interruptMethods);
    workspace->interruptMethods = nullptr;
  }
  const ds::dsList_s* const weights = workspace->animWeights.list;
  FreeEntryRows(weights->base, weights->top);
  if (workspace->animWeights.animLabels) {
    gl::glMemFree(workspace->animWeights.animLabels);
  }
  gl::glMemFree(workspace->animWeights.list);
  gl::glMemFree(workspace->breakCount.list);
  workspace->breakCount.list = nullptr;
  CloseTableAsset(workspace->tauntTable);
  CloseTableAsset(workspace->fightWateredTable);
  ds::dsList2_s* const perches = workspace->animPerches.list;
  FreeEntryRows(perches->base, perches->top);
  if (workspace->animPerches.animLabels) {
    gl::glMemFree(workspace->animPerches.animLabels);
  }
  List2Destruct(perches);
  gl::glMemFree(perches);
  CloseTableAsset(workspace->interactAnimalAction);
  CloseTableAsset(workspace->interactAnimalResponse);
  CloseTableAsset(workspace->interactHelperResponse);
}
DETIP_NATIVE(sub_825A8CE0, tableMainRelease);

}  // namespace detip::native::table
