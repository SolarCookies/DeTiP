// entity_state_pinata_path, native: the path state (class 89): a pinata walks, turns and jumps along a vertex path from
// node to node. The base of the fly path, climb and walk path states.
//
// The vertex path (its nodes and paths) is the record game/db's dbVertexPath_s, which the model loader fills.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_support.h"
#include "game/anim/anim.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path_pending.h"
#include "game/entity/entity_support.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/turningcircle/turningcircle.h"
#include "math/math_quat.h"
#include "math/math_trig.h"
#include "math/math_vec.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_quat_b2.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using ml::mlMtx44;
using ml::mlQuat;
using ml::mlRot_s;
using ml::mlVec;

// supportPinataActorStateTransition_e (retail numbers).
constexpr uint32_t kTransitionBounce = 5;
constexpr uint32_t kTransitionHop = 43;
constexpr uint32_t kTransitionButtonExit = 48;
constexpr uint32_t kTransitionPathState = 63;      // the state supportPinataActorStatePathGetStateId is asked about
constexpr uint32_t kTransitionLand = 66;
constexpr uint32_t kTransitionButton = 93;
constexpr uint32_t kTransitionStandAfterPath = 98;  // also a fall off the path
constexpr uint32_t kTransitionTurn = 113;
constexpr uint32_t kTransitionNotTaken = 125;
constexpr uint32_t kTransitionDefault = 127;       // any other transition: the stand transition's buttons

// The workspace buttons a transition waits on.
constexpr uint32_t kButtonA = 4102;
constexpr uint32_t kButtonBounce = 4105;
constexpr uint32_t kButtonFallOff = 4612;
constexpr uint32_t kButtonTurn = 16384;
constexpr uint32_t kButtonLand = 16390;

// dbVertexPathNode_s.type (the node's kind) and pathType values the path state tests.
constexpr uint32_t kNodeKindJunction = 1;   // also a branch end when it leads nowhere
constexpr uint32_t kNodeKindJump = 3;
constexpr uint32_t kNodeTypeJumpEnd = 5;    // pathType at the landing of a jump
constexpr uint32_t kNodeTypeNoForcedSpeed = 8;

// statsActorMovementType_e values the path state tests.
constexpr uint32_t kMovementWalk = 1;
constexpr uint32_t kMovementSwim = 2;
constexpr uint32_t kMovementClimb = 3;
constexpr uint32_t kMovementFly = 4;
constexpr int32_t kAnimSpeedGait = 2;
constexpr uint32_t kAnimStyleWalk = 2;
constexpr uint32_t kAnimStyleRun = 3;

constexpr uint32_t kPathStateSpecial = 53;       // a node of this path state needs the juice's path flag
constexpr uint32_t kJuicePathFlagSpecial = 0x2;  // pinatajuiceRuntime_s.hasFlagsTo
constexpr uint32_t kReactionAvoid = 1109;        // the actor reacts to an object at the node
constexpr uint32_t kReactionAvoidedBy = 4266;    // an object at the node reacts to the actor

constexpr uint32_t kSkeletonEffectLookAts = 15;  // dbSkeletonEffect_e bits the original ors in
constexpr uint32_t kSkeletonEffectBodyTurn = 16;
constexpr uint32_t kLookAtPriorityHighest = 5;
constexpr uint32_t kPathPriority = 100;          // the priority the path state gives the actor
constexpr uint32_t kAvatarFlagOnPath = 0x2000;   // or'd into the avatar's net sync dirty flags
constexpr uint32_t kPathAvatarObjTag = 9;        // a path avatar of this obj tag sets the body's path flag 8
constexpr int32_t kTagNoFloorTestA = 5;
constexpr int32_t kTagNoFloorTestB = 43;
constexpr int32_t kTagUnclampedPull = 92;        // the branch's pull is not kept to its length
constexpr int32_t kTagClassExitTarget = 18;      // a path avatar of this class leaves the path at its exit target
constexpr int32_t kTargetPositionExit = 4;       // scenePinataTarget_s.positionType of the exit target
constexpr uint32_t kBodyPathFlagsSet = 0xC100;   // pinataactorBodyHit_s.ignoreMask bits the state sets
constexpr uint32_t kBodyPathFlagObjType9 = 0x8;
constexpr uint32_t kBodyPathFlagsKept = 0xFFFF3EF7u;
constexpr uint8_t kTargetFlagPath = 0x02;        // scenePinataTargetGroupUnit_s.disableMask
constexpr uint32_t kVolumeTorso = 4;
constexpr uint32_t kMinPathSizeDefault = 3;
constexpr int32_t kFudgeTicksMax = 60;

constexpr const char* kLabelWalk = "walk";
constexpr const char* kLabelJump = "jump";
constexpr const char* kLabelStand = "stand1";
constexpr const char* kPostfixInto = "into";
constexpr const char* kPostfixOutOf = "outof";
constexpr const char* kAnimMoveInto = "moveinto";
constexpr const char* kAnimMoveOutOf = "moveoutof";

constexpr float kTurnLookDistance = 100.0f;
constexpr float kTurnLookMinHeight = 10.0f;
constexpr float kWidthMargin = 0.1f;            // 8215C720
constexpr float kScaleRateBias = 0.15f;         // 82161138
constexpr float kScaleRate = 7.0f;              // 82161188
constexpr float kMaxRadiusScale = 0.3f;         // 8210AA10
constexpr float kDefaultRadius = 10.0f;         // 8210A9F4
constexpr float kDefaultMaxRadius = 20.0f;      // 8215C718
constexpr float kTurnRateScale = 16.0f;         // 8200843C
constexpr float kTightCornerFraction = 0.2f;    // 820C92DC
constexpr float kSlowDownRate = 2.0f;           // 820E6F80
constexpr float kUrgencyLow = 0.5f;             // 820CC70C
constexpr float kUrgencyHigh = 1.5f;            // 820F5AA8
constexpr float kUrgentFractionLow = 0.7f;      // 8204E438
constexpr float kBranchPull = 15.0f;            // 82109684
constexpr float kBranchEndPull = 0.01f;         // 820E62A4
constexpr float kMaxPullSquared = 9.0f;         // 82161580
constexpr float kMaxPull = 3.0f;                // 8212B3DC
constexpr float kForcedSpeed = 0.4f;            // 820C9F6C
constexpr float kFarFromNode = 2.0f;            // 820E6F80
constexpr float kPathTimeReset = 100.0f;        // 8215C72C
constexpr float kAccelerationRadius = 20.0f;    // 8215C718, times the acceleration
constexpr float kPitchRate = 30.0f;             // 820E74F4
constexpr float kRollRate = 15.0f;              // 82109684
constexpr float kSlowPitchRate = 10.0f;         // 8210A9F4, on node types 1, 3 and 5
constexpr float kMinTurnRate = 0.2f;            // 820C92DC
constexpr float kYawFractionLow = 0.3f;         // 8210AA10
constexpr float kYawFractionHigh = 0.8f;        // 8204CCD0
constexpr float kOneOverPi = 0.318309873f;      // 82161704 (0x3EA2F983)
constexpr float kCloseToNode = 5.0f;            // 820E6E90
constexpr float kTurnDoneMargin = 0.1f;         // 8215C720
constexpr float kTurnStartCosine = 0.5f;        // 820CC70C
constexpr float kJumpPathSpeed = 18.0f;         // 8212B3E0
constexpr float kFudgeRadiusScale = 0.5f;       // 820CC70C, times the torso radius
constexpr float kFudgeRadiusBias = 0.3f;        // 8210AA10
constexpr float kLevelledScale = 0.9f;          // 82048198
constexpr float kFudgeNearSq = 100.0f;          // 8215C72C
constexpr float kMinBend = 0.2f;                // 820C92DC
constexpr float kWidthReachScale = 0.8f;        // 8204CCD0
constexpr float kReachBase = 2.0f;              // 820E6F80, also the far reach's scale
constexpr float kPassedFraction = 0.01f;        // 820E62A4
constexpr float kBehindNode = -0.1f;            // 821614C8

// The constant axes the original turns by the rotations (0x820EB778 and 0x820EB790 in the XEX).
constexpr mlVec kRightVector{1.0f, 0.0f, 0.0f};
constexpr mlVec kForwardVector{0.0f, 0.0f, 1.0f};

// The slerp scale on the node types other than 1, 3 and 8: a float of the guest's data (0x82BC0EE4, 0.35), a module
// global here.
float g_slerpScale = 0.35f;

// The path state's class table (0x83EDD390) and whether its ClassFuncInit has filled it (the byte at 0x83EDD440).
actor::ClassFuncTable<actor::actorStateFunc_s>& PathFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

actor::actorBodyInst_s* ActorBody(entityBodyPinataInst_s* body) {
  return &body->pinataBody.actorBody;
}

entityBodyPinataInst_s* BodyOf(entityStatePinataPathInst_s* state) {
  return EntityPinataBodyOf(state->state.body.get());
}

// An actor's own body (the actor's +0x970), as the pinata body it is.
entityBodyPinataInst_s* ActorEntityBodyOf(avatarInst_s* actor) {
  return EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
}

// The top path of the body's path stack (the block below its top), null when the stack is empty.
entityBodyPinataPath_s* TopPath(entityBodyPinataInst_s* body) {
  return PathStackTop(body);
}

const db::dbVertexPath_s* VertexPathOf(avatarInst_s* avatar) {
  return avatar->_vertexPath.vertexPath;
}

const db::dbVertexPathNode_s* NodeAt(const db::dbVertexPath_s* vertexPath, int32_t index) {
  return vertexPath->vertexNodeList + index;
}

// The type of the path a node is on (its pathId into the record's paths).
uint32_t NodeBranchType(const db::dbVertexPath_s* vertexPath, const db::dbVertexPathNode_s* node) {
  return vertexPath->vertexPathList[node->pathId].pathType;
}

// The actor's stats (its juice's stats unit's data), null without a unit.
const stats::statsActorCommon_s* ActorStats(avatarInst_s* actor) {
  const stats::statsManagerUnit_s* unit = pinataactor::PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(unit->common.get()) : nullptr;
}

// The two speed scales the path speeds and widths are multiplied by: the model's z scale and the avatar's.
float SpeedScale(const avatarInst_s* actor) {
  return actor->_model.scale.z * actor->scale.z;
}

// The model's path width record (its runtime's hit record, the width at +36), null without one.
float ModelWidth(const avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return 0.0f;
  }
  const float* width = db::dbModelGetPathWidth(model);
  return width != nullptr ? *width : 0.0f;
}

bool HasModelWidth(const avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  return model != nullptr && db::dbModelGetPathWidth(model) != nullptr;
}

}  // namespace

// entityStatePinataPath_meGetSize(sizeInfo): the sizes of a path state and of its parameters (440 and 408 bytes on
// the guest).
void entityStatePinataPath_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataPathInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataPathParams_s);
}
DETIP_NATIVE(sub_82417A08, entityStatePinataPath_meGetSize);

namespace {

int32_t meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void meInstDestruct(obj::objInst_s* inst);
void meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
void meInstPostAnim(actor::actorStateInst_s* state);

// The size of the update's parameters: the guest's table points at a getter the linker shares with other classes
// (_sceneControlNetSyncCreateGetParamsSize, 0x8225DB80).
uint32_t UpdateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return sizeof(entityStatePinataPathNetSyncUpdateParams_s);
}

}  // namespace

// entityStatePinataPathClassFuncGet(): the path state's function table, filled by entityStatePinataPathClassFuncInit on
// the first call.
obj::objFunc_s* entityStatePinataPathClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = PathFuncs();
  return actor::ClassFuncGet(table, [&table] { entityStatePinataPathClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82424820, entityStatePinataPathClassFuncGet);

// entityStatePinataPathClassFuncInit(funcs): the path state's table: actorStateClassFuncInit's, with its own size,
// construction, message handler and anim steps, and its update message (pack, unpack, size, the parameters' size and
// the execute).
void entityStatePinataPathClassFuncInit(actor::actorStateFunc_s* funcs) {
  actor::actorStateClassFuncInit(funcs);
  funcs->obj.getSize = entityStatePinataPath_meGetSize;
  funcs->obj.constructor = meInstConstruct;
  funcs->obj.destructor = meInstDestruct;
  funcs->obj.message = entityStatePinataPathMessageHandler;
  funcs->preAnim = meInstPreAnim;
  funcs->postAnim = meInstPostAnim;
  actor::SetNetSync(funcs->obj.netsync[obj::kSetUpdate], entityStatePinataPathNetSyncPackUpdate, entityStatePinataPathNetSyncUnpackUpdate, entityStatePinataPathNetSyncGetUpdateSize, UpdateParamsSize, entityStatePinataPathNetSyncExecuteUpdate);
}
DETIP_NATIVE(sub_82424C78, entityStatePinataPathClassFuncInit);

namespace {

// meInstPreAnim(state, pad): the path state's step, entityStatePinataPathPreAnim.
void meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataPathPreAnim(PathStateOf(state), pad);
}

}  // namespace
DETIP_NATIVE(sub_82425838, meInstPreAnim);

