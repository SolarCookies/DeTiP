#pragma once

// entity strategy pincam, native (stage 2): the pinata camera's strategy (class 112, 232 bytes on the guest, its
// parameters 576), stage 1 game/entity/entity_strategy/entity_strategy_pincam.cpp and entity_strategy_pincam_tick.cpp.
// Offsets come from entityStrategyPincamInst_Serialise (824C1FA0) and the fields the camera messages and the camera
// goals name.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments
// and unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_strategy_types.h"
#include "game/obj/obj_types.h"
#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity {

// The pincam strategy's class id (objDefId_e).
inline constexpr int32_t kDefIdEntityStrategyPincam = 112;

// entityStrategyPincamInst_s: the camera's strategy (232 bytes on the guest): the actor strategy, then the settings
// the camera messages give and the pincam strategies (1014 to 1024) hand their camera goal.
struct entityStrategyPincamInst_s {
  actor::actorStrategyInst_s _strategy;    // +0x00 (its +0x6C holds the strategy asked for while not in a scene)
  Ptr<avatar::avatarInst_s> focalAvatar1;  // +0x80 the avatar the camera looks at; set, the pincam is kept
  uint32_t firstTick;                      // +0x84 cleared by every tick
  uint32_t setDestLastTick;                // +0x88
  uint32_t cameraFlag;                     // +0x8C not saved: the goals' damping or focus flag, from the messages
  Ptr<avatar::avatarInst_s> focalAvatar2;  // +0x90 the second avatar
  int32_t cameraShot;                      // +0x94 the shot (2 the two shot, 3 to 7 a turn from the subject's facing)
  int32_t focalPosition;                   // +0x98 the shot's subject: 0 the first avatar, 1 the second
  float headBodyBlend;                     // +0x9C
  float timePeriod;                        // +0xA0
  float distanceScale;                     // +0xA4
  ml::mlV2_s topLeftBound;                 // +0xA8
  ml::mlV2_s bottomRightBound;             // +0xB0
  uint32_t adjustHeight;                   // +0xB8
  float blendTimer;                        // +0xBC also the distance of the couch and focal actor cams
  float staticPosition[6];                 // +0xC0 not saved: the static position cam's six floats
  ml::mlVec framePoint;                    // +0xD8 not saved: the frame avatar cam's point
  uint8_t unknown_E4[4];                   // +0xE4
};

// The camera reset a scene insert applies (the guest's 0x83D1B97C, read by entityStrategyPincam_meInstMessage): a
// position, a rotation, whether to apply it, and two words sceneMainPinataReset sets to 3 and 5. The same layout as
// scene_pinata_pending.h's stand in, which cannot be included beside the actor pending headers yet; one of the two
// goes when they meet.
struct entityPincamCameraReset_s {
  float position[3];
  float rotation[3];
  int32_t apply;
  int32_t unknown_1C;
  int32_t unknown_20;
};

// The camera messages (objMsgId_e, retail) the pincam strategy takes, laid out as their senders build them: each sets
// the pincam's settings and starts the pincam strategy named beside it.
inline constexpr uint32_t kMsgPincamIgnoredA = 50;
inline constexpr uint32_t kMsgPincamIgnoredB = 51;
inline constexpr uint32_t kMsgPincamSceneInsert = 163;
inline constexpr uint32_t kMsgPincamFollow = 231;       // 1018
inline constexpr uint32_t kMsgPincamBlurred = 232;      // 1021, with a screen blur
inline constexpr uint32_t kMsgPincamShot = 233;         // 1016
inline constexpr uint32_t kMsgPincamFrameTwo = 234;     // 1024
inline constexpr uint32_t kMsgPincamFrame = 235;        // 1015
inline constexpr uint32_t kMsgPincamHeightA = 236;      // 1023
inline constexpr uint32_t kMsgPincamHeightB = 237;      // 1014
inline constexpr uint32_t kMsgPincamBlendTo = 239;      // 1017
inline constexpr uint32_t kMsgPincamShotFloats = 240;   // 1022
inline constexpr uint32_t kMsgPincamLookAt = 241;       // 1020

// 231: the avatar, the camera flag and the blend timer.
struct entityStrategyPincamMsgFollow_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t flag;                     // +8
  float blendTimer;                  // +12
};

// 232: the avatar.
struct entityStrategyPincamMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// 233: the avatar, the second avatar, the shot and its subject, then the head body blend, time period and distance
// scale.
struct entityStrategyPincamMsgShot_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;   // +4
  Ptr<avatar::avatarInst_s> avatar2;  // +8
  int32_t shot;                       // +12
  int32_t focalPosition;              // +16
  float headBodyBlend;                // +20
  float timePeriod;                   // +24
  float distanceScale;                // +28
};

// 234: the two avatars and the bounds.
struct entityStrategyPincamMsgFrameTwo_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;   // +4
  Ptr<avatar::avatarInst_s> avatar2;  // +8
  ml::mlV2_s topLeftBound;            // +12
  ml::mlV2_s bottomRightBound;        // +20
};

// 235: the avatar and the bounds.
struct entityStrategyPincamMsgFrame_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  ml::mlV2_s topLeftBound;           // +8
  ml::mlV2_s bottomRightBound;       // +16
};

// 236 and 237: the avatar and whether the height is adjusted.
struct entityStrategyPincamMsgHeight_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t adjustHeight;             // +8
};

// 239: the two avatars and the blend timer.
struct entityStrategyPincamMsgBlendTo_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;   // +4
  Ptr<avatar::avatarInst_s> avatar2;  // +8
  float blendTimer;                   // +12
};

// 240: the static position cam's six floats and the camera flag.
struct entityStrategyPincamMsgShotFloats_s {
  obj::objMsg_s header;
  float staticPosition[6];  // +4
  uint32_t flag;            // +28
};

// 241: the avatar, the point looked at and the camera flag.
struct entityStrategyPincamMsgLookAt_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  ml::mlVec point;                   // +8
  uint32_t flag;                     // +20
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStrategyPincamMsgShot_s) == 32 && sizeof(entityStrategyPincamMsgShotFloats_s) == 32 && sizeof(entityStrategyPincamMsgLookAt_s) == 24);
static_assert(sizeof(entityStrategyPincamInst_s) == 232 && offsetof(entityStrategyPincamInst_s, focalAvatar1) == 0x80);
static_assert(offsetof(entityStrategyPincamInst_s, topLeftBound) == 0xA8 && offsetof(entityStrategyPincamInst_s, staticPosition) == 0xC0 && offsetof(entityStrategyPincamInst_s, framePoint) == 0xD8);
#endif

}  // namespace detip::native::entity
