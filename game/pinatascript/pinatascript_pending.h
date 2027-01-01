#pragma once

// pinatascript, native: what the pinata script files call that has no native version yet. Declared only, with the
// guest symbol each stands for; each copies the declaration other pending headers already have where there is one.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cam {
struct camVirt_s;
}  // namespace detip::native::cam

namespace detip::native::pinatascript {
struct pinatascriptLabel_s;
}  // namespace detip::native::pinatascript

namespace detip::native::support {
struct supportPinataAvatarSweet_s;
}  // namespace detip::native::support

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::cutscene {

struct cutsceneStackNode_s;       // a playing cutscene (stage 1 game/cutscene)
struct cutsceneMainWorkspace_s;  // a scene's cutscenes (+3144 of the scene)

// cutsceneInstCreate(ws, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988), cutsceneInstFree(cutInst, ws)
// (sub_821F6CC8) and cutsceneInstTick(cutscene, camera, step) (sub_821F7130; nonzero once it ends). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws);
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);

// A cutscene's time (+48) and its length (+56). Read inline. (As in entity_scenecontrol_pinata_competition_pending.h.)
float cutsceneInstGetTime(const cutsceneStackNode_s* cutInst);
float cutsceneInstGetLength(const cutsceneStackNode_s* cutInst);

}  // namespace detip::native::cutscene

namespace detip::native::entity::scenecontrol {

// The script owner's checkpoint (+0xA0) and whether it has ticked (+0xE0). (As entity_scenecontrol_pinata_script.h
// declares them; its types can not be included beside this file's users.)
pinatascript::pinatascriptLabel_s* entitySceneControlPinataScriptOwnerGetCheckpoint(void* owner);
uint32_t entitySceneControlPinataScriptOwnerGetTicked(const void* owner);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// A sweet's data (its +3776, supportPinataAvatarSweet_s). (As in entity_avatar_pinata_sweet.h, native there.)
support::supportPinataAvatarSweet_s* entityAvatarPinataSweetGetSweetData(avatar::avatarInst_s* sweet);

}  // namespace detip::native::entity

namespace detip::native::ui {

struct uiXuiHandleManager_s;

// UiSystemPinata::GetGuideTextScene() (sub_825B6E78): the guide text scene, null while it is not open. Defined by
// ui_xui_ingame_journal_storymenu.cpp, declared in ui_xui_ingame_journal.h, which can not be included beside
// game_event_send.h yet. (As in ui_xui_ingame_journal.h.)
void* uiSystemPinataGetGuideTextScene();

// The bad profile state beside the ui game's hold count (the word at 0x83DC25E4). Written inline. (As in
// scene_main_pending.h.)
uint32_t* uiGameGetBadProfile();

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8): the object of a scene handle. (As in
// ui_xui_ingame_pending.h.)
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

}  // namespace detip::native::ui
