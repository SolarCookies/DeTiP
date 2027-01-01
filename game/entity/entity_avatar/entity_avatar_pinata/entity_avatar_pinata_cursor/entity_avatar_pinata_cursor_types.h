#pragma once

// entity_avatar_pinata_cursor, native (stage 2): the player's cursor as a pinata avatar: what it targets and picks up,
// its ring of eight wedges, its effects, its projected texture and the state it hands the render thread (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor.cpp). A cursor avatar is 4272 bytes on the
// guest, its parameters 616 (entityAvatarPinataCursor_meGetSize, 8232FA50): a pinata avatar, then its own part
// (entityAvatarPinataCursorInst_s, guest +0xEC0 on), found with CursorAvatarOf. It is not the game/cursor module's
// cursor (cursor::cursorInst_s), which it belongs to (its player).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::fx {

struct fxNextGenEmitter_s;

}  // namespace detip::native::fx

namespace detip::native::entity {

// One look of a wedge (12 bytes, saved as a structure of its own): its colour, alpha and height.
struct entityAvatarPinataCursorWedgeLook_s {
  ml::mlColour_s colour;  // +0x00 packed
  float alpha;            // +0x04
  float height;           // +0x08
};

// A wedge of the cursor's ring (40 bytes, entityAvatarPinataCursorWedge_Serialise): where it stands, its turn (the
// cookie cutter's angle), and its current and target looks.
struct entityAvatarPinataCursorWedge_s {
  ml::mlVec pos;                                // +0x00
  float turn;                                   // +0x0C
  entityAvatarPinataCursorWedgeLook_s current;  // +0x10
  entityAvatarPinataCursorWedgeLook_s target;   // +0x1C
};

inline constexpr uint32_t kCursorWedges = 8;

// The groups of fields the cursor saves as structures of their own (their names from its _Serialise).
struct entityAvatarPinataCursorTarget_s {
  Ptr<avatar::avatarInst_s> inst;  // the target
  uint32_t owner;                  // its kind; nonzero plays the target sound
};

struct entityAvatarPinataCursorSize_s {
  float current;      // the ring's size
  float target;       // the size it wants
  float defaultSize;
  float rate;         // the share of the gap it closes each tick
  uint32_t smartSize; // it sizes itself to its target
};

struct entityAvatarPinataCursorScale_s {
  ml::mlVec defaultModel;  // the model's scale at full size
  ml::mlVec current;
};

struct entityAvatarPinataCursorHeight_s {
  float defaultHeight;  // the wedges' height step
  float rate;
};

struct entityAvatarPinataCursorRot_s {
  float yaw;         // the ring's spin
  float rate;
  float delta;
  float multiplier;
};

struct entityAvatarPinataCursorFx_s {
  int32_t handle;                         // the effect's slot handle, -1 for none; not kept by a load
  Ptr<fx::fxNextGenEmitter_s> emitter;
  float yaw;                              // its turn round the ring
  float delta;
};

struct entityAvatarPinataCursorAlpha_s {
  uint32_t forceMax;  // the wedges take the target alpha as if there were a target
  float delta;        // what every wedge's alpha is kept at
  float min;
  float max;          // the alpha with a target
  float blendRate;
};

// entityAvatarPinataCursorInst_s: the cursor's own fields, guest +0xEC0 to +0x10B0.
struct entityAvatarPinataCursorInst_s {
  int32_t mode;                                              // +0xEC0 "type", from its stats
  Ptr<cursor::cursorInst_s> player;                          // +0xEC4 the player's cursor it belongs to
  Ptr<cursor::cursorProjectedTexture_s> texture;             // +0xEC8 its projected texture
  Ptr<cursor::cursorSurfaceMonitor_s> surfaceMonitor;        // +0xECC
  uint32_t active;                                           // +0xED0 the surface monitor is told of moves
  uint32_t spin;                                             // +0xED4 the ring spins
  uint32_t sizeToDefault;                                    // +0xED8 the ring eases to its default size
  uint32_t lightOn;                                          // +0xEDC the effect light grows while set
  ml::mlColour_s drawColour;                                 // +0xEE0 the colour both models draw in
  Ptr<model::modelInst_s> modelSource;                       // +0xEE4 the avatar's own model
  Ptr<model::modelInst_s> model;                             // +0xEE8 the wedge model of its stats
  entityAvatarPinataCursorWedge_s wedges[kCursorWedges];     // +0xEEC handed to the render thread
  entityAvatarPinataCursorTarget_s target;                   // +0x102C
  entityAvatarPinataCursorSize_s size;                       // +0x1034
  entityAvatarPinataCursorScale_s scale;                     // +0x1048
  entityAvatarPinataCursorHeight_s height;                   // +0x1060
  entityAvatarPinataCursorRot_s rot;                         // +0x1068
  entityAvatarPinataCursorFx_s fx;                           // +0x1078
  entityAvatarPinataCursorAlpha_s alpha;                     // +0x1088
  int32_t lightId;                                           // +0x109C the point light, below 0 for none
  float lightScale;                                          // +0x10A0
  float bumpLowest;                                          // +0x10A4
  float bumpHighest;                                         // +0x10A8
  uint8_t user;                                              // +0x10AC the player's session key, its garden cursor's
  uint8_t unknown_10AD[3];                                   // +0x10AD
};

// The cursor's thread state (452 bytes on the guest): the avatar's, its wedges, and the wedges' height step and the
// ring's spin.
struct entityAvatarPinataCursorThreadState_s {
  avatar::avatarThreadState_s avatar;                     // +0x000
  entityAvatarPinataCursorWedge_s wedges[kCursorWedges];  // +0x07C
  float wedgeHeightStep;                                  // +0x1BC
  float spin;                                             // +0x1C0
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataCursorWedge_s) == 40 && sizeof(entityAvatarPinataCursorThreadState_s) == 452);
static_assert(sizeof(entityAvatarPinataCursorInst_s) == 4272 - 0xEC0 && offsetof(entityAvatarPinataCursorInst_s, wedges) == 3820 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCursorInst_s, target) == 4140 - 0xEC0 && offsetof(entityAvatarPinataCursorInst_s, scale) == 4168 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCursorInst_s, fx) == 4216 - 0xEC0 && offsetof(entityAvatarPinataCursorInst_s, lightId) == 4252 - 0xEC0 && offsetof(entityAvatarPinataCursorInst_s, user) == 4268 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCursorThreadState_s, wedges) == 124 && offsetof(entityAvatarPinataCursorThreadState_s, wedgeHeightStep) == 444);
#endif

// The cursor's own part of an avatar.
inline entityAvatarPinataCursorInst_s* CursorAvatarOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataCursorInst_s>(avatar);
}

inline const entityAvatarPinataCursorInst_s* CursorAvatarOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataCursorInst_s>(avatar);
}

// The cursor's stats (its juice's stats unit's data), null without a unit.
inline const stats::statsAvatarCursor_s* CursorStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarCursor_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