namespace {

void entityStatePinataPath_meSetTurnLookAt(entityStatePinataPathInst_s* state, avatarInst_s* actor, const mlVec* direction);
int32_t entityStatePinataPath_meTryMoveToNode(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement, const db::dbVertexPath_s* vertexPath, int32_t node);

// entityStatePinataPath_meMoveToNextNode(state, path, movement, vertexPath): the pinata moves to the movement's next
// node (unable to, it may fly off), counting the node; at a jump node (kind 3) or a junction (kind 1) it moves on at
// once to the node that one leads to, and when that is missing or out of reach it hides (a jump also letting it fly
// off).
void entityStatePinataPath_meMoveToNextNode(entityStatePinataPathInst_s* state, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement, const db::dbVertexPath_s* vertexPath) {
  entityBodyPinataInst_s* body = BodyOf(state);
  const db::dbVertexPathNode_s* previous = state->currentNode;
  if (entityStatePinataPath_meTryMoveToNode(state, body, path, movement, vertexPath, movement->nextNodeIdx) == 0) {
    BodyFlag(body, kPathFlagCanFly) = 1;
  }
  ++state->nodeCount;
  const db::dbVertexPathNode_s* node = state->currentNode;
  const uint32_t kind = node->type;
  const db::dbVertexPathNode_s* next = node->tierTransitionNodePtr;
  if (kind == kNodeKindJump) {
    if (next == previous) {
      return;
    }
    if (next != nullptr) {
      const int32_t index = static_cast<int32_t>(next - vertexPath->vertexNodeList.get());
      if (entityStatePinataPath_meTryMoveToNode(state, body, path, movement, vertexPath, index) != 0) {
        return;
      }
    }
    BodyFlag(body, kPathFlagCanFly) = 1;
  } else if (kind == kNodeKindJunction) {
    if (next == previous) {
      return;
    }
    if (next != nullptr) {
      const int32_t index = static_cast<int32_t>(next - vertexPath->vertexNodeList.get());
      if (entityStatePinataPath_meTryMoveToNode(state, body, path, movement, vertexPath, index) != 0) {
        return;
      }
    }
  } else {
    return;
  }
  entityStatePinataPath_meSetModeX(state, body, kPathModeHide);
}

}  // namespace
DETIP_NATIVE(sub_82426358, entityStatePinataPath_meMoveToNextNode);

namespace {

// entityStatePinataPath_meSetBodyBend(state, actor): the actor's body bends toward a point on the path ahead: halfway
// along the next node's direction by the state's reach from its safe position; below 10 high the point is raised to
// 10 and the turning pinata also looks along its wanted rotation. Nothing without a current path, its avatar, a next
// node or that node's position.
void entityStatePinataPath_meSetBodyBend(entityStatePinataPathInst_s* state, avatarInst_s* actor) {
  entityBodyPinataPath_s* path = TopPath(ActorEntityBodyOf(actor));
  if (path == nullptr || path->pathAvatar == nullptr) {
    return;
  }
  const int32_t nodeIndex = state->nextNodeIdx;
  if (nodeIndex == -1) {
    return;
  }
  const avatar::avatarVertexPathNode_s* nodePos = avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, nodeIndex);
  if (nodePos == nullptr) {
    return;
  }
  const mlVec& direction = nodePos->direction;
  actor->_skeleton.wantedEffectsMask |= kSkeletonEffectBodyTurn;
  const float reach = state->torsoCylinderHeight * 0.5f;
  mlVec point = state->nextNodeSafePos + direction * reach;
  if (point.y < kTurnLookMinHeight) {
    mlVec lookDirection;
    ml::mlQuatMultVec(&state->wantedRotQuat, &kForwardVector, &lookDirection);
    point.y = kTurnLookMinHeight;
    entityStatePinataPath_meSetTurnLookAt(state, actor, &lookDirection);
  }
  avatar::avatarSkeletonBodyTurnSetPosition(actor, &point);
}

}  // namespace
DETIP_NATIVE(sub_824267B8, entityStatePinataPath_meSetBodyBend);

namespace {

// entityStatePinataPath_meSetTurnLookAt(state, actor, direction): the turning pinata's look at put 100 along the
// direction from the actor, at least 10 high, made first when the state has none, and set as the head's look at at the
// highest priority unless a higher one holds it.
void entityStatePinataPath_meSetTurnLookAt(entityStatePinataPathInst_s* state, avatarInst_s* actor, const mlVec* direction) {
  app::appScene_s* scene = actor->scene;
  mlVec point;
  avatar::avatarPosGet(actor, &point);
  point += *direction * kTurnLookDistance;
  point.y = std::max(kTurnLookMinHeight, point.y);
  scene::sceneLookAt_s* lookAt = state->lookAt;
  if (lookAt == nullptr) {
    state->lookAt = scene::sceneLookAtInsertOffset(app::appSceneGetLookAts(scene), nullptr, -1, &point);
  } else {
    lookAt->unit.offset.localOffset = point;
    lookAt->unit.offset.jointId = -1;
    scene::sceneLookAtChangeOffset(lookAt, -1, &lookAt->unit.offset.localOffset);
  }
  actor->_skeleton.wantedEffectsMask |= kSkeletonEffectLookAts;
  avatar::avatarSkeletonLookAt_s& head = actor->_skeleton.head[0];
  if (static_cast<int32_t>(head.priority) <= static_cast<int32_t>(kLookAtPriorityHighest)) {
    head.priority = kLookAtPriorityHighest;
    head.doHitTest = 0;
    head.lookAt = state->lookAt;
  }
}

}  // namespace
DETIP_NATIVE(sub_82426C88, entityStatePinataPath_meSetTurnLookAt);

// entityStatePinataPathMessageHandler(state, msg): the state transition message goes to the path state's transition
// code. Any other message is not handled here. (The original returns what is left in r3, the state; natively 0.)
uint32_t entityStatePinataPathMessageHandler(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityStatePinataPath_meProcessTransitionMsg(PathStateOf(inst), actor::AsMsg<entityMsgStateTransition_s>(msg));
  return 0;
}
DETIP_NATIVE(sub_82427888, entityStatePinataPathMessageHandler);

namespace {

// entityStatePinataPath_meUpdateState(state, pad): before the path is left, the buttons leave it: either stand button
// by the button exit mode, the A button and the land button by Done with their transitions, the fall off button by
// falling off, a turn or the bounce button by Done.
void entityStatePinataPath_meUpdateState(entityStatePinataPathInst_s* state, pad::padInfo_s* pad) {
  if (state->mode >= kPathModePushState) {
    return;
  }
  entityBodyPinataInst_s* body = BodyOf(state);
  supportPinataActorStateWorkspace_s workspace;
  support::supportPinataActorStateGetWorkspace(ActorBody(body), pad, &workspace);
  const uint32_t button = workspace.buttons;
  int32_t mode = kPathModeDone;
  if (button == state->standQuickTransition.buttonState || button == state->standTransition.buttonState) {
    mode = kPathModeButtonExit;
  } else if (button == kButtonA) {
    state->exitStateTransition = kTransitionButton;
  } else if (button == kButtonLand) {
    state->exitStateTransition = kTransitionLand;
  } else if (button == kButtonFallOff) {
    mode = kPathModeFallOffPath;
  } else if (support::supportPinataActorStateCheckForTurn(&state->state, &workspace) != 0) {
    state->exitStateTransition = kTransitionTurn;
  } else if (workspace.buttons == kButtonBounce) {
    state->exitStateTransition = kTransitionBounce;
  } else {
    return;
  }
  entityStatePinataPath_meSetModeX(state, body, mode);
}

}  // namespace
DETIP_NATIVE(sub_824278A0, entityStatePinataPath_meUpdateState);

namespace {

// entityStatePinataPath_meUpdateNextNodeSafePos(state, path, body, actor): where the pinata may safely stand at the
// next node: with the floor test off, the node's offset through the path avatar's matrix; otherwise the node's
// position raised to the floor under it when the floor test finds one (a remote pinata without the node uses its own
// position).
void entityStatePinataPath_meUpdateNextNodeSafePos(entityStatePinataPathInst_s* state, entityBodyPinataPath_s* path, entityBodyPinataInst_s* body, avatarInst_s* actor) {
  const float floorReach = body->pinataBody.hit.sphere.radius;
  const mlVec* position = nullptr;
  const avatar::avatarVertexPathNode_s* nodePos = avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, state->nextNodeIdx);
  mlVec own;
  if (nodePos != nullptr) {
    position = &nodePos->position;
  } else if (!pinataactor::IsLocal(actor)) {
    avatar::avatarPosGet(actor, &own);
    position = &own;
  }
  if (state->disableFloorHitTest != 0) {
    avatarInst_s* avatar = path->pathAvatar;
    state->nextNodeSafePos = TransformPoint(NodeAt(VertexPathOf(avatar), state->nextNodeIdx)->pos, avatar->_mtx.basis);
    return;
  }
  // Retail quirk: a local pinata without the node reads its position from guest address 0; natively the floor test is
  // left out and the safe position kept.
  if (position == nullptr) {
    return;
  }
  uint32_t found = 0;
  const float floor = support::supportHitGetFloorHeight(actor->scene, position, floorReach, &found);
  state->nextNodeSafePos = *position;
  if (found != 0) {
    state->nextNodeSafePos.y = std::max(floor, position->y);
  }
}

}  // namespace
DETIP_NATIVE(sub_82428478, entityStatePinataPath_meUpdateNextNodeSafePos);

// entityStatePinataPathAnimData_Serialise(stream, animData): a turn's three anims (12 bytes on the guest): animInTo,
// anim, animOutOf.
int32_t entityStatePinataPathAnimData_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPathAnimData_s* animData) {
  using namespace serialise;
  actor::SetSize<entityStatePinataPathAnimData_s>(stream);
  RWPointer(stream, &animData->animInTo, "animInTo");
  RWPointer(stream, &animData->anim, "anim");
  RWPointer(stream, &animData->animOutOf, "animOutOf");
  return 1;
}
DETIP_NATIVE(sub_82429668, entityStatePinataPathAnimData_Serialise);

namespace {

// entityStatePinataPath_meUpdateAvatarScale(state, actor, path): the pinata shrinks to fit the path it walks: its path
// scale tends to its distance from where it got on over the path avatar's width (plus 0.1) times the stats' reach,
// kept within [the stats' least scale, 1], changing by at most (|the gap| + 0.15) times 7 per second. On a node in the
// shade the actor's light scalar goes to 1 (marked changed when it was not), elsewhere to 0.
void entityStatePinataPath_meUpdateAvatarScale(entityStatePinataPathInst_s* state, avatarInst_s* actor, entityBodyPinataPath_s* path) {
  entityBodyPinataInst_s* body = ActorEntityBodyOf(actor);
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  // Retail quirk: without stats the two settings are read from guest memory; natively they are 0.
  const float scaleMin = stats != nullptr ? stats::statsActorGetPathScaleMin(stats) : 0.0f;
  const float scaleReach = stats != nullptr ? stats::statsActorGetPathScaleReach(stats) : 0.0f;
  avatarInst_s* pathAvatar = path->pathAvatar;
  float width = 0.0f;
  if (HasModelWidth(pathAvatar)) {
    width = std::fabs((pathAvatar->_model.scale.z * ModelWidth(pathAvatar)) * pathAvatar->scale.z);
  }
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  const int32_t nextNode = body->_pathMovement.nextNodeIdx;
  const float reach = (width + kWidthMargin) * scaleReach;
  const float current = body->_pathMovement.pathScale;
  const float step = actor->_timer.secs;
  const float distance = Distance(position, state->exitPos);
  const float ratio = distance / reach;
  const float wanted = std::min(std::max(scaleMin, ratio), 1.0f);
  const float gap = wanted - current;
  const float most = (std::fabs(gap + kScaleRateBias) * step) * kScaleRate;
  const float least = -most;
  const float change = std::min(std::max(least, gap), most);
  body->_pathMovement.pathScale = change + current;
  if (nextNode == -1) {
    return;
  }
  pinataactor::pinataactorInst_s* pinata = pinataactor::PinataActorOf(actor);
  const db::dbVertexPathNode_s* node = NodeAt(VertexPathOf(path->pathAvatar), nextNode);
  if (node->distanceToDest[1] != 0) {  // the node is in the shade (name proposed)
    pinata->desiredLightScalar = 1.0f;
    if (pinata->lightScalar == 1.0f) {
      return;
    }
  } else {
    pinata->desiredLightScalar = 0.0f;
  }
  pinata->usingLightScalar = 1;
}

}  // namespace
DETIP_NATIVE(sub_824282C0, entityStatePinataPath_meUpdateAvatarScale);

