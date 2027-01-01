// entity mind pinata animal imap astar overlay, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_astaroverlay.cpp): the animal
// mind's A* overlay: extra path costs from the cells of its influence map about a threshold.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_astaroverlay.h"

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/scene/scene_astar.h"

namespace detip::native::entity {

namespace {

// The handle's entry in the imap system's map table (its maps' data list, an entry of the list's block size per
// handle): a use count and the map.
imap::imapSystemMapEntry_s* MapEntry(uint32_t handle) {
  const ds::dsList_s* const table = imap::imapSystemGetWorkspace()->maps->dataList;
  return reinterpret_cast<imap::imapSystemMapEntry_s*>(table->base + handle * table->blockSize);
}

// The scene of the mind the overlay belongs to.
app::appScene_s* OverlayScene(const entityMindPinataAnimalIMapAStarOverlay_s* overlay) {
  return overlay->mindAnimal->mind.actor->scene;
}

// meBuildExtraCostNodeList(overlay): the extra cost nodes made again: the A* nodes inside each extra cost cell's box,
// grabbed from the scene's A* lists and concatenated, each grabbed list freed (dsList2Free, inlined).
void meBuildExtraCostNodeList(entityMindPinataAnimalIMapAStarOverlay_s* overlay) {
  const imap::imapData_s* const data = overlay->overlayMap->data;
  app::appScene_s* const scene = OverlayScene(overlay);
  astar::aStarNodeList_s* const old = overlay->extraCostNodeList;
  if (old != nullptr) {
    ds::dsList2Destruct(&old->nodeList);
    gl::glMemFree(old);
    overlay->extraCostNodeList = nullptr;
  }
  scene::sceneAStarWorkspace_s* const aStar = &scene->aStar;
  astar::aStarNodeList_s* const list = astar::aStarNodeListAlloc(aStar->data);
  const uint8_t* cell = overlay->extraCostCellList.base;
  const uint8_t* const end = overlay->extraCostCellList.top;
  overlay->extraCostNodeList = list;
  ml::mlVec min;
  ml::mlVec max;
  for (; cell < end; cell += sizeof(imap::imapCoord_s)) {
    imap::imapDataCellGetMinMaxWp(data, &min, &max, reinterpret_cast<const imap::imapCoord_s*>(cell));
    astar::aStarNodeList_s* const grabbed = scene::sceneAStarListGrabNodesBox(aStar, &min, &max);
    astar::aStarNodeListConcat(&overlay->extraCostNodeList, grabbed);
    ds::dsList2Destruct(&grabbed->nodeList);
    gl::glMemFree(grabbed);
  }
}
DETIP_NATIVE(sub_82394F58, meBuildExtraCostNodeList);

}  // namespace

// entityMindPinataAnimalIMapAStarOverlayCalculate(overlay): the overlay's map made again from the animal's influence
// map (held while it is read: imapSystemAcquireIMapForHandle and RelinquishIMapForHandle, inlined) as a weighted sum of
// its influences, and the A* nodes under the cells the analysis finds about the threshold collected as extra cost
// nodes.
void entityMindPinataAnimalIMapAStarOverlayCalculate(entityMindPinataAnimalIMapAStarOverlay_s* overlay) {
  app::appScene_s* const scene = OverlayScene(overlay);
  entityMindPinataAnimalIMapAStarOverlay_meCleanMapAndDependents(overlay);
  imap::imapSystemMapEntry_s* const entry = MapEntry(overlay->mindAnimal->_imap.mapHandle);
  ++entry->userCount;
  imap::imapInst_s* const map = entry->inst;
  const uint32_t weightCount = overlay->influenceWeightArrayLength;
  const imap::imapCombineInfluenceWeight_s* const weights = overlay->influenceWeightArray;
  const imap::imapData_s* const data = map->data;
  imap::imapInst_s* const results = imap::meCreateResultsMap(map->scene, data, data->width, data->depth);
  const Ptr<imap::imapInst_s> maps[1] = {map};
  imap::imapCombineCreateMapFromMultiMapInfluenceWeightedSum(results, maps, 1, weights, weightCount);
  overlay->overlayMap = results;
  imap::imapSystemMapEntry_s* const released = MapEntry(overlay->mindAnimal->_imap.mapHandle);
  --released->userCount;
  const float threshold = overlay->threshold;
  if (imap::imapAnalysisFindAboutThreshold(overlay->overlayMap, overlay->analysisFlags, 0, scene, threshold, &overlay->extraCostCellList) != 0) {
    meBuildExtraCostNodeList(overlay);
  }
}
DETIP_NATIVE(sub_82394DF0, entityMindPinataAnimalIMapAStarOverlayCalculate);

// entityMindPinataAnimalIMapAStarOverlay_meCleanMapAndDependents(overlay): the overlay's influence map destroyed, its
// extra cost cell list let go and its extra cost node list freed.
void entityMindPinataAnimalIMapAStarOverlay_meCleanMapAndDependents(entityMindPinataAnimalIMapAStarOverlay_s* overlay) {
  imap::imapInst_s* const map = overlay->overlayMap;
  if (map != nullptr) {
    imap::imapInstDestroy(map);
    overlay->overlayMap = nullptr;
  }
  ds::dsList2Destruct(&overlay->extraCostCellList);
  astar::aStarNodeList_s* const nodes = overlay->extraCostNodeList;
  if (nodes != nullptr) {
    ds::dsList2Destruct(&nodes->nodeList);
    gl::glMemFree(nodes);
    overlay->extraCostNodeList = nullptr;
  }
}
DETIP_NATIVE(sub_82394EF8, entityMindPinataAnimalIMapAStarOverlay_meCleanMapAndDependents);

}  // namespace detip::native::entity
