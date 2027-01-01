#pragma once

// actor mind and strategy, native: what the native mind and strategy files call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, the
// scene, a scene path object, a pad, the garden's ruffians) are declared as accessors with the offset the original
// uses. Declarations other pending headers already have are repeated here word for word.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/actor/actor_mind_goal.h"  // actorMindGoalAdd, meRemoveGoal, actorMindGoalListClear, meAllocateAndInitialiseGoal, actorMindGoalIdGetFromName, _actorMindAchieveGoal, _actorMindInitialiseGoal
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar (game/avatar, being converted alongside)

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

}  // namespace detip::native::pinatajuice

namespace detip::native::scene {

struct scenePathObject_s;  // what an actor occupies the aStar grid with

}  // namespace detip::native::scene

namespace detip::native::actor {

struct actorMindInst_s;
struct actorMindGoal_s;

}  // namespace detip::native::actor

namespace detip::native::avatar {

// The avatar's _timer.secs (+124), the step of the current tick. Read inline.
float avatarInstGetTimerSecs(const avatarInst_s* avatar);

// The avatar's scene (+248). Read inline.
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);

// The avatar's juice (+120), the pinatajuiceInst_s a pinata avatar keeps at its +2420. Read inline. (Also in
// requirements_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// The path object the avatar occupies the A* grid with (+908, _pathObject), null until it is inserted. Read and written
// inline. (Also in actor_pending.h.)
Ptr<scene::scenePathObject_s>* avatarInstGetPathObject(avatarInst_s* avatar);

// avatarPosGet(avatar, pos) (sub_821EBC08).
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// A path object's flags (+8, kPathObjectFlag*). Written inline.
uint32_t* scenePathObjectGetFlags(scenePathObject_s* pathObject);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's two words that lock every actor's strategy (+204, and +208 for an actor of type 2; which is 0 or 1).
// Read inline.
int32_t appSceneGetStrategyLock(const appScene_s* scene, uint32_t which);

}  // namespace detip::native::app

namespace detip::native::entity {

struct entitySceneControlPinataRuffianLists_s;  // the garden's ruffian lists (+19368 of the garden)
struct entitySceneControlPinataRuffianNode_s;   // a ruffian of the lists

}  // namespace detip::native::entity

namespace detip::native::garden {

// The garden's ruffian lists (+19368). Reached inline.
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::support {

// supportPinataObjIsDecoy(avatar) (sub_8258D258).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_ImpactInstantDestruction(target, from, pos) (sub_8258A0F8): message 456 sent to target, with
// from at +4, pos at +8 and the impact kind 8 at +16.
uint32_t supportPinataMsg_Send_ImpactInstantDestruction(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos);

}  // namespace detip::native::support

namespace detip::native::pad {

// A pad's link in its chain: the node at +0, its nextPtr the next pad's node (each at its pad's +0). Read inline.
// (Also in scene_misc_pending.h.)
ds::dsLinkedListNode_s* padInfoGetNode(padInfo_s* pad);

// The pad's own tick (the function at +0xFC of the pad) called with the pad.
void padInfoCallTick(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match, case sensitive. glStringCompareI(a, b)
// (sub_822271E0): 0 when they match in any case.
int32_t glStringCompare(const char* a, const char* b);
int32_t glStringCompareI(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strchr(string, character) (sub_82ADE630): the guest CRT's own.
char* strchr(char* string, int32_t character);

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar) (sub_823F7040): the node of a ruffian avatar, or null.
// (As game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h has it.)
entitySceneControlPinataRuffianNode_s* entitySceneControlPinataRuffiansGetRuffianNode(entitySceneControlPinataRuffianLists_s* lists, avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::scenecontrol
