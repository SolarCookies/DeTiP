// imap_inst, native: an influence map instance: its data and the update policy that refreshes it.

#include <cstdint>

#include "game/astar/astar.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "core/native.h"

namespace detip::native::imap {

// imapInstDestroy(inst): the policy deleted, the data destroyed, inst freed.
void imapInstDestroy(imapInst_s* inst) {
  if (inst->policy) {
    obj::objFactoryDeleteInst(&inst->policy->__objInst);
    inst->policy = nullptr;
  }
  if (inst->data) {
    imapDataDestroy(inst->data);
    inst->data = nullptr;
  }
  gl::glMemFree(inst);
}
DETIP_NATIVE(sub_824F5750, imapInstDestroy);

// imapInstUpdateMapItems(inst, target, scene): the policy updates target's items from the instance's data; a target
// other than the data also takes its trapped test settings (an emptied node list, or a new one). Either way target is
// marked as having its items updated.
void imapInstUpdateMapItems(imapInst_s* inst, imapData_s* target, app::appScene_s* scene) {
  imapUpdatePolicyInst_s* const policy = inst->policy;
  const imapUpdatePolicyFunc_s* funcs = PolicyFuncs(policy);
  funcs->updateMapItems(policy, inst->data, target, scene);
  const imapData_s* source = inst->data;
  if (source != target) {
    target->trappedEnabled = source->trappedEnabled;
    astar::aStarSurfaceTableCopy(&target->trappedSurfaceTable, &source->trappedSurfaceTable);
    target->trappedLayer = source->trappedLayer;
    target->trappedPos = source->trappedPos;
    astar::aStarNodeList_s* const nodeList = target->trappedNodeList;
    target->trappedRadius = source->trappedRadius;
    if (nodeList != nullptr) {
      nodeList->nodeList.listSize = 0;
      nodeList->nodeList.top = nodeList->nodeList.base;
    } else {
      target->trappedNodeList = astar::aStarNodeListAlloc(target->onAStarData);
    }
  }
  AtomicSwap(target->processingState, kDataItemsUpdated);
}
DETIP_NATIVE(sub_824F57B8, imapInstUpdateMapItems);

// imapDataUpdateTrapped(data) (name proposed; IDA has imapInstUpdateMapInfluences, which takes a policy and the data in
// the beta): whether the trapped test's position, inside the garden bounds on x and z, is trapped on the map's A* data.
// No A* data, the test switched off or a position outside gives 0.
void imapDataUpdateTrapped(imapData_s* data) {
  uint32_t trapped = 0;
  astar::aStarData_s* const aStarData = data->onAStarData;
  if (aStarData != nullptr) {
    const float minX = data->gardenMinWp.x;
    const float minZ = data->gardenMinWp.z;
    const float maxX = data->gardenMaxWp.x;
    const float maxZ = data->gardenMaxWp.z;
    const float posX = data->trappedPos.x;
    const float posZ = data->trappedPos.z;
    const float radius = data->trappedRadius;
    Ptr<astar::aStarNodeList_s> nodeList = data->trappedNodeList;
    const mlVec min = {minX, data->gardenMinWp.y, minZ};
    const mlVec max = {maxX, data->gardenMaxWp.y, maxZ};
    const mlVec pos = {posX, data->trappedPos.y, posZ};
    if (data->trappedEnabled != 0 && !(posX < minX) && !(posZ < minZ) && !(posX > maxX) && !(posZ > maxZ)) {
      trapped = support::supportPinataTrappedCalculateIsTrapped(aStarData, &data->trappedSurfaceTable, data->trappedLayer, &pos, &min, &max, radius, &nodeList);
    }
  }
  data->isTrapped = trapped;
}
DETIP_NATIVE(sub_824F6E68, imapDataUpdateTrapped);

}  // namespace detip::native::imap
