// avatar_params, native: an avatar's parameters, the part that sets them by code.

#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/obj/obj.h"

namespace detip::native::avatar {

namespace {

constexpr uint32_t kTagAvatar = 4;  // objTag_Avatar, the avatar's tag name in Me_tag2String (0x82BF00A0 +16)
constexpr const char* kClassIdFormat = "objDefId_%s";  // 0x82121C2C
constexpr uint16_t kNoJoint = 0xFFFF;

// The empty asset id (0x8210A230, eight zero bytes) copied over an aid, unless the aid is that one.
void ClearAid(uint8_t* aid) {
  static constexpr uint8_t kNullAid[kAidSize] = {};
  if (aid != kNullAid) {
    std::memcpy(aid, kNullAid, kAidSize);
  }
}

}  // namespace

// avatarParamsInit(params): an avatar's default parameters: named "objDefId_" and the avatar class, tagged as an
// avatar, its vectors cleared and scales 1, every asset id empty and the rest cleared. (The original's frame leaves its
// stack leftovers in params +0x94 to +0x9F through objParamsDisableIdParams; natively objParamsInit decides them.)
void avatarParamsInit(avatarParams_s* params) {
  obj::objParamsInit(&params->objParams);
  params->objParams.size = static_cast<uint16_t>(sizeof(avatarParams_s));  // 456 on the guest
  libcmt::strncpy_s(params->objParams.tag, obj::kObjParamsTextSize, obj::objTagGetName(kTagAvatar), obj::kObjParamsTextSize - 1);
  libcmt::sprintf_s(params->objParams.classId, obj::kObjParamsTextSize, kClassIdFormat, obj::objDefGetClassName(obj::kDefIdAvatar));
  params->position = {};
  params->rotation = {};
  params->scale = 1.0f;
  params->modelScale = 1.0f;
  ClearAid(params->animAid);
  ClearAid(params->modelAid);
  ClearAid(params->skeletonAid);
  ClearAid(params->calloutAid);
  ClearAid(params->animTableAid);
  ClearAid(params->animName);
  ClearAid(params->emitterAid);
  params->shadowType = 0;
  params->emitterJoint = kNoJoint;
  params->markerUniqueId = 0;
  params->markerChildId = 0;
  std::memset(params->expressions, 0, sizeof(params->expressions));
}
DETIP_NATIVE(sub_821EB3A0, avatarParamsInit);

// avatarParamsSetModelAid(params, aid): the parameters' model aid.
void avatarParamsSetModelAid(avatarParams_s* params, const uint8_t* aid) {
  uint8_t* copy = params->modelAid;
  if (copy != aid) {
    std::memcpy(copy, aid, kAidSize);
  }
}
DETIP_NATIVE(sub_821EB668, avatarParamsSetModelAid);

}  // namespace detip::native::avatar
