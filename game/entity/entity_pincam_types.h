#pragma once

// entity pincam, native (stage 2): the pinata camera's body (class 67, 1752 bytes on the guest) and mind (class 72,
// 296 bytes), stage 1 game/entity/entity_body/entity_body_pincam.cpp and entity_mind/entity_mind_pincam.cpp. Offsets
// come from entityBodyPincamInst_Serialise and entityMindPincamInst_Serialise and the fields the pincam files name.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments (from the start of the body or mind) and unknown_NN padding for what is not pinned yet.
//
// The camera's tuning tables (the guest's writable data at 0x82BD4764, 0x82BD4894 and 0x82BF7BF8) are native statics
// holding the retail values, reached through the accessors at the end.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_mind_types.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorCamera_s;  // a cursor's camera (stage 1 game/cursor/cursor_camera.cpp): its avatar at +0, its cursor at +4

}  // namespace detip::native::cursor

namespace detip::native::entity {

// lineOfSightEntry_s: an avatar between the camera and its target (lineOfSightEntry_Serialise; 16 bytes), the blocks
// of the pincam body's line of sight list.
struct lineOfSightEntry_s {
  Ptr<avatar::avatarInst_s> avatar;
  float alpha;       // 255 fully shown
  uint32_t touched;  // a test faded it this pass
  int32_t wait;      // +0x0C not saved: the passes it waits untouched before it fades back in (8 when seen)
};

// The camera's wobble (saved as a sub structure; 28 bytes). The hit resolution keeps the last push in lastDot.
struct entityBodyPincamWobble_s {
  ml::mlVec old;
  ml::mlVec target;
  float lastDot;
};

// The avatars that block the camera's line of sight (saved as a sub structure; 28 bytes).
struct entityBodyPincamLineOfSight_s {
  uint32_t unknown_678;              // +0x678 not saved; 1 from the constructor
  ds::dsList2_s list;                // +0x67C lineOfSightEntry_s blocks
  Ptr<avatar::avatarInst_s> target;  // +0x690 the avatar the camera looks at, which the tests leave out
};

// The line of sight's point counters: which of the target's four points the next test aims at, one for a pincam
// without a cursor of its own and one for one with.
inline constexpr uint32_t kPincamPointCounters = 2;

// entityBodyPincamInst_s: the pincam body (1752 bytes on the guest; entityBodyPincam meGetSize). The camera's limits
// and wanted values after the line of sight (+0x694 on) are not saved; the constructor sets them.
struct entityBodyPincamInst_s {
  pinataactor::pinataactorBodyInst_s pinataBody;  // +0x000 (1480 bytes)
  Ptr<cursor::cursorCamera_s> parent;             // +0x5C8 the cursor camera this is the camera of
  uint32_t connected;                             // +0x5CC the camera manager views virtualCamera
  cam::camVirt_s virtualCamera;                   // +0x5D0 "Barry the WonderCam"
  float roll;                                     // +0x648
  uint32_t hitSomething;                          // +0x64C the hit resolution pushed the camera
  uint32_t snapToWanted;                          // +0x650 the hit resolution puts the camera at its wanted position at once
  uint32_t blending;                              // +0x654 a camera goal is still blending in
  float settleTolerance;                          // +0x658 how near a blend has to come (0.01)
  entityBodyPincamWobble_s wobble;                // +0x65C
  entityBodyPincamLineOfSight_s lineOfSight;      // +0x678
  int32_t pointCounters[kPincamPointCounters];    // +0x694
  float heightRange;                              // +0x69C how far the look at rises over the distance range
  float wantedDistance;                           // +0x6A0
  float wantedPitch;                              // +0x6A4 degrees
  float wantedYaw;                                // +0x6A8 degrees
  float tendScale;                                // +0x6AC the step's scale when the values tend
  uint8_t unknown_6B0[4];                         // +0x6B0
  float lowestPitch;                              // +0x6B4
  uint32_t keepPitch;                             // +0x6B8
  float minDistance;                              // +0x6BC
  float maxDistance;                              // +0x6C0
  float minPitch;                                 // +0x6C4
  float maxPitch;                                 // +0x6C8
  float minYaw;                                   // +0x6CC
  float maxYaw;                                   // +0x6D0
  float tendRate;                                 // +0x6D4 the most a value moves in one step
};

// entityBodyPincamParams_s: what a pincam body is made from (648 bytes on the guest): the pinata actor body's
// parameters and the pincam's own, not pinned yet.
struct entityBodyPincamParams_s {
  pinataactor::pinataactorBodyParams_s pinataBody;  // +0x000 (632 bytes)
  uint8_t unknown_278[16];                          // +0x278
};

// The pincam mind's banjo cam (saved as a sub structure; 32 bytes).
struct entityMindPincamBanjoCam_s {
  Ptr<avatar::avatarInst_s> oldFocalActor;  // +0x108 the avatar it watched
  ml::mlVec blendPos;                       // +0x10C
  float blendTimer;                         // +0x118
  ml::mlVec oldLookAtPos;                   // +0x11C the look at the camera goals keep
};

// entityMindPincamInst_s: the pincam mind (296 bytes on the guest; entityMindPincam meGetSize).
struct entityMindPincamInst_s {
  actor::actorMindInst_s mind;           // +0x000 (264 bytes)
  entityMindPincamBanjoCam_s banjoCam;   // +0x108
};

// The camera table (0x82BD4764, writable data): the fight camera's two side on pitches, the over the shoulder shot's
// yaw offset (degrees), distance past the cylinder and height over it, and the ends of the fight camera's four shots
// (seconds).
inline constexpr uint32_t kPincamFightShots = 4;

struct entityPincamCameraTuning_s {
  float unknown_00;                         // 30
  float sideOnPitchLate;                    // -45: the second side on shot
  float sideOnPitchEarly;                   // -5: the first
  float overShoulderYawOffset;              // -45
  float overShoulderDistance;               // 10
  float overShoulderHeight;                 // 5
  float fightShotEnds[kPincamFightShots];  // 5, 10, 15, 20
};

// The line of sight's tuning (0x82BD4894, writable data): the lowest alpha a fade reaches, the alpha a blocking
// avatar's sphere fades from, and the most an alpha moves in one pass.
struct entityPincamLineOfSightTuning_s {
  float minAlpha;         // 150
  float minBlockedAlpha;  // 80
  float maxAlphaDelta;    // 10
};

// The couch camera's tunables (0x82BF7BF8, writable data): the share of the safe height two players have to fit in,
// the highest pitch (also the pitch a pincam body starts with) and the one player pitch.
struct entityPincamCouchTuning_s {
  float fitHeight;     // 0.85
  float highestPitch;  // -10
  float soloPitch;     // -25
};

// The tables, native statics with the retail values (entity_mind_pincam_goal_avatarcam.cpp holds the camera and couch
// tables, entity_body_pincam.cpp the line of sight's).
entityPincamCameraTuning_s* entityPincamGetCameraTuning();
entityPincamCouchTuning_s* entityPincamGetCouchTuning();
entityPincamLineOfSightTuning_s* entityPincamGetLineOfSightTuning();

// A body or mind as the pincam's.
inline entityBodyPincamInst_s* EntityPincamBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entityBodyPincamInst_s*>(body);
}

