// obj_netsync_delete, native: the destroy message, which removes another box's object here.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_netsync/obj_netsync_pending.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::obj {

// objNetSyncUnpackDestroy(data, pos): reads a destroy message at *pos and has the object it names destroy itself.
// Returns that object, or null when there is none here (then *pos skips the message by the size it gives). (The
// original reads the size into a local it leaves uninitialised; it is cleared here.)
objInst_s* objNetSyncUnpackDestroy(const uint8_t* data, uint32_t* pos) {
  uint8_t* buffer = objNetSyncGetBuffer();
  objNetSyncCreateParams_s* params = Params(buffer);
  const uint32_t start = *pos;
  const net::netPackInst_s* pack = &net::netPackCommonGetWorkspace()->objCompleteWithSize;
  net::netPackCommonAvatarFrom(data, &params->gameId, start, 1u);
  uint32_t size = 0;
  net::netPackInstCompressFrom(pack, data, &size, 1u, start);
  *pos += pack->sizeInBits;
  objInst_s* owner = reinterpret_cast<objInst_s*>(game::gameIdFindOwner(&params->gameId, 0u, 1u));
  if (owner == nullptr) {
    *pos = size + start;
    objNetSyncFreeBuffer(buffer);
    return nullptr;
  }
  objNetSyncCallGenericUnpack(kSetDestroy, owner, owner->defId, params, data, pos);
  params->versionNumber = kNetSyncVersion2;
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(owner->defId));
  if (funcs != nullptr && funcs->netsync[kSetDestroy].netSyncGetGenericParamsSize != nullptr) {
    funcs->netsync[kSetDestroy].netSyncGetGenericParamsSize(params);
  }
  owner->func->netsync[kSetDestroy].netSyncGenericExecute(owner, params);
  objNetSyncFreeBuffer(buffer);
  return owner;
}
DETIP_NATIVE(sub_82250920, objNetSyncUnpackDestroy);

}  // namespace detip::native::obj
