#pragma once

// entity, native (stage 2): the structures every entity part shares (stage 1 game/entity/entity_types.h and the
// offsets the entity files name): the entity classes' ids, the pinata move controller, the state classes' common
// pieces and the messages the parts send each other. The bodies are in entity_body_types.h, the minds in
// entity_mind_types.h and the pincam's body and mind in entity_pincam_types.h; this header brings them all in.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments and unknown_NN padding for what is not pinned yet. A state's own instance structure is in its state's
// types header under entity_state (entity_state_pinata_<state>_types.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_pincam_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// The move controller classes' ids (objDefId_e). entityMovePinata's is actor::kDefIdEntityMovePinata (68).
inline constexpr int32_t kDefIdEntityMoveXZGravity = 14;
inline constexpr int32_t kDefIdEntityMoveXYZnoG = 15;
inline constexpr int32_t kDefIdEntityMovePinata = 68;

// The pinata state classes' ids (objDefId_e). A class's parent is in the comment where it is not the actor state (9):
// the anim to stand state's children share its instance, the path state's its own.
inline constexpr int32_t kDefIdEntityStatePinataAnim2Stand = 74;
inline constexpr int32_t kDefIdEntityStatePinataClimb = 75;          // path
inline constexpr int32_t kDefIdEntityStatePinataConcentrate = 76;
inline constexpr int32_t kDefIdEntityStatePinataEat = 77;            // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataDrink = 78;          // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataExplode = 79;
inline constexpr int32_t kDefIdEntityStatePinataFight = 80;
inline constexpr int32_t kDefIdEntityStatePinataFly = 81;
inline constexpr int32_t kDefIdEntityStatePinataFlyInto = 82;
inline constexpr int32_t kDefIdEntityStatePinataFlyPath = 83;        // path
inline constexpr int32_t kDefIdEntityStatePinataGiveDrugs = 84;
inline constexpr int32_t kDefIdEntityStatePinataHelp = 85;
inline constexpr int32_t kDefIdEntityStatePinataHumanRocket = 86;
inline constexpr int32_t kDefIdEntityStatePinataImpact = 87;
inline constexpr int32_t kDefIdEntityStatePinataKnockBack = 88;      // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataPath = 89;
inline constexpr int32_t kDefIdEntityStatePinataPerch = 90;
inline constexpr int32_t kDefIdEntityStatePinataRest = 91;           // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataSick = 92;           // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataSleep = 93;          // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataStand = 94;
inline constexpr int32_t kDefIdEntityStatePinataStrafe = 95;
inline constexpr int32_t kDefIdEntityStatePinataTurn = 96;
inline constexpr int32_t kDefIdEntityStatePinataWalk = 97;
inline constexpr int32_t kDefIdEntityStatePinataWalkPath = 98;       // path
inline constexpr int32_t kDefIdEntityStatePinataDizzy = 99;          // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataTiptoe = 100;
inline constexpr int32_t kDefIdEntityStatePinataGroom = 101;         // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataSpecialOnTarget = 102;  // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataSquash = 103;
inline constexpr int32_t kDefIdEntityStatePinataCocoon = 104;        // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataHidden = 105;
inline constexpr int32_t kDefIdEntityStatePinataTestAnim = 106;
inline constexpr int32_t kDefIdEntityStatePinataProduceReady = 107;  // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataTimeBomb = 108;      // anim to stand
inline constexpr int32_t kDefIdEntityStatePinataParalysed = 109;
inline constexpr int32_t kDefIdEntityStatePinataPerformTrick = 110;

// The message a state's handler passes on to its transition code (each state's meProcessTransitionMsg).
inline constexpr uint32_t kMsgStateTransition = 484;

// entityMovePinataInst_s: the pinata move controller (entityMovePinataInst_Serialise; 136 bytes on the guest).
struct entityMovePinataInst_s {
  actor::actorMoveInst_s move;         // +0x00 (112 bytes)
  uint32_t enableGravity;              // +0x70
  uint32_t addXVelocityToPosition;     // +0x74
  uint32_t addYVelocityToPosition;     // +0x78
  uint32_t addZVelocityToPosition;     // +0x7C
  float externalYVelocity;             // +0x80
  float moveDataScale;                 // +0x84
};

// entityMovePinataParams_s: what a pinata move controller is made from (200 bytes on the guest).
struct entityMovePinataParams_s {
  actor::actorMoveParams_s move;  // +0x00 (192 bytes)
  uint32_t enableGravity;         // +0xC0
  uint8_t unknown_C4[4];          // +0xC4
};

// The other move controllers (xz with gravity, xyz without) are actor move controllers with no fields of their own.
using entityMoveXZGravityInst_s = actor::actorMoveInst_s;
using entityMoveXYZnoGInst_s = actor::actorMoveInst_s;

