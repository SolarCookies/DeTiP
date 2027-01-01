#pragma once

// entity scenecontrol pinata helper characters, native: the messages the helper characters' scene controllers answer
// (their payloads after the id, by the offsets the original reads) and the records they read from other modules'
// data.

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/obj/obj_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

// The bytes of a helper's line name (an aid's text).
inline constexpr uint32_t kHelperNameBytes = 128;

// A helper's line name: an asset id's text, saved through assetIdText_Serialise.
struct entityScenePinataHelperAidText_s {
  char text[kHelperNameBytes];
};

// A helper's bundles' load unit, which the guest holds in place in its 472 bytes. The native unit is smaller in 32 bit
// pointer mode, so the guest's room is kept around it (as pinataactorLoadUnit_u does).
inline constexpr uint32_t kHelperGuestLoadUnitSize = 472;

union entityScenePinataHelperLoadUnit_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kHelperGuestLoadUnitSize];
};

// The messages, by id (objMsg_e, retail numbering).
inline constexpr uint32_t kHelperMsgCallCancelled = 128;  // a user's call cancelled
inline constexpr uint32_t kHelperMsgAvatarRemoved = 160;  // an avatar gone from the scene
inline constexpr uint32_t kHelperMsgSceneBegin = 163;
inline constexpr uint32_t kHelperMsgSceneEnd = 167;
inline constexpr uint32_t kHelperMsgServiceToggle = 173;  // the helper's service freed or taken
inline constexpr uint32_t kHelperMsgStackPromotion = 182;
inline constexpr uint32_t kHelperMsgArrived = 253;  // an avatar handed over to its controller
inline constexpr uint32_t kHelperMsgAvatarGone = 316;
inline constexpr uint32_t kHelperMsgAvatarGoneToo = 317;
inline constexpr uint32_t kHelperMsgShopCall = 681;  // a helper called from the shop

// A message carrying an avatar (160, 253, 316, 317, 600, 601, 678, 680).
struct entityScenePinataHelperMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// A user's call cancelled (128): the user's session key and whether the call stays.
struct entityScenePinataHelperMsgCallCancelled_s {
  obj::objMsg_s header;
  uint8_t key;    // +4
  uint8_t stays;  // +5
  uint8_t unknown_06[2];
};

// A helper called from the shop (681): the service, the caller's session key, and the answer (1 when the helper
// comes).
struct entityScenePinataHelperMsgShopCall_s {
  obj::objMsg_s header;
  int32_t service;  // +4
  uint8_t key;      // +8
  uint8_t unknown_09[3];
  uint32_t coming;  // +12
};

static_assert(sizeof(entityScenePinataHelperMsgCallCancelled_s) == 8);
static_assert(offsetof(entityScenePinataHelperMsgShopCall_s, key) == 8 && offsetof(entityScenePinataHelperMsgShopCall_s, coming) == 12);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityScenePinataHelperMsgAvatar_s) == 8);
#endif

}  // namespace detip::native::entity::scenecontrol
