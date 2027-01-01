// obj_netsync_update, native: the update message, an object's changing state sent from the box that owns it.
// The unpack only walks the class chain; each class's unpack reads its own part.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/obj/obj_pending.h"

namespace detip::native::obj {

namespace {

constexpr float kLifeLocal = 15.0f;   // 0x82109684
constexpr float kLifeRemote = 60.0f;  // 0x821611C0

// The life timer an update gives an object: 15 seconds when it is this box's, else 60.
float LifeAfterUpdate(const objInst_s* inst) {
  const uint32_t result = objIdIsLocal(inst->_id.complete.key, inst->_id.complete.save);
  return static_cast<int8_t>(result) == -1 ? kLifeLocal : kLifeRemote;
}

// A since timer restarted: its previous value kept (a retrace when it never ran), then 0.
void Restart(float& since, float& previous) {
  const float time = since;
  if (time == 0.0f) {
    previous = gl::glTickerGetRetraceSecs();
  } else {
    previous = time;
  }
  since = 0.0f;
}

}  // namespace

// objNetSyncPackUpdate(inst, buffer, pos, compress): writes inst's update message at *pos: room for the header, every
// class's part, then the header (compressed: the size alone; plain: the game id and the size). The sent timer restarts
// and the life timer is reset.
void objNetSyncPackUpdate(objInst_s* inst, uint8_t* buffer, uint32_t* pos, int32_t compress) {
  objNetSyncInst_s& netsync = inst->_netsync;
  const uint32_t start = *pos;
  Restart(netsync.timeSinceLastSentUpdate, netsync.timeSinceLastSentUpdatePrev);
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  const uint32_t header = compress != 0 ? packs->objWithSizeNoId.sizeInBits : packs->objCompleteWithSize.sizeInBits;
  *pos += header;
  objNetSyncCallGenericPack(kSetUpdate, inst, inst->defId, buffer, pos);
  const uint32_t size = *pos - start;
  if (compress != 0) {
    net::netPackInstCompressTo(&packs->objWithSizeNoId, buffer, &size, 0u, start);
  } else {
    net::netPackCommonObjWithSizeTo(buffer, inst, size, start, 1);
  }
  const float life = LifeAfterUpdate(inst);
  netsync.requiresForcedUpdate = 0;
  netsync.lifeTimer = life;
}
DETIP_NATIVE(sub_822510E0, objNetSyncPackUpdate);

// objNetSyncUnpackUpdateCommon(inst, data, pos, received, unused, params): reads an update for inst from data at *pos
// into params, every class its part. A received update also restarts the received timer, resets the life timer and is
// executed. Returns the class's params size (0 without one).
uint32_t objNetSyncUnpackUpdateCommon(objInst_s* inst, const uint8_t* data, uint32_t* pos, int32_t received, [[maybe_unused]] uint32_t unused, objNetSyncCreateParams_s* params) {
  objNetSyncInst_s& netsync = inst->_netsync;
  if (received != 0) {
    netsync.lifeTimer = LifeAfterUpdate(inst);
    Restart(netsync.timeSinceLastReceivedUpdate, netsync.timeSinceLastReceivedUpdatePrev);
    netsync.requiresForcedUpdate = 0;
  }
  objNetSyncCallGenericUnpack(kSetUpdate, inst, inst->defId, params, data, pos);
  uint32_t size = 0;
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(inst->defId));
  if (funcs != nullptr && funcs->netsync[kSetUpdate].netSyncGetGenericParamsSize != nullptr) {
    size = funcs->netsync[kSetUpdate].netSyncGetGenericParamsSize(params);
  }
  if (received != 0) {
    inst->func->netsync[kSetUpdate].netSyncGenericExecute(inst, params);
  }
  return size;
}
DETIP_NATIVE(sub_822511F8, objNetSyncUnpackUpdateCommon);

// objNetSyncGetUpdateSize(set, inst, defId, size): adds to *size what every class from the root down to defId writes
// for a message of kind set (a class sharing its parent's size function is skipped).
void objNetSyncGetUpdateSize(uint32_t set, objInst_s* inst, uint32_t defId, uint32_t* size) {
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
  const objNetSyncGetSizeFunc sizeFn = funcs->netsync[set].netSyncGetGenericSize;
  const int32_t parent = objDefGetUnit(static_cast<int32_t>(defId))->parentId;
  objNetSyncGetSizeFunc parentSizeFn = nullptr;
  if (parent != 0) {
    objNetSyncGetUpdateSize(set, inst, static_cast<uint32_t>(parent), size);
    parentSizeFn = objDefGetFuncPtr(parent)->netsync[set].netSyncGetGenericSize;
  }
  if (sizeFn != nullptr && parentSizeFn != sizeFn) {
    const uint32_t bytes = sizeFn(inst);
    *size += bytes;
  }
}
DETIP_NATIVE(sub_822519E8, objNetSyncGetUpdateSize);

}  // namespace detip::native::obj
