#pragma once

// entity state pinata path, native (stage 2): the path state (class 89, stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.cpp), the base of the walk path, fly path and
// climb states, which keep its instance and parameters as they are. Offsets from entityStatePinataPathInst_Serialise
// (824285D8) and the path state's constructor; the instance is 440 bytes on the guest, its parameters 408
// (entityStatePinataPath meGetSize, 82417A08).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animTableEntry_s;  // an animation of an anim table (game/anim/anim_types.h)

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbVertexPathNode_s;  // a node of a vertex path asset (game/db/db_types.h)

}  // namespace detip::native::db

namespace detip::native::scene {

struct sceneLookAt_s;  // a look at point of the scene (game/scene/scene_control_types.h)

}  // namespace detip::native::scene

namespace detip::native::entity {

// path_Mode_e: the path state's modes (retail adds a mode after Done; names proposed where the beta's are not known).
inline constexpr int32_t kPathModeStart = 1;          // set by the constructor, left for the path's end at once
inline constexpr int32_t kPathModeMoveInto = 2;       // playing the move into anim
inline constexpr int32_t kPathModeFollow = 3;         // following the path
inline constexpr int32_t kPathModeMoveOutOf = 4;      // playing the move out of anim, then nextWantedMode
inline constexpr int32_t kPathModeEndOfPath = 5;      // no next node, or the next node is the current one
inline constexpr int32_t kPathModePause = 6;          // standing out the pause timer (the walk path waits at a gate)
inline constexpr int32_t kPathModeStop = 7;           // the next node dropped: the path step ends the path
inline constexpr int32_t kPathModeTurnInTo = 8;
inline constexpr int32_t kPathModeTurnOutOf = 9;
inline constexpr int32_t kPathModeTurn = 10;
inline constexpr int32_t kPathModeJump = 11;
inline constexpr int32_t kPathModeHide = 12;
inline constexpr int32_t kPathModePushState = 13;
inline constexpr int32_t kPathModeFallOffPath = 14;
inline constexpr int32_t kPathModeDone = 15;
inline constexpr int32_t kPathModeButtonExit = 16;
inline constexpr int32_t kPathModeChangeState = 17;   // another state takes over (its id in the state's wantedStateId)

// The pinata body flags the path states read and set (pinataactorBodyInst_s.flags, by their byte from +0x410; names
// proposed from what the path states do with them).
inline constexpr uint32_t kPathFlagHoldingLeft = 6;
inline constexpr uint32_t kPathFlagHoldingRight = 7;
inline constexpr uint32_t kPathFlagHovering = 22;     // also forces the path speed and holds the rotation at the end
inline constexpr uint32_t kPathFlagShowIcon = 52;     // with it set, transitions 63 and 64 are not taken
inline constexpr uint32_t kPathFlagClimbing = 56;
inline constexpr uint32_t kPathFlagOnPath = 57;       // cleared every path step
inline constexpr uint32_t kPathFlagCanFly = 59;       // the pinata may fly off the path (or falls off rather than hides)
inline constexpr uint32_t kPathFlagOnPathMove = 63;   // set while the pinata walks or jumps on the path
inline constexpr uint32_t kPathFlagFlyPath = 67;
inline constexpr uint32_t kPathFlagReachedTop = 79;
inline constexpr uint32_t kPathFlagGlide = 112;       // the stats' player controlled values apply
inline constexpr uint32_t kPathFlagFallOff = 126;     // a fall off the path is a fall rather than a hop

// The bytes of an anim label in the path state's parameters.
inline constexpr uint32_t kPathAnimLabelSize = 32;

// entityStatePinataPathInst_s: a path state (440 bytes on the guest).
struct entityStatePinataPathInst_s {
  actor::actorStateInst_s state;                        // +0x000 (128 bytes)
  int32_t mode;                                         // +0x080 path_Mode_e
  int32_t animMode;                                     // +0x084
  uint32_t exitStateTransition;                         // +0x088 supportPinataActorStateTransition_e
  Ptr<const db::dbVertexPathNode_s> currentNode;        // +0x08C the node of the top path it is on; a read clears it
  int32_t nextNodeIdx;                                  // +0x090 -1 for none
  ml::mlVec nextNodeSafePos;                            // +0x094 where the pinata may stand at the next node
  ml::mlVec torsoCylinderCentre;                        // +0x0A0
  float torsoCylinderRadius;                            // +0x0AC
  float torsoCylinderHeight;                            // +0x0B0 also how far ahead the body bends
  uint32_t branchCurveModifier;                         // +0x0B4 the path bends with the node's up vector
  Ptr<const anim::animTableEntry_s> tiptoeAnim;               // +0x0B8
  Ptr<const anim::animTableEntry_s> walkAnim;                 // +0x0BC
  Ptr<const anim::animTableEntry_s> runAnim;                  // +0x0C0
  Ptr<const anim::animTableEntry_s> jumpAnim;                 // +0x0C4
  Ptr<const anim::animTableEntry_s> standAnim;                // +0x0C8 also the walk path's gate anim
  Ptr<const anim::animTableEntry_s> turnLeftAnim;             // +0x0CC
  Ptr<const anim::animTableEntry_s> turnLeftInToAnim;         // +0x0D0
  Ptr<const anim::animTableEntry_s> turnLeftOutOfAnim;        // +0x0D4
  Ptr<const anim::animTableEntry_s> turnRightAnim;            // +0x0D8
  Ptr<const anim::animTableEntry_s> turnRightInToAnim;        // +0x0DC
  Ptr<const anim::animTableEntry_s> turnRightOutOfAnim;       // +0x0E0
  uint32_t enableTurning;                               // +0x0E4 also whether the walk path may go on to the next node
  uint32_t turnLeft;                                    // +0x0E8
  float turnVelocity;                                   // +0x0EC
  ml::mlQuat currentRotQuat;                            // +0x0F0
  ml::mlQuat wantedRotQuat;                             // +0x100
  float turnRate;                                       // +0x110
  float defaultSpeed;                                   // +0x114
  float animSpeedMin;                                   // +0x118
  float animSpeedMax;                                   // +0x11C
  float pauseTimer;                                     // +0x120
  ml::mlVec edgeNormal;                                 // +0x124
  ml::mlVec edgeRight;                                  // +0x130
  int32_t nodeCount;                                    // +0x13C the nodes passed
  int32_t minPathSize;                                  // +0x140 the least path size a node must take
  ml::mlVec bodyTurnPos;                                // +0x144
  ml::mlVec startForward;                               // +0x150 the axis a turn started about
  float startWantedAbsoluteAngle;                       // +0x15C the cosine a turn started at
  float wantedSpeedFraction;                            // +0x160
  float animSpeed;                                      // +0x164
  Ptr<scene::sceneLookAt_s> lookAt;                     // +0x168 where a turning pinata looks; a read makes it again
  uint32_t movementType;                                // +0x16C statsActorMovementType_e
  uint32_t currentAnimStyle;                            // +0x170 0 none, 2 walk, 3 run
  uint32_t wantedAnimStyle;                             // +0x174
  float changeAnimTimer;                                // +0x178
  float distToNextNode;                                 // +0x17C
  supportPinataActorStateButtonTransition_s standTransition;       // +0x180
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0x184
  uint32_t jumpIsAirborne;                              // +0x188
  uint32_t isTurning;                                   // +0x18C
  uint32_t popPath;                                     // +0x190 leaving the state pops the top path
  uint32_t disableFloorHitTest;                         // +0x194 the safe position comes from the node's offset
  int32_t fudgeTicks;                                   // +0x198 the ticks spent near the next node in the air
  ml::mlVec exitPos;                                    // +0x19C where the pinata leaves (also where it got on)
  int32_t nextWantedMode;                               // +0x1A8 the mode after the move out of anim
  uint32_t setBranchEndBodyFlag;                        // +0x1AC
  uint32_t storedPriority;                              // +0x1B0 the actor's priority before the state raised it
  uint8_t unknown_1B4[4];                               // +0x1B4
};

// entityStatePinataPathParams_s: what a path state is made from (408 bytes on the guest).
struct entityStatePinataPathParams_s {
  actor::actorStateParams_s state;                      // +0x000 (200 bytes)
  char walkAnim[kPathAnimLabelSize];                    // +0x0C8 the walk, tiptoe and run anims fall back on "walk"
  char tiptoeAnim[kPathAnimLabelSize];                  // +0x0E8
  char runAnim[kPathAnimLabelSize];                     // +0x108
  char standAnim[kPathAnimLabelSize];                   // +0x128 falls back on "stand1"
  char turnLeftAnim[kPathAnimLabelSize];                // +0x148
  char turnRightAnim[kPathAnimLabelSize];               // +0x168
  supportPinataActorStateButtonTransition_s standTransition;       // +0x188
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0x18C
  uint32_t movementType;                                // +0x190 statsActorMovementType_e
  uint8_t unknown_194[4];                               // +0x194
};

// entityStatePinataPathAnimData_s: a turn's three anims as entityStatePinataPathAnimData_Serialise (82429668) saves
// them (12 bytes on the guest).
struct entityStatePinataPathAnimData_s {
  Ptr<const anim::animTableEntry_s> animInTo;
  Ptr<const anim::animTableEntry_s> anim;
  Ptr<const anim::animTableEntry_s> animOutOf;
};

// The path state's update message unpacked (objNetSyncGenericParams_s): the mode after the generic part.
struct entityStatePinataPathNetSyncUpdateParams_s {
  uint8_t unknown_00[12];
  int32_t mode;  // +0x0C
};

// 317: a path avatar message (msg +4 the path avatar, +12 the avatar it concerns). Name proposed.
struct entityMsgPathAvatar_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> pathAvatar;
  uint32_t unknown_08;
  Ptr<avatar::avatarInst_s> avatar;
};

