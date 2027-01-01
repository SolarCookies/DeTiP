#pragma once

// entity_avatar_pinata_store, native: what the store's and the surface's files call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated word for word: the pinata avatar's from
// entity_avatar_pending.h (which is not included, since game/avatar/avatar_pending.h behind it clashes with
// game/support/support_pinata_msg.h), the scene slots from game/avatar/avatar_pending.h, the garden's store from
// entity_scenecontrol_pinata_store_pending.h and the XUI calls from entity_scenecontrol_pinata_frontend_pending.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

// The scene a scene slot in the state holds (the same five units, their type read as a state), null when none is; the
// active scene is in state 1. Inlined by the original. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

}  // namespace detip::native::app

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataStoreInst_s;  // the garden's store controller (entity_scenecontrol_pinata_store_types.h)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

struct gardenMain_s;  // a garden (stage 1 game/garden)

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's store controller (+0x4BE0, 19424). (As in entity_scenecontrol_pinata_store_pending.h.)
entity::scenecontrol::entitySceneControlPinataStoreInst_s* gardenMainGetStore(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::pinataavatar {

// The pinata avatar class (stage 1 game/pinataavatar/pinataavatar_class.cpp): pinataavatar_meGetSize(sizeInfo)
// (sub_82511DA0) and pinataavatarClassFuncInit(funcs) (sub_82511E18). (As in entity_avatar_pending.h.)
void pinataavatar_meGetSize(obj::objSizeInfo_s* sizeInfo);
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);

// _pinataavatarMessageHandler(avatar, msg) (sub_82513A08), pinataavatarInstTick(avatar) (sub_82516080) and
// pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in entity_avatar_pending.h.)
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with
struct uiXuiScene_s;   // an XuiClass_Scene instance

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8). Read inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiClass_Scene__Close(scene) (sub_82293290). (As in entity_scenecontrol_pinata_frontend_pending.h.)
void uiXuiSceneClose(uiXuiScene_s* scene);

}  // namespace detip::native::ui
