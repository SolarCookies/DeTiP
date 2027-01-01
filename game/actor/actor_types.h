#pragma once

// actor, native (stage 2): the structures of the actor system (stage 1 game/actor/actor_types.h and the offsets the
// stage 1 actor files name) on host data. An actor is an avatar with a body, a mind and a strategy, and the objects
// those make: move controllers and states.
//
// Same names, fields and order as the guest structures (beta PDB names where they are known), little endian, every
// guest address a Ptr and every guest function pointer a Fn (core/native_ptr.h), so in 32 bit pointer mode the sizes
// and offsets are the guest's (checked at the end). Fields nobody has pinned yet are unknown_NN padding, NN being the
// guest offset.
//
// The actor instance is an avatar instance followed by the actor's own fields (guest +0x960 to +0xAA0). The avatar part
// is game/avatar's, so actorInst_s here is the actor's own part only and ActorOf (actor_support.h) finds it
// after the avatar part, at the size the avatar class reports. The actor parameters are laid out the same way
// (actorParams_s after the avatar's parameters). The body, mind, strategy, move and state objects are plain objects
// (objInst_s first) and are whole here.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/hit/hit_types.h"
#include "game/obj/obj_types.h"
#include "game/prim/prim_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;         // an avatar (game/avatar); an actor's instance starts with one
struct avatarFunc_s;         // the avatar class's function table, which actorFunc_s is
struct avatarThreadState_s;  // what an avatar's thread state capture fills

}  // namespace detip::native::avatar

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (padInfo_s): its kind at +8, its frames from +0x14

}  // namespace detip::native::pad

namespace detip::native::scene {

struct sceneRegion_s;         // an exclusion region of a scene; its tag at +0x20
struct scenePathObject_s;     // what an actor occupies the aStar grid with
struct sceneObjDrawParams_s;  // what an object is drawn with; its draw flags at +4

}  // namespace detip::native::scene

namespace detip::native::net {

// netDeadReckoningInst_s (stage 1 game/net/net_types.h): a pair of positions and the rate between them
// (netDeadReckoningInit 8224CFD8, netDeadReckoningUpdate 8224D138). Laid out here until game/net goes native; it holds
// no pointers, so its layout is the guest's in both pointer modes.
struct netDeadReckoningInst_s {
  ml::mlVec oldPos;
  ml::mlVec newPos;
  float interval;  // timer * interval is the way from oldPos to newPos, 0 to 1
  float timer;     // the time since the last update
};

static_assert(sizeof(netDeadReckoningInst_s) == 0x20);

}  // namespace detip::native::net

