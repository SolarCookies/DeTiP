#pragma once

// entity_scenecontrol_pinata_frontend, native: the frontend scene controller's functions other files may call (each
// marked with its guest symbol where it is defined; the callbacks, the message handler and the steps only its class
// table, its scenes and its popups reach are file local).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::ui {

struct uiStarMenu_s;

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// The XUI objects of a handle by their class (the class and its XuiScene base looked up on the first call).
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle);
ui::uiStarMenu_s* StarMenu__MeEnsureStarMenu(uint32_t handle);
void* CompetitionLobby__GetObjectFromHandle(uint32_t handle);

obj::objFunc_s* entitySceneControlPinataFrontendClassFuncGet();

// meSetFrontendMode(inst, mode): the frontend moves to a new mode.
void meSetFrontendMode(entitySceneControlPinataFrontendInst_s* inst, uint32_t mode);

// The frontend's events from its menus and lists: entitySceneControlPinataFrontendNotifyEx(inst, event) (1 to 29) and
// entitySceneControlPinataFrontendNotify(inst, handle, event) (the star menu's, from 0), and the cursor's navigation
// between the signposts. Each returns 1 (the navigation 1 when a neighbour is there).
int32_t entitySceneControlPinataFrontendNotifyEx(entitySceneControlPinataFrontendInst_s* inst, uint32_t event);
int32_t entitySceneControlPinataFrontendNotify(entitySceneControlPinataFrontendInst_s* inst, uint32_t handle, uint32_t event);
int32_t entitySceneControlPinataFrontendNotifyNavigation(entitySceneControlPinataFrontendInst_s* inst, uint32_t direction, ml::mlVec* pos);

// entitySceneControlPinataFrontendSignpostSelected(inst, signpost): a signpost chosen.
void entitySceneControlPinataFrontendSignpostSelected(entitySceneControlPinataFrontendInst_s* inst, avatar::avatarInst_s* signpost);

// The class's getter handed to the class table (native only, unmarked). The frontend saves nothing of its own.
void entitySceneControlPinataFrontendInstall();

}  // namespace detip::native::entity::scenecontrol
