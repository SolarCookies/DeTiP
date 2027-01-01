#pragma once

// pinataactor body, native (stage 2): a pinata actor's body, an actor body with the pinata's flag bytes, target, hit
// resolver, time line, net sync state, travel distances, state animation, turn counter, floor probes and trail, and
// its parameters. Offsets from pinataactorBodyInst_Serialise (82501690) and the stage 1 pinataactor_body files; the
// body is 1480 bytes on the guest (pinataactorBody_meGetSize, 82500F80), its parameters 632.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments and unknown_NN padding for what is not pinned yet. The entity pinata body (game/entity) extends this one;
// the fields its messages reach past +1480 (the happy and sweet and sour meters) are its own and go through accessors.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/generator2/generator2_types.h"  // support::supportPinataTimeCtrl_s
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbModelVolume_s;  // a volume record of a model (game/db)

}  // namespace detip::native::db

namespace detip::native::prim {

struct PrimCylinder_s;  // an upright cylinder (game/prim)

}  // namespace detip::native::prim

namespace detip::native::support {

// supportPinataActorStateAnim_s (stage 1 game/support): the state animation a pinata body plays (20 bytes), as far as
// the body reaches it: a buffer at +16 the body frees. The support module's struct; it moves there when that module
// goes native.
struct supportPinataActorStateAnim_s {
  uint8_t unknown_00[16];
  Ptr<void> buffer;
};

// supportAvatarTrail_s (stage 1 game/support): an avatar's trail effect (36 bytes), as far as the body reaches it: the
// effect at +0, which a read stream clears. The support module's struct; it moves there when that module goes native.
struct supportAvatarTrail_s {
  Ptr<void> effect;
  uint8_t unknown_04[32];
};

}  // namespace detip::native::support