namespace detip::native::actor {

struct actorInst_s;
struct actorBodyInst_s;
struct actorMindInst_s;
struct actorMindGoal_s;
struct actorStrategyInst_s;
struct actorMoveInst_s;
struct actorStateInst_s;

// The actor classes' ids in the class table (objDefId_e). The body's is obj::kDefIdActorBody (6); the state's (9) and
// the move controller's (10) are in actor_body_types.h.
inline constexpr int32_t kDefIdActor = 5;
inline constexpr int32_t kDefIdActorMind = 7;
inline constexpr int32_t kDefIdActorStrategy = 8;

// The functions of the class tables. An actor's functions take the actor as the avatar it is.
// The slots of the avatar's table are typed as game/avatar's avatarFunc_s has them.
using actorTickFunc = void (*)(avatar::avatarInst_s* actor);
using actorDrawFunc = int32_t (*)(avatar::avatarInst_s* actor, const scene::sceneObjDrawParams_s* params);
using actorPrePostDrawFunc = void (*)(avatar::avatarInst_s* actor, int32_t view);
using actorTeamDataDestructFunc = void (*)(avatar::avatarInst_s* actor);
using actorThreadStateCaptureFunc = void (*)(const avatar::avatarInst_s* actor, avatar::avatarThreadState_s* state);
using actorThreadStateSizeFunc = int32_t (*)();

using actorBodyPreAnimUpdateFunc = void (*)(actorBodyInst_s* body, pad::padInfo_s* pad);
using actorBodyPostAnimUpdateFunc = void (*)(actorBodyInst_s* body);
using actorBodyPostAnimBuildFunc = void (*)(actorBodyInst_s* body);
using actorBodyDrawFunc = void (*)(actorBodyInst_s* body, uint32_t flags);
using actorBodyResolveHitsFunc = uint32_t (*)(actorBodyInst_s* body);
using actorBodyGetOccupancyRadiusFunc = float (*)(actorBodyInst_s* body, ml::mlVec* position);

using actorMindTickFunc = void (*)(actorMindInst_s* mind, pad::padInfo_s* pad);
using actorMindGoalFunc = uint32_t (*)(actorMindInst_s* mind, actorMindGoal_s* goal);  // an actorMindGoal_Status_e
using actorMindReleaseGoalFunc = void (*)(actorMindInst_s* mind, actorMindGoal_s* goal);

using actorStrategyTickFunc = void (*)(actorStrategyInst_s* strategy);
using actorStrategyChangeFunc = void (*)(actorStrategyInst_s* strategy, uint32_t id, uint32_t otherId);  // the previous id, or the next
using actorStrategyUpdateTargetInRegionFunc = void (*)(actorStrategyInst_s* strategy, scene::sceneRegion_s* region, avatar::avatarInst_s* target);

using actorMovePreAnimFunc = void (*)(actorMoveInst_s* move, pad::padInfo_s* pad);
using actorMovePostAnimFunc = void (*)(actorMoveInst_s* move);

using actorStatePreAnimFunc = void (*)(actorStateInst_s* state, pad::padInfo_s* pad);
using actorStatePostAnimFunc = void (*)(actorStateInst_s* state);
using actorStateDrawFunc = void (*)(actorStateInst_s* state, uint32_t flags);

// actorFunc_s: the actor class's table, an avatarFunc_s with the same slots (actorClassFuncInit, 821A5BC8, fills it
// after avatarClassFuncInit). The slots past draw are the avatar's own; the actor leaves them as the avatar sets them.
struct actorFunc_s {
  obj::objFunc_s obj;
  Fn<actorTickFunc> tick;  // the avatar's tickX
  Fn<actorDrawFunc> draw;
  Fn<actorPrePostDrawFunc> preDraw;
  Fn<actorPrePostDrawFunc> postDraw;
  Fn<actorTeamDataDestructFunc> teamDataDestruct;
  Fn<actorThreadStateCaptureFunc> threadStateCapture;
  Fn<actorThreadStateSizeFunc> threadStateSize;
};

// actorBodyFunc_s: the body class's table (actorBodyClassFuncInit, 821A1580).
struct actorBodyFunc_s {
  obj::objFunc_s obj;
  Fn<actorBodyPreAnimUpdateFunc> preAnimUpdate;
  Fn<actorBodyPostAnimUpdateFunc> postAnimUpdate;
  Fn<actorBodyPostAnimBuildFunc> postAnimBuild;
  Fn<actorBodyDrawFunc> draw;
  Fn<actorBodyResolveHitsFunc> resolveHits;
  Fn<actorBodyResolveHitsFunc> resolveHitsDisabled;
  Fn<actorBodyGetOccupancyRadiusFunc> getOccupancyRadius;
};

// actorMindFunc_s: the mind class's table (actorMindClassFuncInit, 821A7B98).
struct actorMindFunc_s {
  obj::objFunc_s obj;
  Fn<actorMindTickFunc> tick;
  Fn<actorMindGoalFunc> achieveGoal;
  Fn<actorMindGoalFunc> initialiseGoal;
  Fn<actorMindReleaseGoalFunc> releaseGoal;
};

// actorStrategyFunc_s: the strategy class's table (actorStrategyClassFuncInit, 821BED30).
struct actorStrategyFunc_s {
  obj::objFunc_s obj;
  Fn<actorStrategyTickFunc> tick;
  Fn<actorStrategyChangeFunc> initialiseStrategy;  // (strategy, id, previousId)
  Fn<actorStrategyChangeFunc> releaseStrategy;     // (strategy, id, nextId)
  Fn<actorStrategyUpdateTargetInRegionFunc> updateTargetInRegion;
};

// actorMoveFunc_s: a move controller class's table (actorMoveClassFuncInit, 821BCD28).
struct actorMoveFunc_s {
  obj::objFunc_s obj;
  Fn<actorMovePreAnimFunc> preAnim;
  Fn<actorMovePostAnimFunc> postAnim;
};

// actorStateFunc_s: a body state class's table (actorStateClassFuncInit, 821BE4E0).
struct actorStateFunc_s {
  obj::objFunc_s obj;
  Fn<actorStatePreAnimFunc> preAnim;
  Fn<actorStatePostAnimFunc> postAnim;
  Fn<actorStateDrawFunc> draw;
};

// actorDraw_s: how an actor is drawn (actorDraw_Serialise, 821A5D80; 4 bytes).
struct actorDraw_s {
  Ptr<avatar::avatarInst_s> hideIfViewedThrough;
};

// actorRegion_s: the exclusion regions of an actor (actorRegion_Serialise, 821BE308; 28 bytes).
struct actorRegion_s {
  Ptr<scene::sceneRegion_s> boundingRegion;
  Ptr<scene::sceneRegion_s> setupExclusionRegion;    // the one it was set up in
  Ptr<scene::sceneRegion_s> currentExclusionRegion;  // the one it is in, or null
  ml::mlVec lastSafePosition;
  uint32_t lastSafeLocked;
};

// The values of an actor's virtual pad after the pad itself.
inline constexpr uint32_t kVPadValueCount = 32;

// actorVPad_s: an actor's virtual pad (_vpad; actorVPadSetPad 821BFBB8, _actorInstConstruct 821A5DD8).
struct actorVPad_s {
  Ptr<pad::padInfo_s> pad;  // its kind at +8: 1 local, 2 remote, 3 multiplayer, 4 every pad
  float values[kVPadValueCount];  // 5.0 to start with
};

// actorNetSync_s: an actor's net sync state (_netsync; _actorInstConstruct 821A5DD8, the actor_netsync files).
struct actorNetSync_s {
  uint32_t syncState;  // set once an update has been executed
  net::netDeadReckoningInst_s deadReckoning;  // its timer is the time since the last update
  uint32_t manual;     // the values below are to be fed to the pad once
  float manualSticks[4];  // the two sticks, x and y each
  uint32_t manualButtons;
  float manualTriggers[2];
  uint32_t updateFlags;   // a state was asked for by an update; cleared by the next
  uint32_t updateValue;   // the state an update asked for (the update's +0x50)
};

// actorInst_s: an actor's own fields, guest +0x960 to +0xAA0, after its avatar part (offsets from actorInst_Serialise,
// 821A65A8, and the actor files). An actor is 2720 bytes on the guest (actorClass_meGetSize, 821A5B50).
struct actorInst_s {
  ds::dsLinkedListNode_s actorListNode;  // +0x960 in the scene's actor list (+1648 of the scene)
  Ptr<actorStrategyInst_s> strategy;     // +0x968
  Ptr<actorMindInst_s> mind;             // +0x96C
  Ptr<actorBodyInst_s> body;             // +0x970
  uint8_t unknown_974[4];                // +0x974
  actorDraw_s _draw;                     // +0x978
  actorRegion_s _region;                 // +0x97C
  actorVPad_s _vpad;                     // +0x998
  actorNetSync_s _netsync;               // +0xA1C
  ml::mlVec initialPosition;             // +0xA68 where the actor was put in the scene
  ml::mlRot_s initialRotation;           // +0xA74
  uint32_t cutSceneActive;               // +0xA80
  uint32_t type;                         // +0xA84 also what hits it ignores (1 .. 4); 1 and 4 for exclusion regions
  uint32_t basis;                        // +0xA88
  uint32_t flightModel;                  // +0xA8C
  uint32_t threat;                       // +0xA90
  uint32_t playerControlledSometimes;    // +0xA94
  uint32_t astarMarkAllAsOccupied;       // +0xA98 astar.markAllAsOccupied
  uint8_t unknown_A9C[4];                // +0xA9C
};

// The bytes of an assetId_s's text form in the parameter records (an aid_ name).
inline constexpr uint32_t kAidTextSize = 128;

// actorParams_s: an actor's own parameters, guest +0x1C8 to +0x3E8, after its avatarParams_s (_actorInstConstruct,
// 821A5DD8). The whole is 1000 bytes on the guest. Each part is made from the instance given (its parameters, a
// native object) or else from the aid_ asset named.
struct actorParams_s {
  uint32_t type;                       // +0x1C8 type, basis, flightModel, threat: copied to the actor
  uint32_t basis;                      // +0x1CC
  uint32_t flightModel;                // +0x1D0
  uint32_t threat;                     // +0x1D4
  char strategyAid[kAidTextSize];      // +0x1D8
  Ptr<obj::objParams_s> strategyPtr;   // +0x258
  char mindAid[kAidTextSize];          // +0x25C
  Ptr<obj::objParams_s> mindPtr;       // +0x2DC
  char bodyAid[kAidTextSize];          // +0x2E0
  Ptr<obj::objParams_s> bodyPtr;       // +0x360
  uint8_t unknown_364[0x84];           // +0x364
};

// actorMindGoal_s: what every goal starts with (actorMindGoal_Serialise, 821A7DD0; 20 bytes). A goal's own fields
// follow (actor_mind_goal_types.h).
struct actorMindGoal_s {
  ds::dsLinkedListNode_s link;  // the mind's goal list
  uint32_t id;                  // actorMindGoalId_e
  uint8_t initialised;
  uint8_t PAD;
  uint8_t unknown_0E[2];
  float time;
};

// actorMindGoalData_s: a goal type's sizes (actorMindGoalData_Serialise, 821A7CE0).
struct actorMindGoalData_s {
  uint32_t structSize;
  uint32_t runtimeStructSize;
};

// The parameters the actor's net sync create messages unpack into: the generic head and the avatar's own create
// parameters, then the body's state id. Their sizes are the folded getters' (0x3C, 0x38 and 0x28); they hold no pointers,
// so their layouts are the guest's in both pointer modes.
struct actorNetSyncCreateParams_s {
  obj::objNetSyncCreateParams_s generic;
  uint8_t unknown_1C[0x1C];  // the avatar's create parameters
  uint32_t stateId;          // +0x38 set as the new body's initial state
};

struct actorNetSyncDOV1CreateParams_s {
  obj::objNetSyncCreateParams_s generic;
  uint8_t unknown_1C[0x18];  // the avatar's create parameters
  uint32_t stateId;          // +0x34
};

struct actorNetSyncDOV2CreateParams_s {
  obj::objNetSyncCreateParams_s generic;
  uint8_t unknown_1C[0x8];  // the avatar's create parameters
  uint32_t stateId;         // +0x24
};

// The messages (objMsg_e) the actor files read or send with a payload, as the actor's handlers read them (names
// proposed). Each starts with the obj module's header.

// 87: the actor told it is constructed, with its parameters and whether it was read from a stream.
struct actorMsgConstructed_s {
  obj::objMsg_s msg;
  Ptr<const obj::objParams_s> params;
  int32_t fromStream;
};

// 44: inserted into a scene.
struct actorMsgScene_s {
  obj::objMsg_s msg;
  Ptr<app::appScene_s> scene;
};

// 19 (an avatar pushed another off) and 20 (the same, forwarded to the other): the other avatar, the push and the hit's
// normal, the volume's switch id and the answer of a handler that refuses the push (as game/avatar's
// avatarMsgDeflected_s).
struct actorMsgDeflected_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> other;
  ml::mlVec push;
  ml::mlVec normal;
  uint16_t id;
  uint8_t unknown_22[2];
  uint32_t answer;
};

