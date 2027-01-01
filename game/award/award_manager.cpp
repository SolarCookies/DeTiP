// award_manager, native: the awards one player waits for, each tested against its requirements and given once met.
//
// Not here: awardManager_Serialise, which walks a guest serialise stream.

#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/award/award_pending.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::award {

namespace {

// The can do counter the borders hold (+20 of a set): no award is given while the set in use holds one.
constexpr uint32_t kCanDoBorder = 20;

// The award a list node is the node of (the node comes first; the manager's sentinel stands in the same place).
awardInst_s* AwardOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<awardInst_s*>(node);
}

}  // namespace

// awardManagerReset(awMan): every waiting award removed, none current.
void awardManagerReset(awardManager_s* awMan) {
  awardInst_s* award = AwardOf(awMan->awardListSentinel.nextPtr);
  while (award != nullptr) {
    awardInst_s* next = AwardOf(award->node.nextPtr);
    meRemoveAward(awMan, award);
    award = next;
  }
  awMan->currentNodePtr = nullptr;
}
DETIP_NATIVE(sub_822B0A88, awardManagerReset);

// meRemoveAward(awMan, awInst): the award unlinked (the current one moves back to its predecessor), its requirement
// asset closed and the award freed.
void meRemoveAward(awardManager_s* awMan, awardInst_s* awInst) {
  if (awMan->currentNodePtr == awInst) {
    awMan->currentNodePtr = AwardOf(awInst->node.prevPtr);
  }
  ds::Unlink(&awInst->node);
  asset::assetManCloseData(awInst->req);
  awInst->req = nullptr;
  gl::glMemFree(awInst);
}
DETIP_NATIVE(sub_822B0AE8, meRemoveAward);

// meTestAward(awMan, player, awInst): the award given and removed when the active scene's garden meets its
// requirements, no award is being shown, the drawn scene is the main garden, the award queue is idle and no award
// script runs. The requirements are evaluated with no target, mode, actor or repeat counter (all four of the
// original's trailing arguments 0).
void meTestAward(awardManager_s* awMan, player::playerInst_s* player, awardInst_s* awInst) {
  const awardId_s* id = &awInst->id;
  // A missing scene reads its garden through null, as the original does.
  garden::gardenMain_s* garden = app::appSceneGetGarden(app::appSceneGetActiveScene());
  if (requirements::requirementsMet(garden, awInst->req, nullptr, 0, nullptr, nullptr) == 0) {
    return;
  }
  if (player::playerAwardsGetPendingAward() != nullptr) {
    return;
  }
  if (support::supportSceneIsThisTheMainGardenScene(app::appSceneGetReallyActiveScene()) == 0) {
    return;
  }
  if (ui::uiStateGetWord(kCanDoBorder) > 0) {
    return;
  }
  if (player::meExecuteAwardScript(player, id) != 0) {
    return;
  }
  if (player::meAcceptAward(player, id) == 0) {
    return;
  }
  meRemoveAward(awMan, awInst);
}
DETIP_NATIVE(sub_822B0B80, meTestAward);

// awardManager_Serialise(stream, awMan): the list sentinel as a registered sub structure, then the current node pointer.
int32_t awardManager_Serialise(serialise::serialiseStream_s* stream, awardManager_s* awMan) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(awardManager_s));
  RWStructure(stream, &awMan->awardListSentinel, "awardListSentinel", kLinkedListNodeTypeId, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &awMan->currentNodePtr, "currentNodePtr");
  return 1;
}
DETIP_NATIVE(sub_822B0C78, awardManager_Serialise);

}  // namespace detip::native::award
