// obj_netsync_createnoid, native: the create message for an object without a game id.

#include <cstring>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::obj {

namespace {

constexpr uint32_t kPropertyNoId = 1;

}  // namespace

// objNetSyncUnpackCreateNoIdParams(data, pos, properties, dest): an id less create message's parameters read from data
// at *pos into dest (new memory without one). A class without a params size gives null (the original still writes its
// version field, at guest address 8; natively nothing is written).
objNetSyncCreateParams_s* objNetSyncUnpackCreateNoIdParams(const uint8_t* data, uint32_t* pos, uint32_t properties, objNetSyncCreateParams_s* dest) {
  uint8_t* buffer = objNetSyncGetBuffer();
  objNetSyncCreateParams_s* params = Params(buffer);
  params->properties = properties | kPropertyNoId;
  uint32_t size = 0;
  const uint32_t consumed = net::netPackCommonObjWithSizeAndObjDefIdNoIdFrom(data, &params->gameId, &size, &params->defId, *pos, 1);
  *pos += consumed;
  objNetSyncCallGenericUnpack(kSetCreate, nullptr, params->defId, params, data, pos);
  const objNetSyncGetParamsSizeFunc sizeFn = ParamsSizeFn(buffer, kSetCreate);
  objNetSyncCreateParams_s* copy = nullptr;
  if (sizeFn != nullptr) {
    const uint32_t paramsSize = sizeFn(params);
    params->size = paramsSize;
    if (dest != nullptr) {
      copy = dest;
      std::memmove(copy, buffer, paramsSize);
    } else {
      copy = static_cast<objNetSyncCreateParams_s*>(gl::glMemAlloc(params->size));
      std::memmove(copy, buffer, params->size);
    }
  } else {
    params->size = 0;
  }
  objNetSyncFreeBuffer(buffer);
  if (copy != nullptr) {
    copy->versionNumber = kNetSyncVersion2;
  }
  return copy;
}
DETIP_NATIVE(sub_82250800, objNetSyncUnpackCreateNoIdParams);

}  // namespace detip::native::obj
