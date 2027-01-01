#pragma once

// entity_avatar_pinata_home, native (stage 2): a pinata home's structures (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home.cpp and its folder, which reach them by
// offset). A home is 4096 bytes on the guest (entityAvatarPinataHome_meGetSize, 82345DE8), its parameters 616 (the
// pinata avatar's): a pinata avatar, then the home's own part (entityAvatarPinataHomeInst_s, guest +0xEC0 on), found
// with HomeOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments, unknown_NN padding for what is not pinned yet; the names are the ones entityAvatarPinataHomeInst_Serialise
// saves the fields under. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_garden_types.h"
#include "ml/ml_types.h"

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a wait for the object of a game id (stage 1 game/game)

}  // namespace detip::native::game

namespace detip::native::fx {

struct fxNextGenEmitter_s;

}  // namespace detip::native::fx

namespace detip::native::entity {

// The home's beds, its locator emitters and the A* indices its vertex path holds.
inline constexpr uint32_t kHomeBeds = 5;
inline constexpr uint32_t kHomeLocatorEmitters = 2;
inline constexpr uint32_t kHomeVertexPathIndices = 10;

// The home's modes (entityAvatarPinataHomeInst_s.mode).
inline constexpr int32_t kHomeModeNone = 0;
inline constexpr int32_t kHomeModeClosed = 1;
inline constexpr int32_t kHomeModeOpening = 2;
inline constexpr int32_t kHomeModeOpen = 3;
inline constexpr int32_t kHomeModeInto = 4;
inline constexpr int32_t kHomeModeOutOf = 5;
inline constexpr int32_t kHomeModeClosing = 6;
inline constexpr int32_t kHomeModeStartProducing = 7;
inline constexpr int32_t kHomeModeMakeProduce = 8;
inline constexpr int32_t kHomeModeLaunchProduce = 9;

// The produce a home makes and launches ("_produce", 40 bytes, guest +0xFA4): its tag, the fly fx (its emitter and
// handle, not saved), where it flies, the produce in flight, whether it still rises, where it lands and whether it is
// made.
struct entityAvatarPinataHomeProduce_s {
  int32_t produceTag;                          // +0xFA4
  Ptr<fx::fxNextGenEmitter_s> flyFx;           // +0xFA8 not saved
  int32_t flyFxHandle;                         // +0xFAC -1 for none; not saved
  ml::mlVec flyPos;                            // +0xFB0
  Ptr<avatar::avatarInst_s> produceAvatar;     // +0xFBC
  uint32_t goingUp;                            // +0xFC0
  float groundYPos;                            // +0xFC4
  uint32_t madeProduce;                        // +0xFC8
};

// entityAvatarPinataHomeInst_s: the home's own fields, guest +0xEC0 to +0x1000.
struct entityAvatarPinataHomeInst_s {
  ds::dsLinkedListNode_s listNode;                           // +0xEC0
  ml::mlVec lastWp;                                          // +0xEC8
  ml::mlRot_s lastPyr;                                       // +0xED4
  float doorTimer;                                           // +0xEE0 counted down by the avatar's step
  int32_t mode;                                              // +0xEE4 kHomeMode*
  int32_t desiredMode;                                       // +0xEE8 the mode the door is asked into (the create message's "owner")
  uint32_t openInwards;                                      // +0xEEC (the mode message's produce flag)
  uint32_t desiredOpenInwards;                               // +0xEF0
  uint32_t openAfterEntering;                                // +0xEF4 a home of tag 576
  uint32_t matingRoomBusy;                                   // +0xEF8
  uint32_t eggPositionUsed;                                  // +0xEFC
  uint32_t hasOpenDoorEventPoint;                            // +0xF00
  int32_t locatorFx[kHomeLocatorEmitters];                   // +0xF04 fx handles, -1 for none; not saved
  int32_t emitterRestart;                                    // +0xF0C frames until the emitters start again; not saved
  Ptr<avatar::avatarInst_s> reservedBeds[kHomeBeds];         // +0xF10 who sleeps in each bed
  int32_t bedTags[kHomeBeds];                                // +0xF24 1 for a bed that cannot be used
  support::supportPinataEntrance_s entrance;                 // +0xF38
  ds::dsList2_s queue;                                       // +0xF54 supportPinataQueue_s: 8 byte entries, the avatar first
  int8_t matingUser;                                         // +0xF68 the session key of the mating user, -2 for none
  uint8_t unknown_F69[3];                                    // +0xF69
  Ptr<game::gameIdPatchupTask_s> bedPatchups[kHomeBeds];     // +0xF6C the wait for each resident a create named
  obj::gameIdComplete_s bedPatchupIds[kHomeBeds];            // +0xF80 the ids waited for
  uint8_t unknown_F9E[2];                                    // +0xF9E
  Ptr<game::gameIdPatchupTask_s> producePatchup;             // +0xFA0 the wait for the produce a mode message named
  entityAvatarPinataHomeProduce_s produce;                   // +0xFA4
  obj::gameIdComplete_s mateControllerId;                    // +0xFCC the mating scene controller
  uint8_t unknown_FD2[2];                                    // +0xFD2
  int32_t vertexPathAStarIndices[kHomeVertexPathIndices];    // +0xFD4 -1 for none (the create message's parts)
  uint32_t vertexPathAStarNumIndices;                        // +0xFFC
};

// A home's own part of an avatar.
inline entityAvatarPinataHomeInst_s* HomeOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataHomeInst_s>(avatar);
}