namespace {

constexpr uint32_t kNodeVec = 1014;                   // mlVec
constexpr uint32_t kNodeQuat = 1015;                  // mlQuat
constexpr uint32_t kNodeSceneLookAt = 11008;          // sceneLookAt_s
constexpr uint32_t kNodeButtonTransition = 0xFFFFA036u;  // supportPinataActorStateButtonTransition_s (-24522)

void SerialiseButtonTransition(serialise::serialiseStream_s* stream, supportPinataActorStateButtonTransition_s* transition, const char* name) {
  actor::SerialiseMember(stream, transition, name, kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
}

// The look at the state points to: a read stream (or its stub) that finds its node makes it again in the scene's look
// ats and points the state at it; any other stream writes the look at the state has, if any.
void SerialiseLookAt(serialise::serialiseStream_s* stream, entityStatePinataPathInst_s* state, app::appScene_s* scene) {
  using namespace serialise;
  constexpr const char* kName = "lookAt";
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeSceneLookAt, kName, 1);
    if (node == nullptr) {
      return;
    }
    scene::sceneLookAt_s* lookAt = scene::sceneLookAtInsertBlank(app::appSceneGetLookAts(scene));
    serialiseStreamReadBeginStructureX2(stream, node, lookAt, kName, kNodeSceneLookAt);
    state->lookAt = lookAt;
    scene::sceneLookAt_Serialise(stream, lookAt);
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  scene::sceneLookAt_s* lookAt = state->lookAt;
  if (lookAt == nullptr) {
    return;
  }
  serialiseStreamWriteBeginStructureX(stream, lookAt, kName, kNodeSceneLookAt, 1);
  scene::sceneLookAt_Serialise(stream, lookAt);
  serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// entityStatePinataPathInst_Serialise(stream, state): the path state: its modes and exit transition, the node it heads
// for and where it is safe, its torso cylinder, the animations it plays along the path, its turning, rotations, speeds
// and pause timer, the edge it is on, its node counts, body turn and start, its look at (made again in the body's
// scene on a read), movement type and animation styles, its stand transitions, jump and turn state and where it leaves
// the path. A read clears the current node. Returns 1.
int32_t entityStatePinataPathInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPathInst_s* state) {
  using namespace serialise;
  app::appScene_s* scene = state->state.body->actor->scene;
  actor::SetSize<entityStatePinataPathInst_s>(stream);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWIntLeaveSuccess(stream, &state->animMode, "animMode");
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  if (stream->streamType == kStreamRead) {
    state->currentNode = nullptr;
  }
  RWInt(stream, &state->nextNodeIdx, "nextNodeIdx");
  actor::SerialiseMember(stream, &state->nextNodeSafePos, "nextNodeSafePos", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->torsoCylinderCentre, "torsoCylinderCentre", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &state->torsoCylinderRadius, "torsoCylinderRadius");
  RWFloat(stream, &state->torsoCylinderHeight, "torsoCylinderHeight");
  RWBool(stream, &state->branchCurveModifier, "branchCurveModifier");
  RWPointer(stream, &state->tiptoeAnim, "tiptoeAnim");
  RWPointer(stream, &state->walkAnim, "walkAnim");
  RWPointer(stream, &state->runAnim, "runAnim");
  RWPointer(stream, &state->jumpAnim, "jumpAnim");
  RWPointer(stream, &state->standAnim, "standAnim");
  RWPointer(stream, &state->turnLeftAnim, "turnLeftAnim");
  RWPointer(stream, &state->turnLeftInToAnim, "turnLeftInToAnim");
  RWPointer(stream, &state->turnLeftOutOfAnim, "turnLeftOutOfAnim");
  RWPointer(stream, &state->turnRightAnim, "turnRightAnim");
  RWPointer(stream, &state->turnRightInToAnim, "turnRightInToAnim");
  RWPointer(stream, &state->turnRightOutOfAnim, "turnRightOutOfAnim");
  RWBool(stream, &state->enableTurning, "enableTurning");
  RWBool(stream, &state->turnLeft, "turnLeft");
  RWFloat(stream, &state->turnVelocity, "turnVelocity");
  actor::SerialiseMember(stream, &state->currentRotQuat, "currentRotQuat", kNodeQuat, 1, ml::mlQuat_Serialise);
  actor::SerialiseMember(stream, &state->wantedRotQuat, "wantedRotQuat", kNodeQuat, 1, ml::mlQuat_Serialise);
  RWFloat(stream, &state->turnRate, "turnRate");
  RWFloat(stream, &state->defaultSpeed, "defaultSpeed");
  RWFloat(stream, &state->animSpeedMin, "animSpeedMin");
  RWFloat(stream, &state->animSpeedMax, "animSpeedMax");
  RWFloat(stream, &state->pauseTimer, "pauseTimer");
  actor::SerialiseMember(stream, &state->edgeNormal, "edgeNormal", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->edgeRight, "edgeRight", kNodeVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &state->nodeCount, "nodeCount");
  RWInt(stream, &state->minPathSize, "minPathSize");
  actor::SerialiseMember(stream, &state->bodyTurnPos, "bodyTurnPos", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->startForward, "startForward", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &state->startWantedAbsoluteAngle, "startWantedAbsoluteAngle");
  RWFloat(stream, &state->wantedSpeedFraction, "wantedSpeedFraction");
  RWFloat(stream, &state->animSpeed, "animSpeed");
  SerialiseLookAt(stream, state, scene);
  RWIntLeaveSuccess(stream, &state->movementType, "movementType");
  RWIntLeaveSuccess(stream, &state->currentAnimStyle, "currentAnimStyle");
  RWIntLeaveSuccess(stream, &state->wantedAnimStyle, "wantedAnimStyle");
  RWFloat(stream, &state->changeAnimTimer, "changeAnimTimer");
  RWFloat(stream, &state->distToNextNode, "distToNextNode");
  SerialiseButtonTransition(stream, &state->standTransition, "standTransition");
  SerialiseButtonTransition(stream, &state->standQuickTransition, "standQuickTransition");
  RWBool(stream, &state->jumpIsAirborne, "jumpIsAirborne");
  RWBool(stream, &state->isTurning, "isTurning");
  RWBool(stream, &state->popPath, "popPath");
  RWBool(stream, &state->disableFloorHitTest, "disableFloorHitTest");
  RWInt(stream, &state->fudgeTicks, "fudgeTicks");
  actor::SerialiseMember(stream, &state->exitPos, "exitPos", kNodeVec, 1, ml::mlVec_Serialise);
  RWIntLeaveSuccess(stream, &state->nextWantedMode, "nextWantedMode");
  RWBool(stream, &state->setBranchEndBodyFlag, "setBranchEndBodyFlag");
  RWInt(stream, &state->storedPriority, "storedPriority");
  return 1;
}
DETIP_NATIVE(sub_824285D8, entityStatePinataPathInst_Serialise);

// The path state's instance serialiser handed to the serialise module by its class node type (10000 and the class id,
// 10089). Native only, unmarked: the guest's table of them (0x82BE9D38) is constant data. Runs once before a native
// load.
void entityStatePinataPathSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStatePinataPath)), serialise::SerialiseFuncOf<entityStatePinataPathInst_s, entityStatePinataPathInst_Serialise>);
}

namespace {

void entityStatePinataPath_meUpdateNextNodeSafePos(entityStatePinataPathInst_s* state, entityBodyPinataPath_s* path, entityBodyPinataInst_s* body, avatarInst_s* actor);
void entityStatePinataPath_meAdjustSpeedForCorners(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement);
void entityStatePinataPath_meCalculateRotateAndVel(entityStatePinataPathInst_s* state, avatarInst_s* actor, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement, float speed);
uint32_t entityStatePinataPath_meGetStateFromTransition(entityStatePinataPathInst_s* state, uint32_t transition);

// entityStatePinataPath_mePathMain(state, speed): one step along the top path. Without a current node the path is left
// by the button exit mode. With a next node, a different path state (from supportPinataActorStatePathGetStateId)
// takes over by the change state mode. Without one, or when the next node is the current one, the path ends.
// Otherwise the next node becomes the state's (its safe position updated), the body's can fly flag is cleared, the
// speed adjusted for corners, the follow mode set, the avatar scaled to the path on branches of type 2, 4, 12 and 13,
// and the rotation and velocity worked out at `speed`.
// Retail quirk: a callee of the mode change stores a float it reads from a stack word it never set; natively there is
// no such word.
void entityStatePinataPath_mePathMain(entityStatePinataPathInst_s* state, float speed) {
  entityBodyPinataInst_s* body = BodyOf(state);
  entityBodyPinataPath_s* path = TopPath(body);
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  const int32_t currentNode = path->currentNodeIdx;
  entityBodyPinataPathMovement_s* movement = &body->_pathMovement;
  if (currentNode == -1) {
    entityStatePinataPath_meSetModeX(state, body, kPathModeButtonExit);
    return;
  }
  const int32_t nextNode = movement->nextNodeIdx;
  if (nextNode != -1) {
    const uint32_t stateId = support::supportPinataActorStatePathGetStateId(ActorBody(body), kTransitionPathState);
    if (stateId != body->pinataBody.actorBody._state.id && stateId != 0) {
      state->exitStateTransition = kTransitionPathState;
      entityStatePinataPath_meSetModeX(state, body, kPathModeChangeState);
      state->state.wantedStateId = stateId;
      return;
    }
  }
  // Retail quirk: the original keeps a flag for a missing next node that would set the pause timer and the end of the
  // path here, but a missing next node never gets this far, so that branch is left out.
  if (nextNode == -1 || nextNode == currentNode) {
    entityStatePinataPath_meSetModeX(state, body, kPathModeEndOfPath);
    return;
  }
  if (state->nextNodeIdx != nextNode) {
    state->nextNodeIdx = nextNode;
    entityStatePinataPath_meUpdateNextNodeSafePos(state, path, body, actor);
  }
  BodyFlag(body, kPathFlagCanFly) = 0;
  entityStatePinataPath_meAdjustSpeedForCorners(state, body, path, movement);
  const int32_t mode = state->mode;
  if (mode != kPathModeFollow && mode != kPathModeJump) {
    entityStatePinataPath_meSetModeX(state, body, kPathModeFollow);
  }
  const db::dbVertexPath_s* vertexPath = VertexPathOf(path->pathAvatar);
  const uint32_t kind = NodeBranchType(vertexPath, NodeAt(vertexPath, path->currentNodeIdx));
  if (kind == 2 || kind == 12 || kind == 4 || kind == 13) {
    entityStatePinataPath_meUpdateAvatarScale(state, actor, path);
  }
  entityStatePinataPath_meCalculateRotateAndVel(state, actor, path, movement, speed);
}

}  // namespace
DETIP_NATIVE(sub_82426D88, entityStatePinataPath_mePathMain);

namespace {

// entityStatePinataPath_meAdjustSpeedForCorners(state, body, path, movement): the wanted speed fraction for the corner
// ahead. The body's turning circle (its radius and the smallest) comes from the radius data of the movement type (1
// and 3) at the state's anim speed (10 and 20 without data), else from the actor's speed over the turn rate times 16
// (at least 1, the largest 0.3 of it plus 1). With no next node, or the next node the current one, the fraction is 0.
// Otherwise a corner tighter than the largest radius slows to 0.2, one tighter than the radius eases the fraction down
// by 2 per second (to 0.3 at least), and an open one maps the body's urgency from 0.5..1.5 to 0.7..1.
void entityStatePinataPath_meAdjustSpeedForCorners(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement) {
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  const uint32_t movementType = state->movementType;
  turningcircle::turningCircleInst_s* circles = body->_turningCircle.circles;
  float radius;
  float largest;
  if (movementType == kMovementWalk || movementType == kMovementClimb) {
    if (circles != nullptr) {
      const turningcircle::turningCircleRadius_s* data = movementType == kMovementWalk ? &circles->walk : &circles->tiptoe;
      radius = turningcircle::turningCircleGetRadiusForAnim(data, state->animSpeed);
      largest = data->radius[0];
    } else {
      radius = kDefaultRadius;
      largest = kDefaultMaxRadius;
    }
  } else {
    const float speed = LengthXZ(actor->velocity);
    const float ratio = speed / (state->turnRate * kTurnRateScale);
    radius = std::max(1.0f, ratio);
    largest = radius * kMaxRadiusScale + 1.0f;
  }
  body->_turningCircle.currentRadius = radius;
  body->_turningCircle.smallestRadius = std::min(largest, radius);
  const int32_t nextNode = movement->nextNodeIdx;
  if (nextNode == path->currentNodeIdx || nextNode == -1) {
    state->wantedSpeedFraction = 0.0f;
    return;
  }
  const float required = support::supportActorMoveCalculateRequiredTurningCircle(actor, &state->nextNodeSafePos, 0.0f, 0);
  if (required < largest) {
    state->wantedSpeedFraction = kTightCornerFraction;
    return;
  }
  if (required < radius) {
    const float eased = (1.0f - actor->_timer.secs * kSlowDownRate) * state->wantedSpeedFraction;
    state->wantedSpeedFraction = std::max(eased, kMaxRadiusScale);
    return;
  }
  state->wantedSpeedFraction = ml::mlMap(body->urgency, kUrgencyLow, kUrgencyHigh, kUrgentFractionLow, 1.0f);
}

}  // namespace
DETIP_NATIVE(sub_824280E0, entityStatePinataPath_meAdjustSpeedForCorners);

