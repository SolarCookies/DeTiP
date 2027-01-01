// xenontv_digitalobjects, native: an object's state packed for XTS as a digital object: a header with the user and the
// time, then the object's net sync create data.

#include <string>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/xenontv/xenontv.h"
#include "game/xenontv/xenontv_pending.h"
#include "platform/platform_online.h"

namespace detip::native::xenontv {

namespace {

constexpr uint32_t kNetSyncKindCreate = 5;
constexpr uint32_t kHeaderTag = 35;
constexpr uint32_t kHeaderVersion = 3;
constexpr uint32_t kPackBits = 320;  // the header's bits, where the pack starts

}  // namespace

// xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(user, inst, unused, sizeOut, kind): a new buffer (glMemAlloc, its
// size in *sizeOut) with the header (35, the user's XUID, the system time, kind, 3) and the object's create data. The
// guest also asks for the user's name (17 characters), which it does not use.
uint8_t* xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(uint32_t user, obj::objInst_s* inst, [[maybe_unused]] uint32_t unused, uint32_t* sizeOut, uint32_t kind) {
  uint32_t bits = 0;
  obj::objNetSyncGetUpdateSize(kNetSyncKindCreate, inst, inst->defId, &bits);
  const uint32_t headerBits = net::netPackCommonGetWorkspace()->doWithSizeAndObjDefIdAndParamsAidMaster.sizeInBits;
  const uint32_t size = ((headerBits + bits + 7) >> 3) + sizeof(xenontvDigitalObjectHeader_s);
  *sizeOut = size;
  uint8_t* const buffer = static_cast<uint8_t*>(gl::glMemAlloc(size));
  const uint64_t id = platform::online::GetXuid(user);
  const std::string name = platform::online::GetGamertag(user);
  xenontvDigitalObjectHeader_s* const header = reinterpret_cast<xenontvDigitalObjectHeader_s*>(buffer);
  header->kind = kind;
  header->tag = kHeaderTag;
  header->version = kHeaderVersion;
  header->xuid = id;
  platform::SystemTimeGet(reinterpret_cast<platform::SystemTime_s*>(header->systemTime));
  uint32_t pack = kPackBits;
  obj::objNetSyncPackDOV2Create(inst, buffer, &pack);
  return buffer;
}
DETIP_NATIVE(sub_822A8688, xenontvDigitalObjectsWriteDataRetrieveBufferFromObj);

}  // namespace detip::native::xenontv