inline const entityAvatarPinataHomeInst_s* HomeOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataHomeInst_s>(avatar);
}

// The create params of a home's version 1 and live create messages: the pinata avatar's part (the guest's unpacked
// bytes, which have no native layout yet), then the home's (the live one adds its parts).
inline constexpr uint32_t kHomePinataAvatarParamsSize = 304;

struct entityAvatarPinataHomeDOV1CreateParams_s {
  uint8_t pinataavatar[kHomePinataAvatarParamsSize];  // +0x000
  int32_t mode;                                       // +0x130
  int32_t desiredMode;                                // +0x134
  obj::gameIdComplete_s residentIds[kHomeBeds];       // +0x138
};

struct entityAvatarPinataHomeCreateParams_s {
  uint8_t pinataavatar[kHomePinataAvatarParamsSize];  // +0x000
  int32_t mode;                                       // +0x130
  int32_t desiredMode;                                // +0x134
  obj::gameIdComplete_s residentIds[kHomeBeds];       // +0x138
  uint8_t unknown_156[2];                             // +0x156
  uint32_t partCount;                                 // +0x158
  int32_t parts[kHomeVertexPathIndices];              // +0x15C
};

static_assert(offsetof(entityAvatarPinataHomeDOV1CreateParams_s, residentIds) == 312 && offsetof(entityAvatarPinataHomeCreateParams_s, partCount) == 344);
static_assert(sizeof(entityAvatarPinataHomeCreateParams_s) == 388);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataHomeProduce_s) == 40);
static_assert(sizeof(entityAvatarPinataHomeInst_s) == 4096 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, doorTimer) == 3808 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, locatorFx) == 3844 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, reservedBeds) == 3856 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, bedTags) == 3876 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, entrance) == 3896 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, queue) == 3924 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, matingUser) == 3944 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, bedPatchups) == 3948 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, bedPatchupIds) == 3968 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, producePatchup) == 4000 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, produce) == 4004 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, mateControllerId) == 4044 - 0xEC0);
static_assert(offsetof(entityAvatarPinataHomeInst_s, vertexPathAStarIndices) == 4052 - 0xEC0 && offsetof(entityAvatarPinataHomeInst_s, vertexPathAStarNumIndices) == 4092 - 0xEC0);
#endif

}  // namespace detip::native::entity