namespace {

// entityStatePinataPath_meTryMoveToNode(state, body, path, movement, vertexPath, node): the pinata moves on to `node`
// of the path unless it cannot: the node's runtime branch blocks it, it is a node of path state 53 the actor's juice
// flags do not allow, or (on another branch than the current node's) something at the node reacts to the actor or the
// actor to it. A node it cannot enter goes on the movement's avoid list and 0 comes back. Moving on, the actor leaves
// its branch occupancy, the movement keeps the previous nodes, the path's current node becomes `node`, the next is
// cleared, the fudge ticks reset and the current node set, and a branch change occupies the new branch. Returns 1.
int32_t entityStatePinataPath_meTryMoveToNode(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement, const db::dbVertexPath_s* vertexPath, int32_t node) {
  entityBodyPinataInst_s* stateBody = BodyOf(state);
  avatarInst_s* actor = stateBody->pinataBody.actorBody.actor;
  avatarInst_s* pathAvatar = path->pathAvatar;
  // Retail quirk: without a node (-1) the runtime branch is read from guest address 0, whose zeros block the node; and
  // the branch compare reads the node before the first. Natively a missing node is blocked and neither is read.
  bool blocked = true;
  const db::dbVertexPathNode_s* target = nullptr;
  if (node != -1) {
    target = NodeAt(vertexPath, node);
    const db::dbVertexPathNode_s* avatarNode = NodeAt(VertexPathOf(pathAvatar), node);
    const avatar::avatarVertexPathBranch_s* branch = pathAvatar->_vertexPath.branch + avatarNode->pathId;
    blocked = branch->isDisabled != 0 || branch->maxFreeCount == 0 || branch->freeCount < 0 || static_cast<int32_t>(branch->pathSize) < state->minPathSize;
  }
  if (support::supportPinataActorStatePathGetStateIdFromNode(target) == kPathStateSpecial && (static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get())->runtime.hasFlagsTo & kJuicePathFlagSpecial) == 0) {
    blocked = true;
  }
  uint16_t targetBranch = 0;
  uint16_t currentBranch = 0;
  if (node != -1) {
    targetBranch = NodeAt(vertexPath, node)->tier;
    currentBranch = NodeAt(vertexPath, path->currentNodeIdx)->tier;
  }
  if (!blocked && targetBranch != currentBranch) {
    const avatar::avatarVertexPathBranch_s* branch = pathAvatar->_vertexPath.branch + NodeAt(VertexPathOf(pathAvatar), node)->pathId;
    const ds::dsList_s* objects = branch->occupiedList;
    const Ptr<avatarInst_s>* object = objects != nullptr ? reinterpret_cast<const Ptr<avatarInst_s>*>(objects->base.get()) : nullptr;
    const int32_t count = objects != nullptr ? static_cast<int32_t>(objects->listSize) : 0;
    for (int32_t i = 0; i < count && !blocked; ++i, ++object) {
      if (support::supportPinataObjHasReactionTo(actor, *object, kReactionAvoid) != 0) {
        blocked = true;
      }
      if (support::supportPinataObjHasReactionTo(*object, actor, kReactionAvoidedBy) != 0) {
        blocked = true;
      }
    }
    if (!blocked) {
      entityBodyPinataPathSetOccupied(actor, stateBody, 0);
    }
  }
  if (blocked) {
    entityBodyPinataPathMovementAddAvoidNode(body, node);
    return 0;
  }
  movement->prevNodeIdx[1] = movement->prevNodeIdx[0];
  movement->prevNodeIdx[0] = path->currentNodeIdx;
  path->currentNodeIdx = node;
  movement->nextNodeIdx = -1;
  state->fudgeTicks = 0;
  state->currentNode = NodeAt(vertexPath, path->currentNodeIdx);
  if (targetBranch != currentBranch) {
    entityBodyPinataPathSetOccupied(actor, stateBody, 1);
  }
  return 1;
}

}  // namespace
DETIP_NATIVE(sub_82427680, entityStatePinataPath_meTryMoveToNode);

namespace {

// entityStatePinataPath_meApplyBranchGravity(state, wanted, position): the actor is pulled from `position` toward
// `wanted` across the edge: the gap's parts along the edge's normal and right, times 15 per second (a hundredth of that
// at a branch end), and in the follow mode without the part that points back against the actor's direction. The pull
// is kept to a length of 3 (except for tag 92) and the actor put at `position` plus the pull.
void entityStatePinataPath_meApplyBranchGravity(entityStatePinataPathInst_s* state, const mlVec* wanted, const mlVec* position) {
  avatarInst_s* actor = state->state.body->actor;
  const db::dbVertexPathNode_s* node = state->currentNode;
  float pull = actor->_timer.secs * kBranchPull;
  if (node->type == kNodeKindJunction && node->tierTransitionNodePtr == nullptr) {
    pull *= kBranchEndPull;
  }
  const mlVec& normal = state->edgeNormal;
  const mlVec& right = state->edgeRight;
  const mlVec gap = *wanted - *position;
  mlVec offset = right * (Dot(right, gap) * pull) + normal * (Dot(normal, gap) * pull);
  mlVec direction;
  avatar::avatarRotGetDirectionVector(actor, &direction);
  if (state->mode == kPathModeFollow) {
    const float back = Dot(direction, offset);
    if (back < 0.0f) {
      offset -= direction * back;
    }
  }
  if (actor->_pinata.tag != kTagUnclampedPull && !(LengthSq(offset) <= kMaxPullSquared)) {
    ml::mlVecMeSetLength(&offset, kMaxPull);
  }
  const mlVec moved = *position + offset;
  actor::actorPosSet(actor, &moved);
}

}  // namespace
DETIP_NATIVE(sub_82427EC8, entityStatePinataPath_meApplyBranchGravity);

// entityStatePinataPath_meProcessTransitionMsg(state, msg): the buttons that take a transition from the path (the
// message's transition and buttons): bounce, fall off, land, the A button and turn have their own; 75 and 98 take the
// stand transition's, 99 the quick stand's; 63 and 64 none, and are not taken (125) while the body shows its icon.
// Any other transition becomes 127 with the stand transition's buttons.
void entityStatePinataPath_meProcessTransitionMsg(entityStatePinataPathInst_s* state, entityMsgStateTransition_s* msg) {
  entityBodyPinataInst_s* body = BodyOf(state);
  switch (msg->transition) {
    case kTransitionBounce:
      msg->value = static_cast<int32_t>(kButtonBounce);
      return;
    case kTransitionHop:
      msg->value = static_cast<int32_t>(kButtonFallOff);
      return;
    case 63:
    case 64:
      msg->value = 0;
      if (BodyFlag(body, kPathFlagShowIcon) != 0) {
        msg->transition = kTransitionNotTaken;
      }
      return;
    case kTransitionLand:
    case 67:
      msg->value = static_cast<int32_t>(kButtonLand);
      return;
    case 75:
    case kTransitionStandAfterPath:
      msg->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
    case kTransitionButton:
      msg->value = static_cast<int32_t>(kButtonA);
      return;
    case 99:
      msg->value = static_cast<int32_t>(state->standQuickTransition.buttonState);
      return;
    case kTransitionTurn:
      msg->value = static_cast<int32_t>(kButtonTurn);
      return;
    default: {
      const uint32_t buttons = state->standTransition.buttonState;
      msg->transition = kTransitionDefault;
      msg->value = static_cast<int32_t>(buttons);
      return;
    }
  }
}
DETIP_NATIVE(sub_82427980, entityStatePinataPath_meProcessTransitionMsg);

namespace {

// entityStatePinataPath_meGetStateFromTransition(state, transition): the state id a transition from the path leads to:
// bounce 22, 32 and 33 50, 43 59, 47 66, 48 and 99 64, the A button 101, 98 106, turn 120; 63, 64, 66 and 67 ask
// supportPinataActorStatePathGetStateId. Any other transition leads to none (0) for an actor this box owns and to 106
// for a remote one.
uint32_t entityStatePinataPath_meGetStateFromTransition(entityStatePinataPathInst_s* state, uint32_t transition) {
  entityBodyPinataInst_s* body = BodyOf(state);
  switch (transition) {
    case kTransitionBounce:
      return 22;
    case 32:
    case 33:
      return 50;
    case kTransitionHop:
      return 59;
    case 47:
      return 66;
    case kTransitionButtonExit:
    case 99:
      return 64;
    case 63:
    case 64:
    case kTransitionLand:
    case 67:
      return support::supportPinataActorStatePathGetStateId(ActorBody(body), transition);
    case kTransitionButton:
      return 101;
    case kTransitionStandAfterPath:
      return 106;
    case kTransitionTurn:
      return 120;
    default:
      return pinataactor::IsLocal(body->pinataBody.actorBody.actor) ? 0u : 106u;
  }
}

}  // namespace
DETIP_NATIVE(sub_82427BE8, entityStatePinataPath_meGetStateFromTransition);

