#pragma once

// obj net sync, native: what the net sync message files share: the pattern each "unpack params" function inlines (a
// shared buffer, the message header, every class's part, then a copy of the parameters at their full size), and the
// message functions they call one another through.

#include <cstdint>
#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"

namespace detip::native::obj {

// The parameters every message unpacks into, at the start of the shared buffer.
inline objNetSyncCreateParams_s* Params(uint8_t* buffer) {
  return reinterpret_cast<objNetSyncCreateParams_s*>(buffer);
}

// The end of every "unpack params" function: the class's params size, a copy of the parameters there (or in new
// memory without a destination), the buffer freed, and the copy marked version 2. Returns the copy.
inline objNetSyncCreateParams_s* FinishParams(uint8_t* buffer, uint32_t size, objNetSyncCreateParams_s* dest) {
  Params(buffer)->size = size;
  if (dest == nullptr) {
    dest = static_cast<objNetSyncCreateParams_s*>(gl::glMemAlloc(size));
  }
  std::memmove(dest, buffer, Params(buffer)->size);
  objNetSyncFreeBuffer(buffer);
  dest->versionNumber = kNetSyncVersion2;
  return dest;
}

// The class's getParamsSize of a function set, by its parameters' class.
inline objNetSyncGetParamsSizeFunc ParamsSizeFn(uint8_t* buffer, uint32_t set) {
  return objDefGetFuncPtr(static_cast<int32_t>(Params(buffer)->defId))->netsync[set].netSyncGetGenericParamsSize;
}

// The message functions of obj_netsync/ (stage 1 game/obj/obj_netsync/).
objInst_s* objNetSyncUnpackCreate(const uint8_t* data, uint32_t* pos, uint32_t properties);
objNetSyncCreateParams_s* objNetSyncUnpackCreateParams(const uint8_t* data, uint32_t* pos, uint32_t properties);
objNetSyncCreateParams_s* objNetSyncUnpackCreateNoIdParams(const uint8_t* data, uint32_t* pos, uint32_t properties, objNetSyncCreateParams_s* dest);
objInst_s* objNetSyncUnpackDestroy(const uint8_t* data, uint32_t* pos);
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateMASTERParams(const uint8_t* data, uint32_t* pos);
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateSLAVEParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateSLAVENoIdParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);
uint32_t objNetSyncPackDOV2Create(objInst_s* inst, uint8_t* buffer, uint32_t* pos);
objNetSyncCreateParams_s* objNetSyncUnpackDOV2CreateParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);
objNetSyncCreateParams_s* objNetSyncUnpackDOV2CreateNoIdParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);
void objNetSyncPackUpdate(objInst_s* inst, uint8_t* buffer, uint32_t* pos, int32_t compress);

}  // namespace detip::native::obj
