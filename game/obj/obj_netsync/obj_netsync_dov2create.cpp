// obj_netsync_dov2create, native: the version 2 create message of digital objects.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_guard.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::obj {

// objNetSyncPackDOV2Create(inst, buffer, pos): writes inst's create message at *pos: every class's part after room for
// the header, then the header with the size of those parts. Returns what the header writer returns.
uint32_t objNetSyncPackDOV2Create(objInst_s* inst, uint8_t* buffer, uint32_t* pos) {
  const uint32_t start = *pos;
  *pos = start + net::netPackCommonGetWorkspace()->doWithSizeAndObjDefIdAndParamsAidMaster.sizeInBits;
  objNetSyncCallGenericPack(kSetDOV2Create, inst, inst->defId, buffer, pos);
  return net::netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(buffer, inst, *pos - start, start, 1);
}
DETIP_NATIVE(sub_82250DC0, objNetSyncPackDOV2Create);

// objNetSyncUnpackDOV2CreateParams(data, pos, dest): a version 2 create message's parameters read from data at *pos
// into dest (new memory without one); null for no class, or a class without a params size. Natively also null for what a
// guard on this thread refuses (obj_netsync_guard.h).
objNetSyncCreateParams_s* objNetSyncUnpackDOV2CreateParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest) {
  uint8_t* buffer = objNetSyncGetBuffer();
  if (!objNetSyncGuardAllowsRead(buffer, *pos)) {
    return objNetSyncGuardRefuse(buffer, dest);
  }
  objNetSyncCreateParams_s* params = Params(buffer);
  uint32_t size = 0;
  const uint32_t consumed = net::netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERFrom(data, &params->gameId, &size, &params->defId, &params->objParamsAidHash, *pos, 1);
  params->size = *pos + size;  // native only: where the message ends, for a class that may have more to read (pinataactor)
  *pos += consumed;
  if (!objNetSyncGuardAllowsObject(params->defId)) {
    return objNetSyncGuardRefuse(buffer, dest);
  }
  objNetSyncCallGenericUnpack(kSetDOV2Create, nullptr, params->defId, params, data, pos);
  const uint32_t defId = params->defId;
  if (defId == 0) {
    objNetSyncFreeBuffer(buffer);
    return nullptr;
  }
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
  if (funcs == nullptr || funcs->netsync[kSetDOV2Create].netSyncGetGenericParamsSize == nullptr) {
    objNetSyncFreeBuffer(buffer);
    return nullptr;
  }
  const uint32_t paramsSize = funcs->netsync[kSetDOV2Create].netSyncGetGenericParamsSize(params);
  if (!objNetSyncGuardAllowsCopy(*pos, paramsSize, dest)) {
    return objNetSyncGuardRefuse(buffer, dest);
  }
  return FinishParams(buffer, paramsSize, dest);
}
DETIP_NATIVE(sub_82250E30, objNetSyncUnpackDOV2CreateParams);

// objNetSyncExecuteDOV2CreateParams(params): the object version 2 create parameters describe, built by its class.
objInst_s* objNetSyncExecuteDOV2CreateParams(objNetSyncCreateParams_s* params) {
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(params->defId));
  return funcs->netsync[kSetDOV2Create].netSyncGenericExecute(nullptr, params);
}
DETIP_NATIVE(sub_82250F70, objNetSyncExecuteDOV2CreateParams);

}  // namespace detip::native::obj