// 21 and 57 (two avatars linked), 154 and 160 (an actor's pad let go: the actor, and for 160 the scene).
struct actorMsgAvatars_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<avatar::avatarInst_s> other;
};

struct actorMsgPadReleased_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<app::appScene_s> scene;
};

// 40: back to the physical world with these masks, and the body's deflect mode.
struct actorMsgMasks_s {
  obj::objMsg_s msg;
  uint32_t hitMask;
  uint32_t surfaceMask;
  uint32_t deflectMode;
};

// 42: the actor's cylinder asked for, written to `cylinder` and answered with 1.
struct actorMsgGetCylinder_s {
  obj::objMsg_s msg;
  uint32_t answered;
  Ptr<prim::PrimCylinder_s> cylinder;
};

// 77: whether the actor keeps its height, answered at +4 (nonzero: it does not fall).
struct actorMsgAnswer_s {
  obj::objMsg_s msg;
  uint32_t answer;
};

static_assert(sizeof(actorMindGoalData_s) == 0x8);
static_assert(sizeof(actorNetSyncCreateParams_s) == 0x3C && sizeof(actorNetSyncDOV1CreateParams_s) == 0x38 && sizeof(actorNetSyncDOV2CreateParams_s) == 0x28);
static_assert(sizeof(actorNetSync_s) == 0x4C && offsetof(actorNetSync_s, manual) == 0x24 && offsetof(actorNetSync_s, updateFlags) == 0x44);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(actorMsgDeflected_s) == 0x28 && offsetof(actorMsgDeflected_s, id) == 0x20 && sizeof(actorMsgMasks_s) == 16);
static_assert(sizeof(actorMsgConstructed_s) == 12 && sizeof(actorMsgGetCylinder_s) == 12 && sizeof(actorMsgPadReleased_s) == 12);
static_assert(sizeof(actorMindGoal_s) == 0x14);
static_assert(sizeof(actorFunc_s) == 0xC0 && sizeof(actorBodyFunc_s) == 0xC0 && sizeof(actorMindFunc_s) == 0xB4);
static_assert(sizeof(actorStrategyFunc_s) == 0xB4 && sizeof(actorMoveFunc_s) == 0xAC && sizeof(actorStateFunc_s) == 0xB0);
static_assert(sizeof(actorDraw_s) == 4 && sizeof(actorRegion_s) == 28 && sizeof(actorVPad_s) == 0x84);
static_assert(sizeof(actorInst_s) == 0x140 && offsetof(actorInst_s, body) == 0x970 - 0x960 && offsetof(actorInst_s, _netsync) == 0xA1C - 0x960);
static_assert(offsetof(actorInst_s, initialPosition) == 0xA68 - 0x960 && offsetof(actorInst_s, type) == 0xA84 - 0x960);
static_assert(sizeof(actorParams_s) == 0x3E8 - 0x1C8 && offsetof(actorParams_s, bodyPtr) == 0x360 - 0x1C8);
#endif

}  // namespace detip::native::actor
