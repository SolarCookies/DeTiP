// obj_params, native: object parameters, the aid_objparams assets objects are built from.

#include <bit>
#include <cstring>

#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_pending.h"
#include "core/native.h"

namespace detip::native::obj {

namespace {

constexpr char kNullClassId[] = "objDefId_null";                          // 0x82121C1C
constexpr float kUpdateDelayDefault = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434: 0.05
constexpr float kUpdateForcedDefault = 5.0f;                              // 0x820E6E90

}  // namespace

// objParamsAssetOpenDuplicate(aid): a copy of the parameters asset aid in memory of its own, with aid as its own aid;
// the asset is closed again. Null when it cannot be opened. Retail quirk: a failed allocation still gets the aid
// written through it.
objParams_s* objParamsAssetOpenDuplicate(const uint8_t* aid) {
  const auto* asset = static_cast<const objParams_s*>(asset::assetManOpen_821D1CD0(aid));
  if (asset == nullptr) {
    return nullptr;
  }
  auto* copy = static_cast<objParams_s*>(gl::glMemAlloc(asset->size));
  if (copy != nullptr) {
    const uint32_t size = asset->size;
    if (size != 0 && copy != asset) {
      std::memcpy(copy, asset, size);
    }
  }
  if (copy->objParamsAid != aid) {
    std::memcpy(copy->objParamsAid, aid, kAidSize);
  }
  asset::assetManCloseData(asset);
  return copy;
}
DETIP_NATIVE(sub_82252108, objParamsAssetOpenDuplicate);

// objParamsInit(params): blank parameters: the null tag and class, no aid and no scene, no id parameters, and net
// sync on with no dirty flags, a 0.05 second update delay and a forced update every 5 seconds.
void objParamsInit(objParams_s* params) {
  params->size = static_cast<uint16_t>(sizeof(objParams_s));  // 184 on the guest
  libcmt::strncpy_s(params->tag, kObjParamsTextSize, objTagGetName(0), kObjParamsTextSize - 1);
  libcmt::strncpy_s(params->classId, kObjParamsTextSize, kNullClassId, kObjParamsTextSize - 1);
  params->scene = nullptr;
  std::memset(params->objParamsAid, 0, kAidSize);
  objParamsDisableIdParams(params);
  objNetSyncParams_s netSync;
  netSync.dirtyFlags = 0;
  netSync.properties = 1;
  netSync.doProperties = 1;
  netSync.updateDelayTimerDefault = kUpdateDelayDefault;
  netSync.updateForcedTimerDefault = kUpdateForcedDefault;
  params->netSyncParams = netSync;
}
DETIP_NATIVE(sub_822521E0, objParamsInit);

// objParamsDisableIdParams(params): the id parameters copied from a 16 byte local of which only useParams (0) is set.
// The original's other 12 bytes are whatever its stack held; nothing reads them while useParams is 0, and here they are
// cleared.
void objParamsDisableIdParams(objParams_s* params) {
  gameIdParams_s disabled{};
  disabled.useParams = 0;
  params->idParams = disabled;
}
DETIP_NATIVE(sub_822522B8, objParamsDisableIdParams);

}  // namespace detip::native::obj
