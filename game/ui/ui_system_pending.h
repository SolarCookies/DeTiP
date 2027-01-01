#pragma once

// ui_system, native: what the ui system and the pinata ui system (stage 1 game/ui/ui_system.cpp and
// ui_system/ui_system_pinata.cpp) call that has no native version yet, declared only, each with the guest symbol it
// stands for. Declarations other pending headers already have are copied word for word.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::model {

struct modelInst_s;  // a model drawn (the guest's glModel_s)

}  // namespace detip::native::model

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

struct uiXuiKeystroke_s;  // XINPUT_KEYSTROKE (ui_xui_pinata_types.h)

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8): the object of a scene's id. (As in ui_game_pending.h.)
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiSystem_c::Draw(this, arg) (sub_822992E8): the xui system's scenes drawn.
void XuiSystem_c__Draw(uiXuiSystem_s* self, uint32_t arg);

// XuiProcessInput(keystroke) (rex_XuiProcessInput_826B2DE0): a pad keystroke handed to the UI.
void uiXuiProcessInput(const uiXuiKeystroke_s* keystroke);

// XuiTimersRun() (sub_826BA600): the UI's element timers run.
void uiXuiTimersRun();

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// XuiClass_Scene_Pinata__GetObjectFromHandle(handle) (sub_823D0940): the scene object of a handle. Native in
// entity_scenecontrol_pinata_frontend.cpp; copied from entity_scenecontrol_pinata_frontend.h, whose types header can not
// be included beside garden.h (both define kGuestLoadUnitSize).
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::platform::input {

// XInputGetKeystroke(user, flags, keystroke) (rex_XInputGetKeystroke_82B0A740): the next keystroke of a pad (flags 1:
// the pads, not the keyboard). 0 when there was one, else an error code (ERROR_EMPTY, ERROR_DEVICE_NOT_CONNECTED).
uint32_t GetKeystroke(uint32_t user, uint32_t flags, ui::uiXuiKeystroke_s* keystroke);

}  // namespace detip::native::platform::input

namespace detip::native::render {

struct renderTexture_s;  // a texture made at run time (the guest's D3DTexture)

// The render globals (0x83A560A8): the front buffer's users (+228, above 0 while nothing may show over the game), and
// the two words the first user clears (+232 and +236). Read and written inline. (As in ui_xui_ingame_border_pending.h.)
int32_t* renderGetFrontBufferUsers();

}  // namespace detip::native::render

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while something waits. (As in
// app_scene_pending.h.)
void videoMainUpdateUILoadingScreen();

}  // namespace detip::native::video

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelSetAllVisible(model, mtx, a, view) (sub_82224E18): every part of the model shown, from the eye at view. (As
// in fx_pending.h.)
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);

// glModelDrawOrtho(model, xy, rot, scale, pass) (sub_82225490, stage 1 game/gl/gl_model.cpp): the model drawn in the
// thread's orthographic camera at xy (0 to 1 across the output viewport), turned by rot (may be null) and scaled with
// the viewport's height, in the pass.
void glModelDrawOrtho(model::modelInst_s* model, const ml::mlVec2* xy, const ml::mlRot_s* rot, float scale, uint32_t pass);

}  // namespace detip::native::gl

namespace detip::native::live {

// The live user group's users (g_meLiveUserGroup at 0x82C4AC70, 72 bytes each): whether a user's slot is set (+16), and
// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30): the user's key in the session the key picks. (As in
// asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// ui_game_pending.h, which declares it in namespace ui.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// entity_strategy_pending_id08.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::game_event {

// gameEventCharacterTableInit(aid) (sub_824C9988, stage 1 game/game_event/game_event_character): a table of 270 rows
// (glMemAlloc) filled from the asset aid names.
void* gameEventCharacterTableInit(const uint8_t* aid);

}  // namespace detip::native::game_event

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and wcsncpy_s(dst, size, src, count) (sub_82ADE758): the guest CRT's.
// (As in app_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi
