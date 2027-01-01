// generator2_createlist, native: the visitors waiting to be created, each with the asset bundles it loads.

#include <bit>
#include <cstdint>

#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list.h"
#include "game/garden/garden.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/stats/stats.h"
#include "ml/ml_rnd.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

constexpr int32_t kMaxVisitors = 6;      // no more are spawned, or queued with those counted, while this many count
constexpr uint32_t kKindPlain = 0;       // a plain visitor
constexpr uint32_t kKindTutorial = 4;    // a starting animal
constexpr uint32_t kSpaceKindVisitor = 0;
constexpr float kFullGardenRefusal = std::bit_cast<float>(0x3F666666u);  // 0.9, 0x82048198

// The bundles of a block's load unit freed, then the load unit.
void FreeLoadUnit(generator2CreateListUnit_s* block) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(block->loadUnit);
  gl::glMemFree(block->loadUnit);
  block->loadUnit = nullptr;
}

}  // namespace

// meFreeBlock(block): the bundles the block's load unit holds freed, then the load unit.
void meFreeBlock(generator2CreateListUnit_s* block) {
  FreeLoadUnit(block);
}
DETIP_NATIVE(sub_824EC210, meFreeBlock);

// generator2CreateListTick(generator, gardenMain): the first visitor waiting, once its bundles are loaded, leaves the
// list: its tag's budget is given back, and unless six visitors count in the garden it is spawned (a plain one taking an
// animal remembered by the history), marked pending and counted as a non resident. Its bundles are freed either way.
void generator2CreateListTick(generator2Generator_s* generator, garden::gardenMain_s* gardenMain) {
  ds::dsList_s* list = generator->createList;
  if (list->top == list->base) {
    return;
  }
  auto* block = reinterpret_cast<generator2CreateListUnit_s*>(list->base.get());
  // The original builds the tag's stats aid here and never reads it.
  char statsAid[stats::kAidTextSize];
  stats::statsCommonGetStatsAidFromTag(block->tag, statsAid);
  if (asset::assetDbPackageManagerIsUnitLoaded(block->loadUnit) == 0) {
    return;
  }
  const int32_t budgetTag = block->tag;
  garden::gardenBudgetRemoveTag(budgetTag, support::supportPinataTagClassify(budgetTag));
  --generator->animalsWaitingForBundle;
  const int32_t visitors = generator->activeList->totalNonVisitors;
  const uint32_t kind = block->kind;
  const int32_t tag = block->tag;
  if (visitors < kMaxVisitors || !budget::VisitorLimitHolds()) {  // native only: the garden budget's override, No Garden Limits (game/budget)
    avatar::avatarInst_s* avatar = spawn_wildpinata(gardenMain, generator->sceneId, tag, kind);
    if (avatar != nullptr && (kind == kKindPlain || kind == kKindTutorial)) {
      if (kind == kKindPlain && generator->historyMan) {
        generator2PeekApplyToAnimal(generator->historyMan, gardenMain, avatar);
      }
      generator2GeneratorSetPendingAppearance(generator, tag);
      generator2GeneratorAddSpeciesNonResident(generator, tag);
    }
  }
  FreeLoadUnit(block);
  ds::dsListRemoveBlock(generator->createList, block);
}
DETIP_NATIVE(sub_824EBBA8, generator2CreateListTick);

// generator2CreateListAdd(generator, gardenMain, tag, kind): a visitor of `tag` queued to be created, its bundles
// loading into a load unit of its own: not while six visitors are counted and queued, mostly not (nine times in ten)
// when the garden has no space, not when the budget refuses the tag (the retail binary inlines
// gardenBudgetGetIsTagAvailable for the animals' class), and not when the tag is queued already. The tag is added to
// the garden budget and the generator waits for one more bundle. Returns 1 when it was queued.
int32_t generator2CreateListAdd(generator2Generator_s* generator, garden::gardenMain_s* gardenMain, int32_t tag, uint32_t kind) {
  if (cheats::cheatsRefusesVisitor(tag)) {  // native only: the cheat No Pesters (game/cheats)
    return 0;
  }
  if (static_cast<uint32_t>(generator->activeList->totalNonVisitors) + generator->createList->listSize >= static_cast<uint32_t>(kMaxVisitors) && budget::VisitorLimitHolds()) {  // native only: the garden budget's override, No Garden Limits
    return 0;
  }
  if (garden::SpaceCheck2(kSpaceKindVisitor) != 0 && ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kFullGardenRefusal)) {
    return 0;
  }
  if (garden::gardenBudgetGetIsTagAvailable(tag, kClassAnimal) == 0) {
    return 0;
  }
  char statsAid[stats::kAidTextSize];
  uint8_t aid[stats::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, statsAid);
  asset::statsCommonGetStatsAidFromTag(statsAid, aid);
  const ds::dsList_s* list = generator->createList;
  for (const uint8_t* at = list->base; at < list->top.get(); at += list->blockSize) {
    if (reinterpret_cast<const generator2CreateListUnit_s*>(at)->tag == tag) {
      return 0;
    }
  }
  auto* block = static_cast<generator2CreateListUnit_s*>(ds::dsListInsert(&generator->createList));
  block->kind = kind;
  block->tag = tag;
  auto* unit = static_cast<asset::assetDbPackageManagerLoadUnit_s*>(gl::glMemAlloc(asset::assetDbPackageManagerLoadUnitSize()));
  block->loadUnit = unit;
  const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0u, garden == gardenMain ? 1u : 0u);
  garden::gardenBudgetAddTag(tag, support::supportPinataTagClassify(tag));
  ++generator->animalsWaitingForBundle;
  return 1;
}
DETIP_NATIVE(sub_824EBCC0, generator2CreateListAdd);

}  // namespace detip::native::generator2