namespace {

// entityStatePinataPath_meCalculateRotateAndVel(state, actor, path, movement, speed): with a next node other than the
// current one, the pinata heads for the next node's safe position: the distance to it, the edge's right and normal
// from the current node's up vector and the edge, the wanted velocity toward the safe position at `speed` (at least
// 0.4 when the body is hovering, except on nodes of type 8) times the wanted fraction, the default speed and the
// actor's speed scales, and the wanted rotation facing the safe position (the edge when it is 2 or nearer) with the
// edge normal up.
void entityStatePinataPath_meCalculateRotateAndVel(entityStatePinataPathInst_s* state, avatarInst_s* actor, entityBodyPinataPath_s* path, entityBodyPinataPathMovement_s* movement, float speed) {
  const int32_t nextNode = movement->nextNodeIdx;
  entityBodyPinataInst_s* body = ActorEntityBodyOf(actor);
  const float speedScale = SpeedScale(actor);
  if (nextNode == -1 || nextNode == path->currentNodeIdx) {
    return;
  }
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  const avatar::avatarVertexPathNode_s* current = avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, path->currentNodeIdx);
  avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, movement->nextNodeIdx);  // its result unused, as in the original
  mlVec toSafe = state->nextNodeSafePos - position;
  mlVec edge = state->nextNodeSafePos - current->position;
  const uint32_t nodeType = state->currentNode->pathType;
  state->distToNextNode = Length(toSafe);
  ml::mlVecMeNormalize(&toSafe);
  ml::mlVecMeNormalize(&edge);
  if (BodyFlag(body, kPathFlagHovering) != 0 && nodeType != kNodeTypeNoForcedSpeed) {
    speed = kForcedSpeed;
  }
  mlVec& right = state->edgeRight;
  right = Cross(current->direction, edge);
  const float pathSpeed = std::max(kForcedSpeed, speed);
  const float factor = pathSpeed * state->wantedSpeedFraction * state->defaultSpeed * speedScale;
  mlVec velocity = toSafe * factor;
  ml::mlVecMeNormalize(&right);
  mlVec& normal = state->edgeNormal;
  normal = Cross(edge, right);
  ml::mlVecMeNormalize(&normal);
  actor::actorBodyMoveSetWantedVelocity(ActorBody(body), &velocity);
  const mlVec& facing = state->distToNextNode > kFarFromNode ? toSafe : edge;
  mlVec side = Cross(normal, toSafe);
  ml::mlVecMeNormalize(&side);
  // The rotation's matrix: the side, the edge normal and the facing as its rows, no translation.
  mlMtx44 matrix = {{{side.x, side.y, side.z, 0.0f}, {normal.x, normal.y, normal.z, 0.0f}, {facing.x, facing.y, facing.z, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
  ml::mlQuatFromMtx(&state->wantedRotQuat, &matrix);
  math::mathQuatNormalize(&state->wantedRotQuat, &state->wantedRotQuat);
}

}  // namespace
DETIP_NATIVE(sub_82426F78, entityStatePinataPath_meCalculateRotateAndVel);

namespace {

// The body's path movement cleared: no next, previous or avoided nodes and no avatars to avoid or in front.
void ClearPathMovement(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = -1;
  for (int32_t& index : movement.prevNodeIdx) {
    index = -1;
  }
  for (int32_t& index : movement.avoidNodeIdx) {
    index = -1;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// The same with the avatar in front cleared before the avatar to avoid, as one inlined pop has it.
void ClearPathMovementInFrontFirst(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = -1;
  for (int32_t& index : movement.prevNodeIdx) {
    index = -1;
  }
  for (int32_t& index : movement.avoidNodeIdx) {
    index = -1;
  }
  movement.avatarInFront = nullptr;
  movement.avoidAvatar = nullptr;
}

// The body's icon cleared (flag 52), and the actor's trigger avatar enabled again when it has one. (The pinata actor's
// triggerActivator is a scenePinataTriggerAvatar_s; the guest sets its word at +28.)
void ClearShowIcon(entityBodyPinataInst_s* body, avatarInst_s* owner) {
  if (BodyFlag(body, kPathFlagShowIcon) == 0) {
    return;
  }
  BodyFlag(body, kPathFlagShowIcon) = 0;
  scene::scenePinataTriggerAvatar_s* trigger = pinataactor::PinataActorOf(owner)->triggerActivator;
  if (trigger != nullptr) {
    trigger->enabled = 1;
  }
}

// The top path popped for a pinata this box owns (entityBodyPinataPathPop, inlined): its branch left, the block
// removed or, for the last path, the movement and the body's icon cleared; the movement cleared too when the path
// below is a different avatar's. Retail quirk: the removed path's avatar is read from its block after the removal (the
// list keeps the block's bytes, so natively the same).
void PopTopPathIfLocal(entityBodyPinataInst_s* body, bool inFrontFirst) {
  avatarInst_s* owner = body->pinataBody.actorBody.actor;
  if (!pinataactor::IsLocal(owner)) {
    return;
  }
  ds::dsList2_s* paths = &body->pathList;
  entityBodyPinataPath_s* path = TopPath(body);
  uint8_t* first = paths->base;
  if (path->isOccupied != 0) {
    entityBodyPinataPathSetOccupied(owner, body, 0);
  }
  if (reinterpret_cast<uint8_t*>(path) != first) {
    ds::dsList2RemoveBlockQuick(paths, path);
  } else {
    if (inFrontFirst) {
      ClearPathMovementInFrontFirst(body);
    } else {
      ClearPathMovement(body);
    }
    ClearShowIcon(body, owner);
  }
  entityBodyPinataPath_s* below = TopPath(body);
  if (below != nullptr && path->pathAvatar != below->pathAvatar) {
    ClearPathMovement(body);
  }
}

// entityStatePinataPath_meInstDestruct(state): the path state ends: the actor's priority goes back when the state still
// holds it, the body's path flags are cleared, and a local actor that pops its path drops the top path. Then the body's
// path size is updated, its acceleration popped, its step height reset, the look at removed, the target group's path
// flag cleared, and on a client the movement cleared.
void meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  actor::actorBodyInst_s* actorBody = ActorBody(body);
  avatarInst_s* actor = actorBody->actor;
  if (actor->_deflect.priority == kPathPriority) {
    actor->_deflect.priority = state->storedPriority;
  }
  body->pinataBody.hit.ignoreMask &= kBodyPathFlagsKept;
  if (state->popPath != 0) {
    PopTopPathIfLocal(body, false);
  }
  entityBodyPinataPathUpdateSize(body);
  actor::actorBodyMoveAcceleration_s& acceleration = actorBody->_move.acceleration;
  --acceleration.stackSize;
  body->pinataBody.hit.stepHeight = kPathTimeReset;
  acceleration.current = acceleration.stacked;
  BodyFlag(body, kPathFlagCanFly) = 0;
  BodyFlag(body, kPathFlagOnPath) = 0;
  scene::sceneLookAt_s* lookAt = state->lookAt;
  if (lookAt != nullptr) {
    scene::sceneLookAtRemove(lookAt, actor->scene);
  }
  ds::dsHandleUnit_s* group = body->targetGroup;
  if (group != nullptr) {
    auto* target = static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get());
    if (target != nullptr) {
      target->disableMask = static_cast<uint8_t>(target->disableMask & ~kTargetFlagPath);
    }
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    ClearPathMovement(body);
  }
}

}  // namespace
DETIP_NATIVE(sub_82425600, meInstDestruct);

namespace {

// The exit position of a path avatar of the exit class: its first target of positionType 4 whose type is the one the
// path's branch maps to, or the avatar's own position. (A missing target or target object is passed over, as the
// original's reads through address 0 and 20 always end.)
void FindExitPos(entityStatePinataPathInst_s* state, entityBodyPinataPath_s* path, avatarInst_s* pathAvatar) {
  const db::dbVertexPath_s* vertexPath = VertexPathOf(pathAvatar);
  const int32_t nodeIndex = path->currentNodeIdx;
  ds::dsHandleUnit_s* targets = pinataavatar::pinataavatarGetTargetGroup(static_cast<const avatarInst_s*>(pathAvatar));
  const int32_t type = static_cast<int32_t>(support::supportPinataTargetGetTypeFromVertexPathType(NodeBranchType(vertexPath, NodeAt(vertexPath, nodeIndex))));
  auto* group = targets != nullptr ? static_cast<scene::scenePinataTargetGroupUnit_s*>(targets->object.get()) : nullptr;
  if (group != nullptr) {
    const auto* begin = reinterpret_cast<const Ptr<ds::dsHandleUnit_s>*>(group->targetList.base.get());
    const auto* end = reinterpret_cast<const Ptr<ds::dsHandleUnit_s>*>(group->targetList.top.get());
    for (const Ptr<ds::dsHandleUnit_s>* it = begin; it < end; ++it) {
      ds::dsHandleUnit_s* handle = *it;
      auto* target = handle != nullptr ? static_cast<scene::scenePinataTargetUnion_s*>(handle->object.get()) : nullptr;
      if (target == nullptr || target->target.type != type) {
        continue;
      }
      if (target->target.positionType != kTargetPositionExit) {
        continue;
      }
      state->exitPos = target->target.pos;
      return;
    }
  }
  avatar::avatarPosGet(pathAvatar, &state->exitPos);
}

// The state's anim: the label's entry, or the fallback label's without one.
Ptr<const anim::animTableEntry_s> AnimOrFallback(actor::actorBodyInst_s* body, const char* label, const char* fallback) {
  const anim::animTableEntry_s* entry = actor::actorBodyAnimGetAnimTableEntry(body, label);
  return entry != nullptr ? entry : actor::actorBodyAnimGetAnimTableEntry(body, fallback);
}

// The entry of "<label><postfix>" (the into and out of anims of a turn).
const anim::animTableEntry_s* AnimJoined(actor::actorBodyInst_s* body, const char* label, const char* postfix) {
  char buffer[kPathAnimLabelSize];
  std::snprintf(buffer, sizeof(buffer), "%s%s", label, postfix);
  return actor::actorBodyAnimGetAnimTableEntry(body, buffer);
}

// meInstConstruct(state, params, fromStream): a new path state raises the actor's priority, takes its least path size,
// pushes an acceleration with no limit (then 10 and 20 times the stats' acceleration) and marks its target group on a
// path. It faces the way the actor does, pops a path a local pinata had a perch on, and starts on the top path's
// node; without a usable path or node (or when a local pinata cannot occupy the branch) it leaves by button exit.
// Otherwise it finds the exit position, takes its anims (walk for the walk, tiptoe and run without their own), turning
// when both turn anims exist, its stand transitions, turn rate, default and anim speeds, and starts. Always succeeds.
int32_t meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  actor::actorBodyInst_s* actorBody = ActorBody(body);
  avatarInst_s* actor = actorBody->actor;
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  const uint32_t glide = BodyFlag(body, kPathFlagGlide);
  const bool local = pinataactor::IsLocal(actor);
  if (fromStream != 0) {
    return 1;
  }
  state->storedPriority = actor->_deflect.priority;
  actor->_deflect.priority = kPathPriority;
  actor->objectInstance._netsync.actualDirtyFlags |= kAvatarFlagOnPath;
  const auto* params = reinterpret_cast<const entityStatePinataPathParams_s*>(objParams);
  state->movementType = params->movementType;
  state->minPathSize = static_cast<int32_t>(kMinPathSizeDefault);
  const stats::statsActorMovement_s* movement = &stats->movement;
  if (state->movementType == kMovementWalk) {
    state->minPathSize = movement->db.walk.pathSize;
  } else if (state->movementType == kMovementClimb) {
    state->minPathSize = movement->db.climb.climbSize;
  } else if (state->movementType == kMovementFly) {
    state->minPathSize = movement->db.fly.pathSize;
  }

  // The acceleration pushed: the scale 10, and 20 times the stats' acceleration as the most.
  actor::actorBodyMoveAcceleration_s& acceleration = actorBody->_move.acceleration;
  acceleration.stacked = acceleration.current;
  ++acceleration.stackSize;
  acceleration.current.accelScale = kDefaultRadius;
  acceleration.current.accelMax = stats::statsActorMovementGetAcceleration(stats, static_cast<int32_t>(state->movementType), glide) * kAccelerationRadius;
  ds::dsHandleUnit_s* group = body->targetGroup;
  if (group != nullptr) {
    auto* target = static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get());
    if (target != nullptr) {
      target->disableMask = static_cast<uint8_t>(target->disableMask | kTargetFlagPath);
    }
  }

  // Facing the way the actor does: the current and wanted rotations.
  mlRot_s pyr;
  avatar::avatarRotGetPYR(actor, &pyr);
  ml::mlQuatFromRotPYR(&state->currentRotQuat, &pyr);
  state->wantedRotQuat = state->currentRotQuat;

  // The top path: popped first when it has a perch, then its node the next one. Without one the state leaves by button
  // exit.
  const auto exitByButton = [&] {
    entityStatePinataPath_meSetModeX(state, body, kPathModeButtonExit);
    return 1;
  };
  entityBodyPinataPath_s* path = TopPath(body);
  if (path == nullptr || path->pathAvatar == nullptr) {
    return exitByButton();
  }
  if (path->perchIdx != -1) {
    PopTopPathIfLocal(body, false);
    path = TopPath(body);
  }
  // Retail quirk: an emptied stack reads its node at guest address 4; natively an empty stack leaves by button exit.
  if (path == nullptr) {
    return exitByButton();
  }
  const int32_t nodeIndex = path->currentNodeIdx;
  if (nodeIndex == -1 && local) {
    return exitByButton();
  }
  model::modelInst_s* model = path->pathAvatar->_model.draw;
  if (model == nullptr || gl::glModelGetDbVertexPath(model) == nullptr) {
    return exitByButton();
  }
  state->nextNodeIdx = nodeIndex;
  const int32_t tag = actor->_pinata.tag;
  bool objType9 = path->pathAvatar->objectInstance.tag == kPathAvatarObjTag;
  if (tag == kTagNoFloorTestA || tag == kTagNoFloorTestB) {
    objType9 = true;
    state->disableFloorHitTest = 1;
  }
  const uint32_t pathFlags = body->pinataBody.hit.ignoreMask | kBodyPathFlagsSet;
  body->pinataBody.hit.ignoreMask = objType9 ? (pathFlags | kBodyPathFlagObjType9) : (pathFlags & ~kBodyPathFlagObjType9);
  entityStatePinataPath_meUpdateNextNodeSafePos(state, path, body, actor);
  if (local && entityBodyPinataPathSetOccupied(actor, body, 1) == 0) {
    PopTopPathIfLocal(body, true);
    return exitByButton();
  }

  // The exit position.
  avatarInst_s* pathAvatar = path->pathAvatar;
  if (support::supportPinataTagClassify(pathAvatar->_pinata.tag) == kTagClassExitTarget) {
    FindExitPos(state, path, pathAvatar);
  } else {
    state->exitPos = {};
  }

  // The anims.
  state->walkAnim = AnimOrFallback(actorBody, params->walkAnim, kLabelWalk);
  state->runAnim = AnimOrFallback(actorBody, params->runAnim, kLabelWalk);
  state->tiptoeAnim = AnimOrFallback(actorBody, params->tiptoeAnim, kLabelWalk);
  state->jumpAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, kLabelJump);
  if (state->jumpAnim == nullptr) {
    state->jumpAnim = state->walkAnim;
  }
  state->standAnim = AnimOrFallback(actorBody, params->standAnim, kLabelStand);
  state->turnLeftAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, params->turnLeftAnim);
  state->turnRightAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, params->turnRightAnim);
  if (state->turnLeftAnim != nullptr && state->turnRightAnim != nullptr) {
    state->turnLeftInToAnim = AnimJoined(actorBody, params->turnLeftAnim, kPostfixInto);
    state->turnRightInToAnim = AnimJoined(actorBody, params->turnRightAnim, kPostfixInto);
    state->turnLeftOutOfAnim = AnimJoined(actorBody, params->turnLeftAnim, kPostfixOutOf);
    state->turnRightOutOfAnim = AnimJoined(actorBody, params->turnRightAnim, kPostfixOutOf);
    state->enableTurning = 1;
  } else {
    state->enableTurning = 0;
  }

  // The start, transitions, speeds and the mode.
  state->startForward = {};
  state->startWantedAbsoluteAngle = 0.0f;
  state->standTransition = params->standTransition;
  state->standQuickTransition = params->standQuickTransition;
  body->pinataBody._netsync.isStateTransitionSet = 0;
  actorBody->_input.mainStickTranslationMode = 1;
  actorBody->_input.subStickTranslationMode = 1;
  const uint32_t type = state->movementType;
  state->turnRate = stats::statsActorMovementGetTurnRate(movement, static_cast<int32_t>(type), glide);
  float defaultSpeed = 0.0f;
  switch (type) {
    case 1:
      defaultSpeed = movement->runTime.speeds.walk.defaultWalk;
      break;
    case 2:
      defaultSpeed = movement->runTime.speeds.swim.defaultWalk;
      break;
    case 3:
      defaultSpeed = movement->runTime.speeds.climb.defaultWalk;
      break;
    case 4:
      defaultSpeed = movement->db.fly.walkSpeed;
      break;
    default:
      break;
  }
  state->defaultSpeed = defaultSpeed;
  entityBodyPinataGetMovementAnimSpeeds(body, state->movementType, kAnimSpeedGait, glide, &state->animSpeedMin, &state->animSpeedMax);
  support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 0);
  entityStatePinataPath_meSetModeX(state, body, kPathModeStart);
  state->exitStateTransition = kTransitionStandAfterPath;
  return 1;
}

}  // namespace
DETIP_NATIVE(sub_82424D18, meInstConstruct);

