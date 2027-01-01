// support_pinata_animal_imap, native: an animal's influence maps: its default A* avoidance overlay and the feeding and
// sleeping grounds found by weighing its fresh map against the scene's. As stage 1 has it, matching retail.

#include <algorithm>
#include <array>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_astaroverlay.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The overlay's extra cost scale, read from the influence map defaults (0x820E74D0 +28): 50.
constexpr float kOverlayRadius = 50.0f;  // 0x820E74EC

// The overlay's analysis flags: cells at or below the threshold.
constexpr uint32_t kAnalysisBelow = 2;

// The ground searches: cells with an unoccupied A* spot, sorted descending (0x8 | 0x20), in region mode 3.
constexpr uint32_t kGroundSearchFlags = 0x28;
constexpr uint32_t kGroundRegionMode = 3;

// The mind's influence map handle when it has none.
constexpr uint32_t kNoMap = 0xFFFFFFFFu;

// The influence map system's table entry of a handle.
imap::imapSystemMapEntry_s* MapEntry(uint32_t handle) {
  const ds::dsList_s* entries = imap::imapSystemGetWorkspace()->maps->dataList;
  return reinterpret_cast<imap::imapSystemMapEntry_s*>(entries->base.get() + static_cast<uint32_t>(entries->blockSize) * handle);
}

// The animal's ground of one kind: its fresh map (within the stats' freshness band) and the scene's results map, summed
// by the stats' three weights, searched for cells in the stats' range. The result map goes to *resultOut; returns what
// imapAnalysisFindWithinRangeInclusive does. weights are the stats' three weights of the ground: food, friend and foe,
// freshness.
uint32_t BuildGround(actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, Ptr<imap::imapInst_s>* resultOut, ds::dsList2_s* data, const std::array<float, 3>& weights) {
  const stats::statsCommon_s* stats = ActorStats(actor);
  const uint32_t handle = EntityAnimalMindOf(mind)->_imap.mapHandle;
  app::appScene_s* scene = actor->scene;
  if (handle == kNoMap) {
    return 0;
  }
  const float freshness = stats::statsActorAnimalGetGroundFreshness(stats);
  imap::imapSystemMapEntry_s* entry = MapEntry(handle);
  imap::imapInst_s* info = entry->inst;
  ++entry->userCount;
  const imap::imapData_s* header = info->data;
  const float low = header->leastFresh;
  const float high = header->mostFresh;
  const float band = high - freshness;
  const float bottom = std::max(low, band);
  const float middle = (high - bottom) * 0.5f + bottom;
  imap::imapInst_s* fresh = imap::imapCombineCreateMapFromFreshness(info, bottom, high, middle);
  const imap::imapData_s* base = info->data;
  const Ptr<imap::imapInst_s> maps[2] = {info, fresh};
  const imap::imapCombineInfluenceWeight_s terms[3] = {{0, 1, weights[1]}, {0, 0, weights[0]}, {1, 0, weights[2]}};
  imap::imapInst_s* result = imap::meCreateResultsMap(info->scene, base, base->width, base->depth);
  imap::imapCombineCreateMapFromMultiMapInfluenceWeightedSum(result, maps, 2, terms, 3);
  *resultOut = result;
  const uint32_t found = imap::imapAnalysisFindWithinRangeInclusive(result, kGroundSearchFlags, kGroundRegionMode, stats::statsActorAnimalGetGroundLow(stats), 1.0f, scene, data);
  imap::imapSystemMapEntry_s* again = MapEntry(handle);
  --again->userCount;
  imap::imapInstDestroy(fresh);
  return found;
}

}  // namespace

// supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(mind): the mind's A* overlay given its default avoidance region
// (one region of strength 1, radius 50, the stats' avoidance distance) and calculated; nothing without an influence map.
void supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(actor::actorMindInst_s* mind) {
  const stats::statsCommon_s* stats = ActorStats(mind->actor);
  entity::entityMindPinataAnimalIMapAStarOverlay_s* overlay = &EntityAnimalMindOf(mind)->_imap.aStarOverlay;
  if (EntityAnimalMindOf(mind)->_imap.mapHandle == kNoMap) {
    return;
  }
  const float distance = stats::statsActorAnimalGetAvoidanceDistance(stats);
  imap::imapCombineInfluenceWeight_s* old = overlay->influenceWeightArray;
  overlay->threshold = distance;
  const imap::imapCombineInfluenceWeight_s region = {0, 1, 1.0f};
  overlay->influenceWeightArrayLength = 1;
  overlay->extraCostScale = kOverlayRadius;
  if (old != nullptr) {
    gl::glMemFree(old);
    overlay->influenceWeightArray = nullptr;
  }
  auto* regions = static_cast<imap::imapCombineInfluenceWeight_s*>(gl::glMemAlloc(sizeof(imap::imapCombineInfluenceWeight_s)));
  overlay->influenceWeightArray = regions;
  *regions = region;
  overlay->analysisFlags = kAnalysisBelow;
  entity::entityMindPinataAnimalIMapAStarOverlayCalculate(overlay);
}
DETIP_NATIVE(sub_8255A988, supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault);

// supportPinataAnimalIMapBuildFeedingGround(mind, actor, resultOut, data): the cells of the animal's feeding ground.
uint32_t supportPinataAnimalIMapBuildFeedingGround(actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, Ptr<imap::imapInst_s>* resultOut, ds::dsList2_s* data) {
  const stats::statsActorAnimal_ImapStrategies_ImapFeedingGround_s* ground = stats::statsActorAnimalGetFeedingGround(ActorStats(actor));
  return BuildGround(mind, actor, resultOut, data, {ground->foodWeight, ground->friendFoeWeight, ground->freshnessWeight});
}
DETIP_NATIVE(sub_8255AA80, supportPinataAnimalIMapBuildFeedingGround);

// supportPinataAnimalIMapBuildSleepingGround(mind, actor, resultOut, data): the cells of the animal's sleeping ground.
uint32_t supportPinataAnimalIMapBuildSleepingGround(actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, Ptr<imap::imapInst_s>* resultOut, ds::dsList2_s* data) {
  const stats::statsActorAnimal_ImapStrategies_ImapSleepingGround_s* ground = stats::statsActorAnimalGetSleepingGround(ActorStats(actor));
  return BuildGround(mind, actor, resultOut, data, {ground->foodWeight, ground->friendFoeWeight, ground->freshnessWeight});
}
DETIP_NATIVE(sub_8255AC20, supportPinataAnimalIMapBuildSleepingGround);

}  // namespace detip::native::support