inline entityMindPincamInst_s* EntityPincamMindOf(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entityMindPincamInst_s*>(mind);
}

static_assert(sizeof(entityBodyPincamWobble_s) == 28 && sizeof(entityPincamCameraTuning_s) == 40 && sizeof(entityPincamLineOfSightTuning_s) == 12);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(lineOfSightEntry_s) == 16 && sizeof(entityBodyPincamLineOfSight_s) == 28 && sizeof(entityMindPincamBanjoCam_s) == 32);
static_assert(sizeof(entityBodyPincamInst_s) == 1752 && offsetof(entityBodyPincamInst_s, virtualCamera) == 0x5D0 && offsetof(entityBodyPincamInst_s, roll) == 0x648);
static_assert(offsetof(entityBodyPincamInst_s, wobble) == 0x65C && offsetof(entityBodyPincamInst_s, lineOfSight) == 0x678 && offsetof(entityBodyPincamInst_s, wantedYaw) == 0x6A8);
static_assert(offsetof(entityBodyPincamInst_s, snapToWanted) == 0x650 && offsetof(entityBodyPincamInst_s, pointCounters) == 0x694 && offsetof(entityBodyPincamInst_s, heightRange) == 0x69C);
static_assert(offsetof(entityBodyPincamInst_s, lowestPitch) == 0x6B4 && offsetof(entityBodyPincamInst_s, minYaw) == 0x6CC && offsetof(entityBodyPincamInst_s, tendRate) == 0x6D4);
static_assert(sizeof(entityBodyPincamParams_s) == 648 && sizeof(entityMindPincamInst_s) == 296);
#endif

}  // namespace detip::native::entity