namespace {

// The state's anim set on the body, anim style 0.
void PlayAnim(entityStatePinataPathInst_s* state, actor::actorBodyInst_s* body, const anim::animTableEntry_s* entry) {
  state->currentAnimStyle = 0;
  actor::actorBodyAnimSetAnimFromTableEntry(body, entry);
}

// A turn anim played, the state then turning.
void PlayTurnAnim(entityStatePinataPathInst_s* state, actor::actorBodyInst_s* body, const anim::animTableEntry_s* entry) {
  PlayAnim(state, body, entry);
  state->isTurning = 1;
}

}  // namespace

// entityStatePinataPath_meSetModeX(state, body, mode): the path state moved to `mode`, leaving the old mode first
// (following stops by playing "moveoutof" when the body has one, a turn ends by taking the current rotation as wanted
// at the path's end, a jump stops adding the velocity's height to the position) and entering the new one (its anim
// set, or the mode it leads to taken in turn until one sticks). The exit modes hand the exit transition to the body
// and pick the next state.
void entityStatePinataPath_meSetModeX(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, int32_t mode) {
  actor::actorBodyInst_s* actorBody = ActorBody(body);
  int32_t old = state->mode;
  if (old == mode) {
    return;
  }
  do {
    // Leaving the current mode.
    switch (state->mode) {
      case kPathModeFollow:
        if (mode != kPathModeMoveInto && actor::actorBodyAnimGetAnimTableEntry(actorBody, kAnimMoveOutOf) != nullptr) {
          state->nextWantedMode = mode;
          mode = kPathModeMoveOutOf;
        } else {
          state->jumpIsAirborne = 0;
          BodyFlag(body, kPathFlagOnPathMove) = 0;
        }
        break;
      case kPathModeTurnInTo:
      case kPathModeTurnOutOf:
      case kPathModeTurn:
        if (mode == kPathModeEndOfPath) {
          state->wantedRotQuat = state->currentRotQuat;
        }
        state->isTurning = 0;
        break;
      case kPathModeJump:
        BodyFlag(body, kPathFlagOnPathMove) = 0;
        support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 0);
        break;
      default:
        break;
    }

    // Entering the new one.
    state->mode = mode;
    switch (mode) {
      case kPathModeMoveInto: {
        const anim::animTableEntry_s* entry = actor::actorBodyAnimGetAnimTableEntry(actorBody, kAnimMoveInto);
        if (entry != nullptr) {
          actor::actorBodyAnimSetAnimFromTableEntry(actorBody, entry);
          return;
        }
        mode = kPathModeFollow;
        break;
      }
      case kPathModeFollow:
        if (old != kPathModeMoveInto && actor::actorBodyAnimGetAnimTableEntry(actorBody, kAnimMoveInto) != nullptr) {
          mode = kPathModeMoveInto;
          break;
        }
        BodyFlag(body, kPathFlagOnPathMove) = 1;
        state->currentAnimStyle = kAnimStyleWalk;
        actor::actorBodyAnimSetAnimFromTableEntry(actorBody, state->walkAnim);
        return;
      case kPathModeMoveOutOf: {
        const anim::animTableEntry_s* entry = actor::actorBodyAnimGetAnimTableEntry(actorBody, kAnimMoveOutOf);
        if (entry != nullptr) {
          if (BodyFlag(body, kPathFlagCanFly) != 0) {
            BodyFlag(body, kPathFlagCanFly) = 0;
            state->setBranchEndBodyFlag = 1;
          }
          actor::actorBodyAnimSetAnimFromTableEntry(actorBody, entry);
          return;
        }
        mode = state->nextWantedMode;
        break;
      }
      case kPathModeEndOfPath:
      case kPathModePause:
      case kPathModeHide:
        PlayAnim(state, actorBody, state->standAnim);
        return;
      case kPathModeStop:
        return;
      case kPathModeTurnInTo: {
        const anim::animTableEntry_s* entry = state->turnLeft != 0 ? state->turnLeftInToAnim : state->turnRightInToAnim;
        if (entry != nullptr) {
          PlayTurnAnim(state, actorBody, entry);
          return;
        }
        entityStatePinataPath_meSetModeX(state, body, kPathModeTurn);
        state->isTurning = 1;
        return;
      }
      case kPathModeTurnOutOf: {
        const anim::animTableEntry_s* entry = state->turnLeft != 0 ? state->turnLeftOutOfAnim : state->turnRightOutOfAnim;
        if (entry != nullptr) {
          PlayTurnAnim(state, actorBody, entry);
          return;
        }
        mode = kPathModeEndOfPath;
        break;
      }
      case kPathModeTurn:
        PlayTurnAnim(state, actorBody, state->turnLeft != 0 ? state->turnLeftAnim : state->turnRightAnim);
        return;
      case kPathModeJump:
        state->jumpIsAirborne = 0;
        support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 1);
        BodyFlag(body, kPathFlagOnPathMove) = 1;
        PlayAnim(state, actorBody, state->jumpAnim);
        return;
      case kPathModeFallOffPath:
        state->exitStateTransition = BodyFlag(body, kPathFlagFallOff) != 0 ? kTransitionStandAfterPath : kTransitionHop;
        [[fallthrough]];
      case kPathModePushState:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
        mode = kPathModeChangeState;
        state->popPath = 1;
        break;
      case kPathModeDone:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
        mode = kPathModeChangeState;
        break;
      case kPathModeButtonExit:
        mode = kPathModePushState;
        state->exitStateTransition = kTransitionButtonExit;
        break;
      case kPathModeChangeState:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
        actor::actorBodyRotationSetZeroWantedRotButKeepYaw(actorBody);
        state->state.wantedStateId = entityStatePinataPath_meGetStateFromTransition(state, state->exitStateTransition);
        return;
      default:
        return;
    }
    old = state->mode;
  } while (old != mode);
}
DETIP_NATIVE(sub_82424880, entityStatePinataPath_meSetModeX);

namespace {

// The current rotation set to the avatar's yaw alone, and taken as wanted too.
void SnapRotationToYaw(entityStatePinataPathInst_s* state, avatarInst_s* actor) {
  mlRot_s pyr;
  avatar::avatarRotGetPYR(actor, &pyr);
  pyr.r = 0.0f;
  pyr.p = 0.0f;
  ml::mlQuatFromRotPYR(&state->currentRotQuat, &pyr);
  state->wantedRotQuat = state->currentRotQuat;
}

// fsel as a clamp: value, or limit when value - limit (rounded to single) is negative or not a number.
double AtLeast(double value, double limit) {
  return static_cast<double>(static_cast<float>(value - limit)) >= 0.0 ? value : limit;
}

double AtMost(double value, double limit) {
  return static_cast<double>(static_cast<float>(value - limit)) >= 0.0 ? limit : value;
}

// entityStatePinataPath_meSetRotation(state, actor): the current rotation turned toward the wanted one: slerped by a
// fraction that grows with the angle left (less on the node types 3 and 8, a quarter on type 1), the step's pitch,
// yaw and roll each limited by a rate times the frame's length, all five times slower close to the next node. At the
// end of the path (when the body hovers) and on a jump at a branch of type 2 or 12 it snaps to the avatar's yaw
// instead; the turn modes leave it alone.
void entityStatePinataPath_meSetRotation(entityStatePinataPathInst_s* state, avatarInst_s* actor) {
  const double step = actor->_timer.secs;
  switch (state->mode) {
    case kPathModeEndOfPath:
      if (BodyFlag(ActorEntityBodyOf(actor), kPathFlagHovering) != 0) {
        SnapRotationToYaw(state, actor);
        return;
      }
      break;
    case kPathModeTurnInTo:
    case kPathModeTurnOutOf:
    case kPathModeTurn:
      return;
    case kPathModeJump: {
      entityBodyPinataPath_s* path = TopPath(ActorEntityBodyOf(actor));
      const db::dbVertexPath_s* vertexPath = VertexPathOf(path->pathAvatar);
      const int32_t kind = static_cast<int32_t>(NodeBranchType(vertexPath, NodeAt(vertexPath, path->currentNodeIdx)));
      if (kind == 2 || kind == 12) {
        SnapRotationToYaw(state, actor);
        return;
      }
      break;
    }
    default:
      break;
  }

  const int32_t nodeType = static_cast<int32_t>(state->currentNode->pathType);
  double pitchLimit = static_cast<float>(step * static_cast<double>(kPitchRate));
  double rollLimit = static_cast<float>(step * static_cast<double>(kRollRate));
  if (nodeType == 3 || nodeType == 5 || nodeType == 1) {
    pitchLimit = static_cast<float>(step * static_cast<double>(kSlowPitchRate));
  }
  const double turn = static_cast<float>(static_cast<double>(state->turnRate) * step);
  const double minTurn = kMinTurnRate;
  const double yawRange = static_cast<double>(static_cast<float>(minTurn - turn)) >= 0.0 ? minTurn : turn;
  double yawLimit = ml::mlMap(state->wantedSpeedFraction, kYawFractionLow, kYawFractionHigh, 0.1f, static_cast<float>(yawRange));
  mlQuat* current = &state->currentRotQuat;
  mlQuat* wanted = &state->wantedRotQuat;
  const double dot = math::mathQuatDot(current, wanted);
  const double angle = math::mlTrigACos(static_cast<float>(std::fabs(dot)));
  const double turned = std::fabs(static_cast<double>(static_cast<float>(angle * static_cast<double>(kOneOverPi))));
  double fraction;
  if (nodeType == 8 || nodeType == 3) {
    fraction = static_cast<float>(turned) * kMinTurnRate + 1.0f;
    fraction = static_cast<float>(fraction * static_cast<double>(0.1f));
  } else {
    fraction = static_cast<float>(turned) * kYawFractionLow + 1.0f;
    const float scale = nodeType == 1 ? 0.25f : g_slerpScale;
    fraction = static_cast<float>(fraction * static_cast<double>(scale));
  }
  if (state->distToNextNode < kCloseToNode) {
    pitchLimit = static_cast<float>(pitchLimit * static_cast<double>(kMinTurnRate));
    rollLimit = static_cast<float>(rollLimit * static_cast<double>(kMinTurnRate));
    yawLimit = static_cast<float>(yawLimit * static_cast<double>(kMinTurnRate));
    fraction = 0.1f;
  }
  const double t = static_cast<double>(static_cast<float>(fraction - static_cast<double>(1.0f))) >= 0.0 ? static_cast<double>(1.0f) : fraction;

  // The step the slerp takes, as pitch, yaw and roll relative to the current rotation, each limited.
  mlQuat slerped;
  mlQuat stepQuat;
  mlQuat inverse;
  mlQuat normalised;
  mlRot_s pyr;
  math::mathQuatSlerp(current, wanted, &slerped, static_cast<float>(t));
  math::mathQuatConjugate(current, &inverse);
  math::mathQuatNormalize(&slerped, &slerped);
  math::mathQuatMul(&inverse, &slerped, &stepQuat);
  math::mathQuatNormalize(&stepQuat, &normalised);
  ml::mlQuatGetRotPYR(&normalised, &pyr);
  const double pitch = AtLeast(pyr.p, -pitchLimit);
  const double yaw = AtLeast(pyr.y, -yawLimit);
  const double roll = AtLeast(pyr.r, -rollLimit);
  pyr.p = static_cast<float>(AtMost(pitch, pitchLimit));
  pyr.y = static_cast<float>(AtMost(yaw, yawLimit));
  pyr.r = static_cast<float>(AtMost(roll, rollLimit));
  ml::mlQuatFromRotPYR(&stepQuat, &pyr);
  math::mathQuatMul(current, &stepQuat, current);
  math::mathQuatNormalize(current, current);
}

}  // namespace
DETIP_NATIVE(sub_82426470, entityStatePinataPath_meSetRotation);