// 551: the position the walk path tells its actor to jump to. Name proposed.
struct entityMsgJumpTo_s {
  obj::objMsg_s msg;
  ml::mlVec position;
};

// A path state as the path state it is.
inline entityStatePinataPathInst_s* PathStateOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataPathInst_s*>(state);
}

inline entityStatePinataPathInst_s* PathStateOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataPathInst_s*>(inst);
}

// The top path of a pinata body's path stack (entityBodyPinataPathGetCurrent, which the path states inline): the block
// below the stack's top, null when the stack is empty.
inline entityBodyPinataPath_s* PathStackTop(entityBodyPinataInst_s* body) {
  ds::dsList2_s& list = body->pathList;
  uint8_t* top = list.top;
  if (top == list.base.get()) {
    return nullptr;
  }
  return reinterpret_cast<entityBodyPinataPath_s*>(top - list.blockSize);
}

static_assert(sizeof(entityStatePinataPathNetSyncUpdateParams_s) == 16 && sizeof(entityMsgJumpTo_s) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataPathInst_s) == 440 && offsetof(entityStatePinataPathInst_s, mode) == 0x80 && offsetof(entityStatePinataPathInst_s, tiptoeAnim) == 0xB8);
static_assert(offsetof(entityStatePinataPathInst_s, currentRotQuat) == 0xF0 && offsetof(entityStatePinataPathInst_s, edgeNormal) == 0x124 && offsetof(entityStatePinataPathInst_s, lookAt) == 0x168);
static_assert(offsetof(entityStatePinataPathInst_s, standTransition) == 0x180 && offsetof(entityStatePinataPathInst_s, exitPos) == 0x19C && offsetof(entityStatePinataPathInst_s, storedPriority) == 0x1B0);
static_assert(sizeof(entityStatePinataPathParams_s) == 408 && offsetof(entityStatePinataPathParams_s, walkAnim) == 200 && offsetof(entityStatePinataPathParams_s, standTransition) == 392);
static_assert(sizeof(entityStatePinataPathAnimData_s) == 12 && sizeof(entityMsgPathAvatar_s) == 16);
#endif

}  // namespace detip::native::entity
