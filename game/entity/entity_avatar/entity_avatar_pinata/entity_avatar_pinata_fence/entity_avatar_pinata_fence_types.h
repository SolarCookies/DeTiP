#pragma once

// entity_avatar_pinata_fence, native (stage 2): fences and gates (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence.cpp and its entity_avatar_pinata_fence
// folder). A fence is 3856 bytes on the guest (entityAvatarPinataFence_meGetSize, 82338FB8), its parameters 616: a
// pinata avatar, then the fence's own part (guest +0xEC0 on), found with FenceOf. The fence has no parameters of its
// own.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments;
// the names are the ones entityAvatarPinataFenceInst_Serialise saves the fields under. The sizes and offsets are checked
// against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "ml/ml_types.h"

namespace detip::native::astar {

struct aStarNodeList_s;

}  // namespace detip::native::astar

namespace detip::native::entity {

// The fence's hit record ("hit", node type 19, 8 bytes): a timer and a count.
struct entityAvatarPinataFenceHit_s {
  float timer;
  int32_t count;
};

// entityAvatarPinataFenceInst_s: the fence's own fields, guest +0xEC0 to +0xF10.
struct entityAvatarPinataFenceInst_s {
  int32_t key;                                  // +0xEC0
  int32_t mode;                                 // +0xEC4 a gate's mode (kFenceMode*); a plain fence stays closed
  uint32_t isNearlyClosed;                      // +0xEC8 cleared by every mode change
  uint32_t inAStarAxis;                         // +0xECC the axis the gate swings on (meGetGateAxis)
  ml::mlVec inAStarWp;                          // +0xED0 where the gate stands (meGetGateWp)
  uint32_t present[2];                          // +0xEDC the posts' model switches 19 and 20 are off while set
  uint32_t panelsDirty;                         // +0xEE4 set by a mode change: the tick adjusts the posts and panels
  uint32_t moved;                               // +0xEE8 set when moved or turned: the tick updates its posts
  int32_t pickedUp;                             // +0xEEC how many hold it
  uint32_t gateHasPost;                         // +0xEF0 a gate stands between posts
  Ptr<avatar::avatarInst_s> otherGate;          // +0xEF4 the other half of a double gate, pointing back (not saved)
  Ptr<astar::aStarNodeList_s> hingeNodeList4;   // +0xEF8 the gate's path finder lists on its two sides
  Ptr<astar::aStarNodeList_s> hingeNodeList6;   // +0xEFC
  int32_t avatarCalloutId;                      // +0xF00
  uint32_t hitsDisabled;                        // +0xF04 the surface mask is kept in the deflect's backup while set
  entityAvatarPinataFenceHit_s hit;             // +0xF08
};

// The gate's modes (entityAvatarPinataFenceInst_s.mode).
inline constexpr int32_t kFenceModeClosed = 1;
inline constexpr int32_t kFenceModeOpeningOut = 2;
inline constexpr int32_t kFenceModeOpenOut = 3;
inline constexpr int32_t kFenceModeClosingOut = 4;
inline constexpr int32_t kFenceModeOpeningIn = 5;
inline constexpr int32_t kFenceModeOpenIn = 6;
inline constexpr int32_t kFenceModeClosingIn = 7;

// A gate's collision data (meGateCollisionDataInit; a frame local of 36 bytes on the guest): the gate, its axis, its
// variant, the panels where it stands, the point 8 behind it and the path finder nodes next to its panel.
struct entityAvatarPinataFenceGateData_s {
  Ptr<avatar::avatarInst_s> inst;  // +0x00
  uint32_t axis;                   // +0x04
  uint32_t variant;                // +0x08
  uint8_t panels;                  // +0x0C
  uint8_t unknown_0D[3];           // +0x0D
  ml::mlVec front;                 // +0x10
  int32_t nodes[2];                // +0x1C
};

// A swing direction (meSwingDirDataInit; a frame local of 16 bytes on the guest): the direction, the panels there,
// the posts there and whether the swing is blocked.
struct entityAvatarPinataFenceSwingData_s {
  uint32_t dir;          // +0x00
  uint8_t panels;        // +0x04
  uint8_t unknown_05[3]; // +0x05
  uint32_t posts;        // +0x08
  uint32_t blocked;      // +0x0C
};

// A fence's own part of an avatar.
inline entityAvatarPinataFenceInst_s* FenceOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFenceInst_s>(avatar);
}

inline const entityAvatarPinataFenceInst_s* FenceOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFenceInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataFenceInst_s) == 3856 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFenceInst_s, inAStarWp) == 3792 - 0xEC0 && offsetof(entityAvatarPinataFenceInst_s, present) == 3804 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFenceInst_s, otherGate) == 3828 - 0xEC0 && offsetof(entityAvatarPinataFenceInst_s, avatarCalloutId) == 3840 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFenceInst_s, hit) == 3848 - 0xEC0);
static_assert(sizeof(entityAvatarPinataFenceGateData_s) == 36 && offsetof(entityAvatarPinataFenceGateData_s, nodes) == 28);
static_assert(sizeof(entityAvatarPinataFenceSwingData_s) == 16);
#endif

}  // namespace detip::native::entity