namespace {

// entityStatePinataPath_meTurn(state, actor, body): the turn on the spot. In the turn modes the look at follows the
// wanted direction (the into anim at its end giving way to the turn, the out of anim to the path's end); a turn ends
// (out of anim) once the avatar faces past the start's angle or within 0.1 of it. Outside a turn, with turning enabled
// and the next node far enough, a turn starts (into anim) when the wanted direction, flattened onto the avatar's up
// plane, is more than 60 degrees off its forward; its side and axis are kept. Without a next node (or at the path's
// current node) a turn in progress ends at the path's end.
void entityStatePinataPath_meTurn(entityStatePinataPathInst_s* state, avatarInst_s* actor, entityBodyPinataInst_s* body) {
  entityBodyPinataPath_s* path = TopPath(body);
  mlVec lookDirection;
  mlRot_s pyr;
  bool turning = false;
  avatar::avatarRotGetPYR(actor, &pyr);
  ml::mlQuatMultVec(&state->wantedRotQuat, &kForwardVector, &lookDirection);
  switch (state->mode) {
    case kPathModeTurnInTo:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataPath_meSetModeX(state, body, kPathModeTurn);
      }
      entityStatePinataPath_meSetTurnLookAt(state, actor, &lookDirection);
      turning = true;
      break;
    case kPathModeTurnOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataPath_meSetModeX(state, body, kPathModeEndOfPath);
      }
      entityStatePinataPath_meSetTurnLookAt(state, actor, &lookDirection);
      return;
    case kPathModeTurn:
      turning = true;
      entityStatePinataPath_meSetTurnLookAt(state, actor, &lookDirection);
      break;
    case kPathModeJump:
      return;
    default:
      break;
  }
  const int32_t nextNode = body->_pathMovement.nextNodeIdx;
  if (nextNode == -1 || (path != nullptr && nextNode == path->currentNodeIdx)) {
    if (turning) {
      entityStatePinataPath_meSetModeX(state, body, kPathModeEndOfPath);
    }
    return;
  }
  if (state->enableTurning == 0) {
    return;
  }
  mlMtx44 matrix;
  ml::mlMtxRotationPYR(&matrix, &pyr);
  const mlVec forward = Row(matrix, 2);
  if (turning) {
    const float along = Dot(forward, state->startForward);
    const float start = state->startWantedAbsoluteAngle;
    const bool past = along < start;
    const bool close = !(std::fabs(along - start) > kTurnDoneMargin);
    if (past || close) {
      entityStatePinataPath_meSetModeX(state, body, kPathModeTurnOutOf);
    }
    return;
  }

  // The wanted direction with its part along the avatar's up axis taken out, then normalised (the look direction when
  // nothing is left).
  const mlVec up = Row(matrix, 1);
  mlVec flat = lookDirection - up * Dot(lookDirection, up);
  ml::mlVecNormalizeOr(&flat, &flat, &lookDirection);
  const float ahead = Dot(flat, forward);
  const bool wide = ahead < kTurnStartCosine;
  const float reach = body->pinataBody.actorBody.actor->scale.z * body->pinataBody.actorBody.radius + kSlowDownRate;
  if (state->distToNextNode < reach || !wide) {
    return;
  }
  state->startWantedAbsoluteAngle = ahead;
  state->turnLeft = Dot(flat, Row(matrix, 0)) > 0.0f ? 1u : 0u;
  state->startForward = forward;
  entityStatePinataPath_meSetModeX(state, body, kPathModeTurnInTo);
}

}  // namespace
DETIP_NATIVE(sub_824268F0, entityStatePinataPath_meTurn);

namespace {

// The walk and run anim speeds of a movement type (1 to 4) in the stats: the default walk and run, the swim's, the
// climb's (both) and the fly's walk and chase speeds.
float StatsWalkAnimSpeed(const stats::statsActorMovement_s& movement, uint32_t type) {
  switch (type) {
    case 1:
      return movement.runTime.speeds.walk.defaultWalk;
    case 2:
      return movement.runTime.speeds.swim.defaultWalk;
    case 3:
      return movement.runTime.speeds.climb.defaultWalk;
    default:
      return movement.db.fly.walkSpeed;
  }
}

float StatsRunAnimSpeed(const stats::statsActorMovement_s& movement, uint32_t type) {
  switch (type) {
    case 1:
      return movement.runTime.speeds.walk.defaultRun;
    case 2:
      return movement.runTime.speeds.swim.defaultRun;
    case 3:
      return movement.runTime.speeds.climb.defaultWalk;
    default:
      return movement.db.fly.chaseSpeed;
  }
}

// entityStatePinataPath_meUpdateCurrentAnimation(state, body, kind): the walk or run anim and its speed. The body runs
// when its urgency (scaled by its speed modifier) is above 1 (except on branch kinds 2, 6, 7 and 12 for avatars of tag
// class 0); the anim's speed maps the avatar's ground speed from the type's anim speed range onto the body's. The anim
// changes only once the change timer runs out and the state is not jumping or turning. The anim's cycle time is set
// from the mapped speed, and the body's turning circle radii from the movement type's data.
// Retail quirk: a movement type above 4 maps with a stack word the original never sets, and a movement type other than
// 1 and 2 with turning circle data reads its radius limit from guest address 8; natively both are 0.
void entityStatePinataPath_meUpdateCurrentAnimation(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, int32_t kind) {
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  const float scale = SpeedScale(actor);
  const float speed = LengthXZ(actor->velocity);
  state->changeAnimTimer -= actor->_timer.secs;
  const bool mayChange = !(state->changeAnimTimer > 0.0f) && state->jumpIsAirborne == 0 && state->isTurning == 0 && state->currentAnimStyle != 0;
  const double fraction = support::supportPinataActorStateMovementGetUrgencyBasedOnModifier(ActorBody(body), body->urgency, entityBodyPinataGetSpeedModifier(body));
  const bool slowKind = kind == 2 || kind == 12 || kind == 6 || kind == 7;
  const bool run = fraction > 1.0f && !(actor->_pinata.tagClass == 0 && slowKind);
  const uint32_t movement = state->movementType;
  const stats::statsActorMovementAnimSpeeds_s& ranges = body->currentSpeeds;
  constexpr double kUnsetStackWord = 0.0;
  double inA;
  double inB;
  double outA;
  double outB;
  uint32_t style;
  if (!run) {
    double low;
    double high;
    switch (movement) {
      case 0: low = ranges.turn.turnAnimSpeedMin; high = ranges.turn.turnAnimSpeedMax; break;
      case 1: low = ranges.walk.walkAnimSpeedMin; high = ranges.walk.walkAnimSpeedMax; break;
      case 2: low = ranges.swim.walkAnimSpeedMin; high = ranges.swim.walkAnimSpeedMax; break;
      case 3: low = ranges.climb.walkAnimSpeedMin; high = ranges.climb.walkAnimSpeedMax; break;
      case 4: low = 1.0f; high = 1.0f; break;
      default: low = kUnsetStackWord; high = kUnsetStackWord; break;
    }
    const float animSpeed = movement - 1 <= 3 && stats != nullptr ? StatsWalkAnimSpeed(stats->movement, movement) : 0.0f;
    const float scaled = animSpeed * scale;
    inA = static_cast<float>(scaled * low);
    inB = static_cast<float>(scaled * high);
    outA = low;
    outB = high;
    style = kAnimStyleWalk;
  } else {
    double low;
    double high;
    switch (movement) {
      case 1: low = ranges.walk.runAnimSpeedMin; high = ranges.walk.runAnimSpeedMax; break;
      case 2: low = ranges.swim.runAnimSpeedMin; high = ranges.swim.runAnimSpeedMax; break;
      case 3: low = ranges.climb.walkAnimSpeedMin; high = ranges.climb.walkAnimSpeedMax; break;
      case 4: low = 1.0f; high = 1.0f; break;
      default: low = kUnsetStackWord; high = kUnsetStackWord; break;
    }
    const float animSpeed = movement - 1 <= 3 && stats != nullptr ? StatsRunAnimSpeed(stats->movement, movement) : 0.0f;
    const float scaled = animSpeed * scale;
    const float spread = static_cast<float>(high - low);
    const float over = static_cast<float>(fraction - 1.0f);
    inB = static_cast<float>(scaled * high);
    inA = static_cast<float>(scaled * low);
    outA = low;
    outB = spread * over + static_cast<float>(low);
    style = kAnimStyleRun;
  }
  state->wantedAnimStyle = style;
  const float mapped = ml::mlMap(speed, static_cast<float>(inA), static_cast<float>(inB), static_cast<float>(outA), static_cast<float>(outB));
  const uint32_t wantedStyle = state->wantedAnimStyle;
  actor::actorBodyInst_s* actorBody = ActorBody(body);
  if (wantedStyle != state->currentAnimStyle && mayChange) {
    state->changeAnimTimer = 1.0f;
    state->currentAnimStyle = wantedStyle;
    if (wantedStyle == kAnimStyleWalk) {
      actor::actorBodyAnimSetAnimFromTableEntry(actorBody, state->walkAnim);
    } else if (wantedStyle == kAnimStyleRun) {
      actor::actorBodyAnimSetAnimFromTableEntry(actorBody, state->runAnim);
    }
  }
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(actor);
  anim::animMixer_s* mixer = actor->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0, cycle / mapped);
  }
  const uint32_t movementNow = state->movementType;
  if (movementNow == kMovementFly || movementNow == kMovementClimb) {
    return;
  }
  const uint32_t styleNow = state->currentAnimStyle;
  if (styleNow == 0) {
    return;
  }
  turningcircle::turningCircleInst_s* circles = body->_turningCircle.circles;
  float radius;
  float limit;
  if (circles == nullptr) {
    radius = kDefaultRadius;
    limit = kDefaultMaxRadius;
  } else {
    const turningcircle::turningCircleRadius_s* entry = turningcircle::turningCircleGetRadiusData(circles, static_cast<int32_t>(movementNow), static_cast<int32_t>(styleNow));
    radius = turningcircle::turningCircleGetRadiusForAnim(entry, mapped);
    const turningcircle::turningCircleRadius_s* limits = movementNow == kMovementWalk ? &circles->walk : (movementNow == kMovementSwim ? &circles->swimslow : nullptr);
    limit = limits != nullptr ? limits->radius[0] : 0.0f;
  }
  body->_turningCircle.currentRadius = radius;
  body->_turningCircle.smallestRadius = std::min(radius, limit);
}

}  // namespace
DETIP_NATIVE(sub_82427268, entityStatePinataPath_meUpdateCurrentAnimation);

namespace {

// The steps a moving mode runs after its path step: the turn (when the mode turns), the rotation, the body bend and
// the anim.
void MoveSteps(entityStatePinataPathInst_s* state, avatarInst_s* actor, entityBodyPinataInst_s* body, int32_t kind, bool turn) {
  if (turn) {
    entityStatePinataPath_meTurn(state, actor, body);
  }
  entityStatePinataPath_meSetRotation(state, actor);
  entityStatePinataPath_meSetBodyBend(state, actor);
  entityStatePinataPath_meUpdateCurrentAnimation(state, body, kind);
}

}  // namespace

