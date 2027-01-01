#pragma once

// scene, native: what the pinata path finding area of the scene module (scene_pinata_astar.cpp, scene_pinata_astar/,
// scene_pinata_imap.cpp, scene_pinata_imap/, scene_pinata_trigger.cpp) calls that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Declarations
// other pending headers already have are repeated here word for word.
//
// A few are not guest functions but fields the original reads inline in structures that have no native layout yet
// (the avatar's list nodes and flags); they are declared as accessors with the offset the original uses.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct scenePinataTrigger_s;  // a garden trigger (scene_pinata_astar_types.h)

}  // namespace detip::native::scene

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene (the scene workspace 0x83D26F70, +0xC60 unit, its
// +4), null without one. Read inline. (Also in imap_pending.h and others.)
appScene_s* appSceneGetActiveScene();

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. (Also in scene_pinata_pending.h and others.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in imap_pending.h and others.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarInstGetType (+136): the object definition an avatar was made from. Read inline. (Also in scene_obj_pending.h.)
uint32_t avatarInstGetType(const avatarInst_s* avatar);

// Whether the avatar has been taken out of its scene (+2336); an avatar with it set sets off no trigger. Read inline.
// (Also in scene_obj_pending.h and bif_pending.h.)
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);

// The avatar whose avatarListNode (+0x910, the scene's avatar list) is node, and the one whose subclass list node
// (+0x960, an actor's in the scene's actor list) is node. Inlined. (Also in scene_obj_pending.h and
// scene_misc_pending.h.)
avatarInst_s* avatarInstFromAvatarListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

}  // namespace detip::native::avatar

namespace detip::native::actor {

// actorInstAStarUnregister(actor) (sub_821A6538): the actor's path object taken off the A* graph. (As actor.h
// declares it.)
void actorInstAStarUnregister(avatar::avatarInst_s* actor);

}  // namespace detip::native::actor

namespace detip::native::support {

// supportPinataAStarAllActorsAffectAStar(scene, affect) (sub_8255F8A8): every actor of the scene's actor list put on
// the A* graph (affect 1) or taken off it.
void supportPinataAStarAllActorsAffectAStar(app::appScene_s* scene, uint32_t affect);

// supportPinataObjIsDecoy(avatar) (sub_8258D258). (Also in actor_mind_pending.h.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_SceneTriggerActivated(target, trigger, triggerAvatar, activatorAvatar) (sub_8258BE00): message
// 323 (scenePinataMsgTrigger_s) sent to target, when target and the trigger's avatar are both in a scene.
void supportPinataMsg_Send_SceneTriggerActivated(avatar::avatarInst_s* target, scene::scenePinataTrigger_s* trigger, avatar::avatarInst_s* triggerAvatar, avatar::avatarInst_s* activatorAvatar);

}  // namespace detip::native::support

namespace detip::native::pinatabg {

// pinatabgHasAStarSafetyHits(background) (sub_82516958): the A* safety bit (0x8000) when any of the background's tri
// hits has it.
uint32_t pinatabgHasAStarSafetyHits(avatar::avatarInst_s* background);

}  // namespace detip::native::pinatabg

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest
// CRT's. (Also in avatar_pending.h and others.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12): 2 and on while a save is loaded. Read inline. (Also in
// marker_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise
