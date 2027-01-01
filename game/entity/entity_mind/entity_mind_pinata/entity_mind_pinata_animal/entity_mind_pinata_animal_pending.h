#pragma once

// entity mind pinata animal, native: what the animal mind's files (class, gates, imap, initialise goal, inst, message,
// path ignore, release goal, sfx, stuck, tick, trapped) call that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the garden, a fence avatar, the
// stats past what game/stats names) are declared as accessors with the offset the original uses. Declarations other
// pending headers already have are repeated here word for word.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_pinata_target.h"  // scene::scenePinataTargetHandle_s
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. Stage 1 has no decompiled
// version of it.
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the object is this box's.
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// the guest CRT's own. (Also in obj_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (Also in stats_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::actor {

struct actorMindInst_s;
struct actorMindPinataMemory_s;
struct actorMindGoal_GenerateLandTarget_s;
struct actorMindGoal_LandAtPoint_Runtime_s;

}  // namespace detip::native::actor

namespace detip::native::stats {

struct statsActorAnimal_s;
struct statsActorCommon_s;
struct statsActorMovement_s;

}  // namespace detip::native::stats

namespace detip::native::garden {

struct gardenMain_s;

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0). Read inline. (Also in scene_pinata_pending.h and others.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's size (+4, an int; above 0 once the garden is made) and the perimeter's fixed half width (+28). Read
// inline.
int32_t gardenMainGetSize(const gardenMain_s* garden);

// The garden's largest size (+32) and half of it (+36, also in diggablesurface_pending.h). Read inline.
int32_t gardenMainGetMaxSize(const gardenMain_s* garden);

// The garden's fence (+19196): its panels at its +4 (also in scene_pinata_pending.h) and its posts at its +8. Read
// inline.
scene::scenePinataFencePanels_s* gardenMainGetFencePanels(const gardenMain_s* garden);
scene::scenePinataFencePosts_s* gardenMainGetFencePosts(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::support {

// supportPinataObjIsDecoy(avatar) (sub_8258D258) and supportPinataObjHasReactionTo(avatar, other, mask) (sub_8258D2E0).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);
uint32_t supportPinataObjHasReactionTo(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t mask);

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag, 46 for none. (Also in
// bif_pending.h and stats_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// The first tag of a class: the word for tagClass in the guest table at 0x820D3538 (IDA calls it ClassNamesLowerCase).
int32_t supportPinataTagClassFirstTag(int32_t tagClass);

// supportPinataSurfaceGetTagFromType, inlined: the surface tag of an A* surface type, the word for type in the guest
// table SurfaceTypeToTagTable (0x820D37B8, 27 surface types).
int32_t supportPinataSurfaceGetTagFromType(uint32_t type);

// supportPinataSurfaceGetTypeFromTag(tag) (sub_825A0318): the A* surface byte of a surface tag.
uint32_t supportPinataSurfaceGetTypeFromTag(uint32_t tag);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataActorStateMovementGetFlyRadius(avatar) (sub_825532B8): the radius the avatar flies around in.
float supportPinataActorStateMovementGetFlyRadius(avatar::avatarInst_s* avatar);

// supportPinataActorMindGoalAdd_GenerateLandTarget(mind, region, target, atHead, radius) (sub_82550B88): a goal that
// picks a landing spot of the region filter near the target whose handle target holds, at the head of the goals when
// atHead is set.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_GenerateLandTarget(actor::actorMindInst_s* mind, int32_t region, const Ptr<ds::dsHandleUnit_s>* target, uint32_t atHead, float radius);

// supportPinataAStarConfigureSurfaceCostAll(aStar, costs, movement, surface, tag, reluctant, avoided, allowed)
// (sub_82560540): the cost of one surface type for an actor's movement stats: free on the avoided surfaces, costly on
// the allowed ones, else by the actor's preference for the tag.
void supportPinataAStarConfigureSurfaceCostAll(astar::aStarInst_s* aStar, float* costs, const void* movement, uint32_t surface, int32_t tag, uint32_t tender, uint32_t blocked, uint32_t costly);

// supportPinataAStarApplySurfaceCostlyTransitions(aStar) (sub_8255F970): every costly surface transition marked both
// ways in the search's transition table, its transition cost set to 30.
void supportPinataAStarApplySurfaceCostlyTransitions(astar::aStarInst_s* aStar);

// supportPinataAStarRemoveGatesIfPathable(actor, a, b) (sub_8255EFC0): for a hungry animal whose stats let it path
// through gates, every gate put on its path ignore list and its mind's path ignore list ticked. Nonzero when it was.
uint32_t supportPinataAStarRemoveGatesIfPathable(avatar::avatarInst_s* actor, uint32_t a, float b);

// supportPinataAStarConvertSurfaceUnitsToNodes(scene, units) (sub_82560300): how many A* nodes a number of surface
// units covers.
uint32_t supportPinataAStarConvertSurfaceUnitsToNodes(app::appScene_s* scene, uint32_t units);

// supportPinataTrappedCalculateIsTrapped(aStarData, surfaceTable, layer, pos, min, max, radius, nodeListPtr)
// (sub_825A6020).
uint32_t supportPinataTrappedCalculateIsTrapped(const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t count, const ml::mlVec* centre, const ml::mlVec* min, const ml::mlVec* max, float radius, Ptr<astar::aStarNodeList_s>* nodeListPtr);

// supportPinataMsg_Send_ActorGetOutOfMyWay(target, actor, pos, radius, out) (sub_8258A8C8): message 573 asking the
// target to clear the way to pos; its answer returned, whether the target is blocked written to out.
uint32_t supportPinataMsg_Send_ActorGetOutOfMyWay(avatar::avatarInst_s* target, avatar::avatarInst_s* actor, const ml::mlVec* pos, float radius, uint32_t* out);

// supportPinataMsg_Send_CanBeTrampledByActor(target, actor) (sub_8258A5C0): whether the actor tramples the target.
uint32_t supportPinataMsg_Send_CanBeTrampledByActor(avatar::avatarInst_s* target, avatar::avatarInst_s* actor);

// supportPinataMemoryGetFirstMemory(mind, kind) (sub_82586E98) and supportPinataMemoryGetNextMemory(memory, kind)
// (sub_82586F08): the mind's memories of a kind, in order, null after the last.
actor::actorMindPinataMemory_s* supportPinataMemoryGetFirstMemory(actor::actorMindInst_s* mind, int32_t kind);
actor::actorMindPinataMemory_s* supportPinataMemoryGetNextMemory(actor::actorMindPinataMemory_s* memory, int32_t kind);

// meSendActionExecuteMessageWithTrigger(target, action, trigger, targetOnly, flag, secondPlayer) (sub_82588DB0):
// message 295 asking the target to run the action; the answer returned.
uint32_t meSendActionExecuteMessageWithTrigger(avatar::avatarInst_s* target, supportPinataActionExec_s* action, avatar::avatarInst_s* trigger, uint32_t targetOnly, uint32_t flag, uint32_t secondPlayer);

}  // namespace detip::native::support

namespace detip::native::entity {

// A fence avatar's own fields (entityAvatarPinataFence, stage 1 game/entity/entity_avatar; laid out by its module).
// Read inline.
garden::gardenMain_s* entityAvatarPinataFenceGetGarden(const avatar::avatarInst_s* fence);  // +2428 (0x97C)
// Whether the fence's stats say it is a gate: the stats unit at +0x9A4, its stats' +844 nonzero. Without stats the
// original reads guest memory near 0, which holds zero.
int32_t entityAvatarPinataFenceGetStatsIsGate(const avatar::avatarInst_s* fence);
int32_t entityAvatarPinataFenceGetState(const avatar::avatarInst_s* fence);            // +0xEC4: 3 or 6 while a gate stands open
uint32_t entityAvatarPinataFenceGetDir(const avatar::avatarInst_s* fence);             // +3788
const ml::mlVec* entityAvatarPinataFenceGetPos(const avatar::avatarInst_s* fence);     // +3792
uint32_t entityAvatarPinataFenceGetIsDouble(const avatar::avatarInst_s* fence);        // +3828
avatar::avatarInst_s* entityAvatarPinataFenceGetSubGate(const avatar::avatarInst_s* fence);  // +0xEF4

}  // namespace detip::native::entity

// Entity functions converted alongside: native in this pass by the other entity forks (their headers replace these
// declarations when they land).

namespace detip::native::actor {

struct actorMindFunc_s;
struct actorMindGoal_s;

}  // namespace detip::native::actor

namespace detip::native::entity {

struct entityBodyPinataInst_s;

// entityMindPinataBasicClassFuncInit(funcs) (sub_8239BD28): the basic pinata mind's table.
void entityMindPinataBasicClassFuncInit(actor::actorMindFunc_s* funcs);

// _entityMindPinataBasicInitialiseGoal(mind, goal) (sub_8239BDB0) and _entityMindPinataBasicReleaseGoal(mind, goal)
// (sub_8239C180): the basic pinata mind's goal start and release.
uint32_t _entityMindPinataBasicInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);
void _entityMindPinataBasicReleaseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

// _entityMindPinataAnimalAchieveGoal(mind, goal) (sub_82394150): the animal mind's goal step.
uint32_t _entityMindPinataAnimalAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal);

// entityBodyPinataSetLandTarget(body, handle) (sub_8238C5B0): the body's land target handle set to a copy of handle.
void entityBodyPinataSetLandTarget(entityBodyPinataInst_s* body, const scene::scenePinataTargetHandle_s* handle);

// scenePinataTargetGroupHandleValidate(targets, handle) (sub_82549488, stage 1 entity_body_pinata): the handle cleared
// when its target is gone (entityBodyPinataGetLandTarget inlines it).
uint32_t scenePinataTargetGroupHandleValidate(scene::scenePinataTargetWorkspace_s* targets, scene::scenePinataTargetHandle_s* handle);

}  // namespace detip::native::entity
