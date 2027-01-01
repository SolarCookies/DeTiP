// obj_netsync_docreate, native: the version 1 create messages of digital objects, from the master box and to the slaves.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::obj {

namespace {

// The message header readers of the master's and the slave's messages.
using HeaderFrom = uint32_t (*)(const uint8_t* buffer, gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, int32_t convertToLocal);

// Reads the message header with `from` and every class's part of function set `set` into a shared buffer; returns the
// buffer.
uint8_t* ReadParams(HeaderFrom from, uint32_t set, const uint8_t* data, uint32_t* pos) {
  uint8_t* buffer = objNetSyncGetBuffer();
  objNetSyncCreateParams_s* params = Params(buffer);
  uint32_t size = 0;
  const uint32_t consumed = from(data, &params->gameId, &size, &params->defId, &params->objParamsAidHash, *pos, 1);
  *pos += consumed;
  objNetSyncCallGenericUnpack(set, nullptr, params->defId, params, data, pos);
  return buffer;
}

}  // namespace

// objNetSyncUnpackDOV1CreateMASTERParams(data, pos): a master's create message's parameters read from data at *pos into
// new memory.
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateMASTERParams(const uint8_t* data, uint32_t* pos) {
  uint8_t* buffer = ReadParams(net::netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERFrom, kSetDOV1CreateMaster, data, pos);
  const uint32_t size = ParamsSizeFn(buffer, kSetDOV1CreateMaster)(Params(buffer));
  return FinishParams(buffer, size, nullptr);
}
DETIP_NATIVE(sub_82250A60, objNetSyncUnpackDOV1CreateMASTERParams);

// objNetSyncUnpackDOV1CreateSLAVEParams(data, pos, dest): a slave's create message's parameters read from data at *pos
// into dest (new memory without one).
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateSLAVEParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest) {
  uint8_t* buffer = ReadParams(net::netPackCommonDoWithSizeAndObjDefIdAndParamsAidSLAVEFrom, kSetDOV1CreateSlave, data, pos);
  const uint32_t size = ParamsSizeFn(buffer, kSetDOV1CreateSlave)(Params(buffer));
  return FinishParams(buffer, size, dest);
}
DETIP_NATIVE(sub_82250B50, objNetSyncUnpackDOV1CreateSLAVEParams);

// objNetSyncExecuteDOV1CreateSLAVEParams(params): the object a slave's create parameters describe, built by its class.
objInst_s* objNetSyncExecuteDOV1CreateSLAVEParams(objNetSyncCreateParams_s* params) {
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(params->defId));
  return funcs->netsync[kSetDOV1CreateSlave].netSyncGenericExecute(nullptr, params);
}
DETIP_NATIVE(sub_82250C50, objNetSyncExecuteDOV1CreateSLAVEParams);

}  // namespace detip::native::obj
