// obj_netsync_docreatenoid, native: the version 1 create message to the slaves for a digital object without a game id.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::obj {

// objNetSyncUnpackDOV1CreateSLAVENoIdParams(data, pos, dest): an id less slave create message's parameters read from
// data at *pos into dest (new memory without one).
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateSLAVENoIdParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest) {
  uint8_t* buffer = objNetSyncGetBuffer();
  objNetSyncCreateParams_s* params = Params(buffer);
  uint32_t size = 0;
  const uint32_t consumed = net::netPackCommonDoWithSizeAndObjDefIdNoIdFrom(data, &params->gameId, &size, &params->defId, *pos, 1);
  *pos += consumed;
  objNetSyncCallGenericUnpack(kSetDOV1CreateSlave, nullptr, params->defId, params, data, pos);
  const uint32_t paramsSize = ParamsSizeFn(buffer, kSetDOV1CreateSlave)(params);
  return FinishParams(buffer, paramsSize, dest);
}
DETIP_NATIVE(sub_82250CC8, objNetSyncUnpackDOV1CreateSLAVENoIdParams);

}  // namespace detip::native::obj