// A move controller as the pinata's.
inline entityMovePinataInst_s* EntityMovePinataOf(actor::actorMoveInst_s* move) {
  return reinterpret_cast<entityMovePinataInst_s*>(move);
}

// supportPinataActorStateButtonTransition_s (stage 1 game/support): a state's button transition (4 bytes,
// supportPinataActorStateButtonTransition_Serialise): the button state it waits on. The support module's struct; it
// moves there when that module goes native.
struct supportPinataActorStateButtonTransition_s {
  uint32_t buttonState;
};

// supportPinataActorStateTransitionDb_s (stage 1 game/support): the transitions a state's parameters name (64 bytes),
// kept whole until the support module names its fields.
struct supportPinataActorStateTransitionDb_s {
  uint8_t data[64];
};

// The other state pieces of stage 1 game/support's support_pinata_actor_state (support module structs; they move there
// when that module goes native): a stand (12 bytes, supportPinataActorStateStand_Serialise), a walk (8 bytes,
// supportPinataActorStateWalk_Serialise), a location (4 bytes, supportPinataActorStateLocation_Serialise), and the
// stick workspace supportPinataActorStateGetWorkspace fills from a pad (20 bytes, the original's stack frame).
struct supportPinataActorStateStand_s {
  uint32_t buttonState;
  float stickTolerance;
  float speedTolerance;
};

struct supportPinataActorStateWalk_s {
  uint32_t buttonState;
  float stickTolerance;
};

struct supportPinataActorStateLocation_s {
  int32_t location;
};

// The tiptoe transition (4 bytes, supportPinataActorStateTiptoe_Serialise): the speed under which the tiptoe buttons
// lead to it.
struct supportPinataActorStateTiptoe_s {
  float speedTolerance;
};

struct supportPinataActorStateWorkspace_s {
  uint32_t buttons;        // the pad entry's buttons
  float mainStickSqr;      // the main stick's squared length
  float secondStickSqr;    // the second stick's
  float speedSqr;          // the actor's squared speed across the ground
  uint32_t controlled;     // 1 while the body is under water (actorBodyInst_s _hit.water.isUnderWater), else 0
};

// The messages the entity parts send each other with a payload (objMsg_e; names proposed where the stage 1 files give
// none). Each starts with the obj module's header.

// 484: a state's transition asked for (the transition id at +4, its argument at +8).
struct entityMsgStateTransition_s {
  obj::objMsg_s msg;
  uint32_t transition;  // supportPinataActorStateTransition_e
  int32_t value;
};

// 481: the garden region the actor is in (the body's region test sends it to the actor), and the one it was in (0 when
// it is first known).
struct entityMsgGardenRegion_s {
  obj::objMsg_s msg;
  int32_t region;
  int32_t previousRegion;
};

// 613: a pest moved between garden regions (the pinata body tells the scene's controllers and the ui).
struct entityMsgPestRegionChanged_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> actor;
  int32_t from;
  int32_t to;
};

// 327: a garden resident entered (1) or left (0) its home region (region 3).
struct entityMsgResidentRegionChanged_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> actor;
  uint32_t home;
};

// 540: the happy meter's mode changed (541: the sweet n sour meter's, with the same payload).
struct entityMsgHappyMeterMode_s {
  obj::objMsg_s msg;
  int32_t oldMode;
  int32_t newMode;
};

// 485 (the move controller's gravity asked for, at +4) and 486 (its add velocity flags set, +4 to +16, and its move
// data scale, +20; a negative scale keeps the scale it has).
struct entityMsgMoveGravity_s {
  obj::objMsg_s msg;
  uint32_t enableGravity;
};

struct entityMsgMoveFlags_s {
  obj::objMsg_s msg;
  uint32_t enableGravity;
  uint32_t addXVelocityToPosition;
  uint32_t addYVelocityToPosition;
  uint32_t addZVelocityToPosition;
  float moveDataScale;
};

// The messages whose payload is one avatar at +4: 159 (an avatar exchanged), 160 (removed from the scene), 316 and 317
// (unpacking and unpacked), 615 (the actor told it is stuck and should trample, the actor itself), 644 (an avatar the
// stuck test waits for is done).
struct entityMsgAvatar_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
};

static_assert(sizeof(supportPinataActorStateButtonTransition_s) == 4 && sizeof(supportPinataActorStateTransitionDb_s) == 64);
static_assert(sizeof(entityMsgStateTransition_s) == 12 && sizeof(entityMsgHappyMeterMode_s) == 12 && sizeof(entityMsgMoveFlags_s) == 24);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityMovePinataInst_s) == 136 && sizeof(entityMovePinataParams_s) == 200);
#endif

}  // namespace detip::native::entity