namespace detip::native::pinataactor {

struct pinataactorBodyLink_s;  // what the body's link at +1468 points at: the evolve glow (fx::effectPinataEvolve)

// The pinata body's flag bytes, one per flag (pinataactorBodyFlag_Serialise saves them one by one).
inline constexpr uint32_t kPinataBodyFlagBytes = 152;

// The flags the pinata body code names, by their byte (their guest offset less 0x410). The original's names of all of
// them are in pinataactor_body_flag_names.h.
inline constexpr uint32_t kFlagAtDeath = 10;       // +0x41A IsAtDeath, which the pinata searches read
inline constexpr uint32_t kFlagAtHome = 11;        // +0x41B IsAtHome: the pinata is inside its home
inline constexpr uint32_t kFlagResident = 13;      // +0x41D the pinata lives in the garden
inline constexpr uint32_t kFlagUseOldFloor = 52;   // +0x444 also "busy" to the interaction messages
inline constexpr uint32_t kFlagAirborne = 22;      // +0x426 the floor probes take the ground's height as it is
inline constexpr uint32_t kFlagWantResident = 80;  // +0x460 it should be resident; also "shown" (message 476)

// The pinata body's hit resolver sphere (32 bytes).
struct pinataactorBodyHitSphere_s {
  float radius;
  ml::mlVec offset;     // through the actor's matrix, raised by the step height and radius
  ml::mlVec currentWp;  // the sphere's last centre
  uint32_t validWp;
};

// The floor triangle of the hit resolver (28 bytes): its sizes and the pitch and roll it may tilt the actor by.
struct pinataactorBodyHitTriangle_s {
  float width;
  float length;
  float forwardsOffset;
  float frontSphereRadius;
  float backSphereRadius;
  float pitchMaxRange;  // radians
  float rollMaxRange;   // radians
};

// The pinata body's hit resolver (100 bytes): its sphere, the model cylinders it is pushed out of, the step height,
// the surfaces it ignores, whether it keeps its rotation, the floor triangle and the floor rotation.
struct pinataactorBodyHit_s {
  pinataactorBodyHitSphere_s sphere;               // +1208
  int32_t cylinderCount;                           // +1240
  Ptr<prim::PrimCylinder_s> cylinderPushes;        // +1244 a push cylinder per model cylinder
  Ptr<ml::mlVec> cylinderLast;                     // +1248 each cylinder's last centre
  Ptr<Ptr<const db::dbModelVolume_s>> cylinders;   // +1252 the model's push out cylinder records, the one with id 1 first
  float stepHeight;                                // +1256
  uint32_t ignoreMask;                             // +1260
  uint32_t disableAdjustRotation;                  // +1264
  pinataactorBodyHitTriangle_s triangle;           // +1268
  ml::mlRot_s floorRot;                            // +1296 pitch, yaw (kept 0) and roll
};

// The body's net sync state (16 bytes): the state transition it wants sent.
struct pinataactorBodyNetSync_s {
  uint32_t isStateTransitionSet;
  uint32_t wantedStateTransition;  // supportPinataActorStateTransition_e
  int32_t wantedStateTransitionNum;
  uint32_t burningEmitter;  // the burning emitter's reference (meSetStuffForBurningOnOff), 0 for none
};

// The three floor probes of pinataactorBody_meAdjustForFloorNew: back, front left and front right.
inline constexpr uint32_t kFloorProbes = 3;

// pinataactorBodyInst_s: a pinata actor's body (1480 bytes on the guest).
struct pinataactorBodyInst_s {
  actor::actorBodyInst_s actorBody;                     // +0x000
  uint8_t flags[kPinataBodyFlagBytes];                  // +1040 _flag
  Ptr<avatar::avatarInst_s> targetAvatar;               // +1192
  ml::mlVec targetPosition;                             // +1196
  pinataactorBodyHit_s hit;                             // +1208
  support::supportPinataTimeCtrl_s timeCtrl;            // +1308 its events (+1312) are the time line asset's data
  pinataactorBodyNetSync_s _netsync;                    // +1344
  float distanceTravelled;                              // +1360
  float distanceTravelledSinceLastRomance;              // +1364
  float distanceTravelledSinceLastFight;                // +1368
  support::supportPinataActorStateAnim_s stateAnim;     // +1372
  int32_t turnCounter;                                  // +1392 the full turns made
  float turnYawAccumulator;                             // +1396
  float turnResetTimer;                                 // +1400
  uint8_t sceneId;                                      // +1404 taken from the scene's counter once
  uint8_t unknown_57D[3];                               // +1405
  float lastGoodHitResolverHeight[kFloorProbes];        // +1408 back, front left, front right
  uint32_t lastGoodHitResolverHeightIsValid[kFloorProbes];  // +1420
  support::supportAvatarTrail_s trailFx;                // +1432
  Ptr<pinataactorBodyLink_s> link;                      // +1468 cleared on a read
  uint32_t availableForInteractionUseOnlyForLive;       // +1472 the other box's answer
  uint32_t availableForCursorInteractionUseOnlyForLive;  // +1476
};

// pinataactorBodyParams_s: what a pinata body is made from (632 bytes on the guest).
struct pinataactorBodyParams_s {
  actor::actorBodyParams_s actorBody;  // +0x000
  float sphereRadius;                  // +624 the hit resolver sphere's radius; 0 disables the hit resolver once
  float stepHeight;                    // +628
};

// The body's message 459 (name proposed): the body's own method (its table's getMovePosRot slot) called with five
// arguments, its answer in result.
struct pinataactorBodyCallMethodMsg_s {
  obj::objMsg_s msg;
  uint32_t unknown_04;
  Ptr<void> args[5];  // +8
  uint32_t result;    // +28
};

// The pinata body class's table (pinataactorBodyClassFuncInit, 82500FF8; 0xC8 bytes before its ready flag): the actor
// body's, a slot the class leaves as it is, and the move query.
using pinataactorBodyGetMovePosRotFunc = uint32_t (*)(actor::actorBodyInst_s* body, void* a, void* b, void* c, void* d, void* e);
using pinataactorBodyAnyFunc = void (*)();  // the slot the class leaves as the actor body's table has it

struct pinataactorBodyFunc_s {
  actor::actorBodyFunc_s actorBody;
  Fn<pinataactorBodyAnyFunc> unknown_C0;
  Fn<pinataactorBodyGetMovePosRotFunc> getMovePosRot;
};

static_assert(sizeof(pinataactorBodyHitTriangle_s) == 28 && sizeof(pinataactorBodyNetSync_s) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(support::supportPinataActorStateAnim_s) == 20 && sizeof(support::supportAvatarTrail_s) == 36);
static_assert(sizeof(pinataactorBodyHitSphere_s) == 32 && sizeof(pinataactorBodyHit_s) == 100);
static_assert(sizeof(pinataactorBodyInst_s) == 1480 && offsetof(pinataactorBodyInst_s, flags) == 1040 && offsetof(pinataactorBodyInst_s, hit) == 1208);
static_assert(offsetof(pinataactorBodyInst_s, timeCtrl) == 1308 && offsetof(pinataactorBodyInst_s, stateAnim) == 1372 && offsetof(pinataactorBodyInst_s, sceneId) == 1404);
static_assert(offsetof(pinataactorBodyInst_s, trailFx) == 1432 && offsetof(pinataactorBodyInst_s, link) == 1468);
static_assert(sizeof(pinataactorBodyParams_s) == 632 && offsetof(pinataactorBodyParams_s, sphereRadius) == 624);
static_assert(sizeof(pinataactorBodyCallMethodMsg_s) == 32 && sizeof(pinataactorBodyFunc_s) == 0xC8);
#endif

}  // namespace detip::native::pinataactor
