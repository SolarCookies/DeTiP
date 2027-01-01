// obj_netsync_create, native: the create message, which builds another box's object here.

#include <cstring>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_netsync/obj_netsync_pending.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::obj {

namespace {

constexpr uint32_t kDefIdMax = 184;

}  // namespace

// objNetSyncUnpackCreate(data, pos, properties): the object a create message describes, built here unless an object
// with its id exists already (then null).
objInst_s* objNetSyncUnpackCreate(const uint8_t* data, uint32_t* pos, uint32_t properties) {
  objNetSyncCreateParams_s* params = objNetSyncUnpackCreateParams(data, pos, properties);
  if (params == nullptr) {
    return nullptr;
  }
  objInst_s* inst = nullptr;
  if (game::gameIdFindOwner(&params->gameId, 1u, 1u) == nullptr) {
    const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(params->defId));
    inst = funcs->netsync[kSetCreate].netSyncGenericExecute(nullptr, params);
  }
  gl::glMemFree(params);
  return inst;
}
DETIP_NATIVE(sub_82250618, objNetSyncUnpackCreate);

// objNetSyncUnpackCreateParams(data, pos, properties): a create message's parameters read from data at *pos (which
// moves past them) into new memory of the class's params size, or null for a class id past the table. A class without
// a params size gives null too.
objNetSyncCreateParams_s* objNetSyncUnpackCreateParams(const uint8_t* data, uint32_t* pos, uint32_t properties) {
  uint8_t* buffer = objNetSyncGetBuffer();
  objNetSyncCreateParams_s* params = Params(buffer);
  params->properties = properties;
  uint32_t size = 0;
  const uint32_t consumed = net::netPackCommonObjWithSizeAndObjDefIdAndParamsAidFrom(data, &params->gameId, &size, &params->defId, &params->objParamsAidHash, *pos, 1);
  *pos += consumed;
  if (params->defId > kDefIdMax) {
    objNetSyncFreeBuffer(buffer);
    return nullptr;
  }
  objNetSyncCallGenericUnpack(kSetCreate, nullptr, params->defId, params, data, pos);
  const objNetSyncGetParamsSizeFunc sizeFn = ParamsSizeFn(buffer, kSetCreate);
  objNetSyncCreateParams_s* copy = nullptr;
  if (sizeFn != nullptr) {
    params->size = sizeFn(params);
    copy = static_cast<objNetSyncCreateParams_s*>(gl::glMemAlloc(params->size));
    std::memmove(copy, buffer, params->size);
  } else {
    params->size = 0;
  }
  objNetSyncFreeBuffer(buffer);
  if (copy != nullptr) {
    copy->versionNumber = kNetSyncVersion2;
  }
  return copy;
}
DETIP_NATIVE(sub_822506D0, objNetSyncUnpackCreateParams);

}  // namespace detip::native::obj