// entityStatePinataPathPreAnim(state, pad): the path state's step. The time in the state and the actor's body
// odometers move on; a remote pinata in the exit modes skips the node checks, any other needs a top path with a
// current node, else it leaves by button exit (returning 0), and leaves too when the node takes less than its least
// path size. The torso cylinder comes from the avatar's torso volume, the state is updated from the pad, and the mode
// runs: following, pausing, turning and jumping the path, the move into and out of anims, and the exit modes handing
// over. Returns 1 when the node was checked.
uint32_t entityStatePinataPathPreAnim(entityStatePinataPathInst_s* state, pad::padInfo_s* pad) {
  entityBodyPinataInst_s* body = BodyOf(state);
  entityBodyPinataPath_s* path = TopPath(body);
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  state->state.time += actor->_timer.secs;
  pinataactor::pinataactorBodyInst_s* actorBody = pinataactor::PinataBodyOf(actor::ActorOf(actor)->body.get());
  const mlVec& velocity = actorBody->actorBody._move.deltaLast;
  const float distance = Length(velocity);
  actorBody->distanceTravelled += distance;
  actorBody->distanceTravelledSinceLastRomance += distance;
  actorBody->distanceTravelledSinceLastFight += distance;

  uint32_t checked = 0;
  const db::dbVertexPath_s* vertexPath = nullptr;
  bool checkNode = true;
  if (state->mode >= kPathModeButtonExit) {
    checkNode = !pinataactor::IsLocal(actor);
  }
  if (checkNode) {
    if (path == nullptr || path->pathAvatar == nullptr || path->currentNodeIdx == -1) {
      entityStatePinataPath_meSetModeX(state, body, kPathModeButtonExit);
      return 0;
    }
    vertexPath = VertexPathOf(path->pathAvatar);
    const db::dbVertexPathNode_s* node = NodeAt(vertexPath, path->currentNodeIdx);
    state->currentNode = node;
    if (state->minPathSize > static_cast<int32_t>(node->size)) {
      entityStatePinataPath_meSetModeX(state, body, kPathModeButtonExit);
    }
    checked = 1;
  }

  // The torso volume is a sphere record; the original takes its centre's height (+24) as the cylinder's height.
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(actor, kVolumeTorso, 0, 1, 1);
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  if (volume != nullptr) {
    state->torsoCylinderHeight = reinterpret_cast<const avatar::avatarVolumeUnitSphere_s*>(volume)->centre.y;
    model::modelInst_s* model = actor->_model.draw;
    const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    // The avatar's volume unit is the db's model volume record.
    state->torsoCylinderRadius = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &actor->_mtx.basis, pose, &state->torsoCylinderCentre);
  }
  entityStatePinataPath_meUpdateState(state, pad);
  BodyFlag(body, kPathFlagOnPath) = 0;
  const int32_t mode = state->mode;
  if (mode == kPathModeJump) {
    const bool airborne = (body->pinataBody.actorBody._flag.bitArray.base[5] & 2) != 0;
    if (state->jumpIsAirborne != 0) {
      if (airborne) {
        entityStatePinataPath_meSetModeX(state, body, kPathModeFollow);
      }
    } else if (!airborne) {
      state->jumpIsAirborne = 1;
    }
  } else if (mode == kPathModeStop) {
    body->_pathMovement.nextNodeIdx = -1;
  }

  // The branch kind of the path's current node (read through the path whatever it is). Retail quirk: a remote pinata in
  // the exit modes with no top path reads it through guest address 0; natively the kind is 0 then.
  int32_t kind = 0;
  if (path != nullptr && path->pathAvatar != nullptr && path->currentNodeIdx != -1) {
    const db::dbVertexPath_s* nodes = VertexPathOf(path->pathAvatar);
    kind = static_cast<int32_t>(NodeBranchType(nodes, NodeAt(nodes, path->currentNodeIdx)));
  }
  switch (state->mode) {
    case kPathModeStart:
      entityStatePinataPath_meSetModeX(state, body, kPathModeEndOfPath);
      break;
    case kPathModeMoveInto:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataPath_meSetModeX(state, body, kPathModeFollow);
      }
      break;
    case kPathModeFollow:
    case kPathModeEndOfPath:
    case kPathModeStop:
    case kPathModeHide:
      entityStatePinataPath_mePathMain(state, body->urgency);
      MoveSteps(state, actor, body, kind, true);
      break;
    case kPathModeMoveOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        if (state->nextWantedMode == kPathModeHide && state->setBranchEndBodyFlag != 0) {
          state->setBranchEndBodyFlag = 0;
          BodyFlag(body, kPathFlagCanFly) = 1;
        }
        entityStatePinataPath_meSetModeX(state, body, state->nextWantedMode);
      }
      break;
    case kPathModePause: {
      if (std::bit_cast<uint32_t>(state->pauseTimer) != 0) {  // the original tests the word, so -0 counts
        const float left = state->pauseTimer - actor->_timer.secs;
        state->pauseTimer = std::max(left, 0.0f);
      }
      if (!(state->pauseTimer > 0.0f)) {
        entityStatePinataPath_meSetModeX(state, body, kPathModeEndOfPath);
      }
      MoveSteps(state, actor, body, kind, true);
      break;
    }
    case kPathModeTurnInTo:
    case kPathModeTurnOutOf:
      entityStatePinataPath_meTurn(state, actor, body);
      break;
    case kPathModeTurn:
      entityStatePinataPath_meCalculateRotateAndVel(state, actor, path, &body->_pathMovement, 1.0f);
      MoveSteps(state, actor, body, kind, true);
      break;
    case kPathModeJump:
      entityStatePinataPath_mePathMain(state, kJumpPathSpeed);
      MoveSteps(state, actor, body, kind, false);
      break;
    case kPathModePushState:
    case kPathModeFallOffPath:
    case kPathModeDone:
    case kPathModeButtonExit:
      entityStatePinataPath_meSetModeX(state, body, kPathModeChangeState);
      break;
    default:
      break;
  }
  return checked;
}
DETIP_NATIVE(sub_82425840, entityStatePinataPathPreAnim);

namespace {

// The modes the post anim step moves the pinata on in: all but moving into or out of the path, the turns, and the
// modes from push state on.
bool PostAnimMovesOn(int32_t mode) {
  switch (mode) {
    case kPathModeMoveInto:
    case kPathModeMoveOutOf:
    case kPathModeTurnInTo:
    case kPathModeTurnOutOf:
    case kPathModeTurn:
    case kPathModePushState:
    case kPathModeFallOffPath:
    case kPathModeDone:
    case kPathModeButtonExit:
    case kPathModeChangeState:
      return false;
    default:
      return true;
  }
}

// meInstPostAnim(state): after the animation, the anim's root rotation is folded into the current rotation, which the
// actor takes. Then, in the modes that follow the path, the next node index catches up with the movement's (its safe
// position redone), the branch's gravity pulls the actor, and the pinata moves on to the next node once it passed the
// current one, came close enough to the next, or can no longer turn to reach it.
void meInstPostAnim(actor::actorStateInst_s* inst) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  mlQuat* currentRot = &state->currentRotQuat;
  entityBodyPinataInst_s* body = BodyOf(state);
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  entityBodyPinataPath_s* path = TopPath(body);
  entityBodyPinataPathMovement_s* movement = &body->_pathMovement;

  const uint32_t branchCurve = state->branchCurveModifier;
  float turnLimit = SpeedScale(actor);
  float lengthScale = 1.0f;
  if (!(state->mode < kPathModeChangeState)) {
    return;
  }

  mlRot_s pyr;
  anim::animMixer_s* mixer = actor->_anim.mixer;
  if (mixer != nullptr && anim::animMixerIsStreamRotDataPresent(mixer, 0) != 0) {
    mlQuat delta;
    anim::animMixerGetDeltaRot(mixer, &pyr);
    ml::mlQuatFromRotPYR(&delta, &pyr);
    math::mathQuatMul(currentRot, &delta, currentRot);
    math::mathQuatNormalize(currentRot, currentRot);
  }
  mlQuat normalized;
  math::mathQuatNormalize(currentRot, &normalized);
  ml::mlQuatGetRotPYR(&normalized, &pyr);
  avatar::avatarRotSetPYR(actor, &pyr);
  actor::actorBodyInst_s* rotation = actor::ActorOf(actor)->body;
  if (rotation != nullptr) {
    actor::actorBodyRotationClearWantedRotation(rotation);
  }

  if (path == nullptr || path->pathAvatar == nullptr) {
    return;
  }
  const db::dbVertexPath_s* vertexPath = VertexPathOf(path->pathAvatar);
  if (vertexPath == nullptr || !PostAnimMovesOn(state->mode)) {
    return;
  }
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  if (path->pathAvatar == nullptr || path->currentNodeIdx == -1) {
    return;
  }
  const int32_t nextIndex = state->nextNodeIdx;
  if (nextIndex == -1) {
    return;
  }
  const int32_t movementNext = movement->nextNodeIdx;
  if (nextIndex != movementNext && movementNext != -1) {
    state->nextNodeIdx = movementNext;
    entityStatePinataPath_meUpdateNextNodeSafePos(state, path, body, actor);
  }

  mlVec safe = state->nextNodeSafePos;
  const avatar::avatarVertexPathNode_s* nodePos = avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, path->currentNodeIdx);
  const avatar::avatarVertexPathNode_s* nextPos = avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, state->nextNodeIdx);
  entityStatePinataPath_meApplyBranchGravity(state, &nodePos->position, &position);

  // A pinata stuck short of the next node: past the fudge ticks, a safe position within reach of its height drops to
  // it; before them, each tick it spends near the node in the air counts.
  const int32_t fudgeTicks = state->fudgeTicks;
  if (static_cast<uint32_t>(fudgeTicks) > static_cast<uint32_t>(kFudgeTicksMax)) {
    const float reach = state->torsoCylinderRadius * kFudgeRadiusScale + kFudgeRadiusBias;
    if (std::fabs(safe.y - position.y) < reach) {
      safe.y = position.y;
      lengthScale = kLevelledScale;
    }
  } else if (state->mode != kPathModeEndOfPath && (body->pinataBody.actorBody._flag.bitArray.base[5] & 2) != 0) {
    if (DistanceSq(safe, position) < kFudgeNearSq) {
      state->fudgeTicks = fudgeTicks + 1;
    }
  }

  const mlVec segment = safe - nodePos->position;
  mlVec forward;
  ml::mlQuatMultVec(currentRot, &kForwardVector, &forward);
  turnLimit *= body->_turningCircle.smallestRadius;
  const float passed = LengthSq(segment) * lengthScale;

  // On a curving branch, the more the forward axis leans off the node's plane (the up vector's part of the right axis
  // taken out), the larger the turn limit, at least the torso radius times 0.2.
  if (state->branchCurveModifier != 0) {
    mlVec rightAxis;
    ml::mlQuatMultVec(currentRot, &kRightVector, &rightAxis);
    const mlVec& nextUp = nextPos->direction;
    const mlVec plane = nextUp - rightAxis * Dot(nextUp, rightAxis);
    const float lean = 1.0f - Dot(forward, plane);
    const float bend = std::min(std::max(kMinBend, lean + kMinBend), 1.0f) * state->torsoCylinderRadius;
    turnLimit = std::max(turnLimit, bend);
  }

  const float required = support::supportActorMoveCalculateRequiredTurningCircle(actor, &safe, 0.0f, 0);
  const int32_t movementNode = movement->nextNodeIdx;
  if (movementNode == -1) {
    return;
  }
  float width = 0.0f;
  if (HasModelWidth(actor)) {
    width = std::fabs(ModelWidth(actor) * actor->_model.scale.z * actor->scale.z);
  }
  const float reach = width * kWidthReachScale + kReachBase;
  const float along = Dot(position - nodePos->position, segment);
  const bool ahead = along > passed;
  const float farReach = reach * kReachBase;
  const float toSafeSq = DistanceSq(safe, position);
  const bool withinFarReach = ahead && toSafeSq < farReach * farReach;

  bool moveOn;
  if (passed < kPassedFraction) {
    moveOn = true;
  } else if (!withinFarReach && !(toSafeSq < reach * reach)) {
    // Out of reach: only a curving branch moves on, when the turn is out of reach and the point ahead is at the node.
    moveOn = branchCurve != 0 && required < turnLimit && DistanceSq(position + forward * width, safe) < 1.0f;
  } else {
    const db::dbVertexPathNode_s* node = NodeAt(vertexPath, movementNode);
    if (node->pathType == kNodeTypeJumpEnd && node->type == kNodeKindJump && node->tierTransitionNodePtr == nullptr) {
      moveOn = true;
    } else if (!(along < kBehindNode) && ahead) {
      moveOn = true;
    } else {
      moveOn = required < turnLimit;
    }
  }
  if (moveOn) {
    entityStatePinataPath_meMoveToNextNode(state, path, movement, vertexPath);
  }
}

}  // namespace
DETIP_NATIVE(sub_82425DE0, meInstPostAnim);

}  // namespace detip::native::entity
