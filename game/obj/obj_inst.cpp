// obj_inst, native: the part of every instance the obj class owns: its id, its tag and its net sync state, and the
// messages every object takes.

#include <cstring>

#include "game/obj/obj.h"
#include "game/obj/obj_pending.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::obj {

namespace {

constexpr int32_t kShopSceneFirst = 36;  // the shops' interiors, 36 (General Store) to 44 (Langston)
constexpr int32_t kShopSceneLast = 44;

// Whether a scene is one of the shops' interiors, by the app's scene units.
bool IsShopScene(const app::appScene_s* scene) {
  for (uint32_t unit = 0; unit < app::kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      const int32_t type = app::appSceneWorkspaceGetUnitType(unit);
      return type >= kShopSceneFirst && type <= kShopSceneLast;
    }
  }
  return false;
}

constexpr uint32_t kGameIdInstStructure = 6003;   // gameIdInst_s
constexpr uint32_t kNetSyncInstStructure = 6006;  // objNetSyncInst_s

}  // namespace

// _objInstConstruct(inst, params, fromStream): the obj part of a new instance: its params' aid, and unless it is read
// from a save, its tag, id and net sync state. In a garden scene (or the front end's) it always syncs.
int32_t _objInstConstruct(objInst_s* inst, const objParams_s* params, int32_t fromStream) {
  if (static_cast<const uint8_t*>(inst->objParamsAid) != params->objParamsAid) {
    std::memcpy(inst->objParamsAid, params->objParamsAid, kAidSize);
  }
  if (fromStream == 0) {
    inst->tag = objTagGetFromName(params->tag);
    game::gameIdSetup(&inst->_id, &params->idParams, inst);
    objNetSyncInst_s& netsync = inst->_netsync;
    netsync.lifeTimer = 0.0f;
    netsync.updateDelayTimer = 0.0f;
    netsync.updateForcedTimer = 0.0f;
    netsync.updateDelayTimerDefault = params->netSyncParams.updateDelayTimerDefault;
    netsync.updateForcedTimerDefault = params->netSyncParams.updateForcedTimerDefault;
    netsync.updateOnDirtyFlags = params->netSyncParams.dirtyFlags;
    netsync.actualDirtyFlags = 0;
    netsync.properties = params->netSyncParams.properties;
    netsync.doProperties = params->netSyncParams.doProperties;
    const uint32_t canUpdate = meObjNetSyncCanSyncAtAll(inst);
    netsync.timeSinceLastSentUpdate = 0.0f;
    netsync.canUpdate = canUpdate;
    netsync.requiresForcedUpdate = 0;
    netsync.timeSinceLastSentUpdatePrev = gl::glTickerGetRetraceSecs();
    netsync.timeSinceLastReceivedUpdate = gl::glTickerGetRetraceSecs();
    netsync.timeSinceLastReceivedUpdatePrev = gl::glTickerGetRetraceSecs();
  }
  objNetSyncUpdateLifeTimer(inst, 1);
  const uint32_t properties = inst->_netsync.properties | kNetSyncNew;
  inst->_netsync.properties = properties;
  const app::appScene_s* scene = params->scene;
  if (scene == nullptr) {
    return 1;
  }
  if (support::supportSceneIsThisASubGardenScene(scene) == 0 && !IsShopScene(scene)) {
    if (support::supportSceneIsThisTheFrontEndGardenScene(scene) == 0) {
      return 1;
    }
  }
  inst->_netsync.properties = properties | kNetSyncAlwaysSync;
  inst->_netsync.canUpdate = meObjNetSyncCanSyncAtAll(inst);
  return 1;
}
DETIP_NATIVE(sub_82250170, _objInstConstruct);

// _objInstDestruct(inst): the instance's id leaves the gameId storage of the box and save slot that made it.
void _objInstDestruct(objInst_s* inst) {
  const int32_t key = static_cast<int8_t>(inst->_id.complete.key);
  const uint32_t save = inst->_id.complete.save;
  game::gameIdStorage_s* storage = key == -1 ? game::gameIdWorkspaceGetLocalStorage(save) : game::gameIdWorkspaceGetRemoteStorage(save, key);
  game::gameIdWorkspaceStorageRemove(storage, &inst->_id);
}
DETIP_NATIVE(sub_82250310, _objInstDestruct);

// objInstIsDerivedFrom(inst, defId): 1 when inst's class is defId or derives from it, else 0.
int32_t objInstIsDerivedFrom(const objInst_s* inst, int32_t defId) {
  int32_t id = static_cast<int32_t>(inst->defId);
  while (id != 0) {
    if (id == defId) {
      return 1;
    }
    id = objDefGetUnit(id)->parentId;
  }
  return 0;
}
DETIP_NATIVE(sub_82250520, objInstIsDerivedFrom);

// objMsgInit(msg, id): a message of type id, cleared past its id to the size the message table gives.
void objMsgInit(objMsg_s* msg, uint32_t id) {
  const uint32_t rest = objMsgGetSize(id) - sizeof(objMsg_s);
  if (rest != 0) {
    std::memset(reinterpret_cast<uint8_t*>(msg) + sizeof(objMsg_s), 0, rest);
  }
  msg->id = id;
}
DETIP_NATIVE(rex_objMsgInit_82250578, objMsgInit);

// A message sent to an object, as the original inlines it: the handler of its class's function table.
uint32_t objInstSendMsg(objInst_s* inst, objMsg_s* msg) {
  return inst->func->message(inst, msg);
}

// objInst_Serialise(stream, inst): the obj part of an instance: its class and tag (their results not kept), its id
// (whose owner a read sets to inst) and its net sync state, each a registered sub structure. Returns 1.
int32_t objInst_Serialise(serialise::serialiseStream_s* stream, objInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(objInst_s));
  RWIntLeaveSuccess(stream, &inst->defId, "defId");
  RWIntLeaveSuccess(stream, &inst->tag, "tag");
  RWStructure(stream, &inst->_id, "_id", kGameIdInstStructure, 1, game::gameIdInst_Serialise);
  if (stream->streamType == kStreamRead) {
    inst->_id.owner = inst;
  }
  RWStructure(stream, &inst->_netsync, "_netsync", kNetSyncInstStructure, 1, objNetSyncInst_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82250368, objInst_Serialise);

}  // namespace detip::native::obj
