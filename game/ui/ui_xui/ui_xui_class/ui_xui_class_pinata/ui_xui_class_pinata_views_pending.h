#pragma once

// ui_xui_class_pinata views, native: what the experience bar's beads and wedges, the gamer picture and tag, the scrolly
// list and the avatar viewer call that has no native version yet (or whose native version sits in a header that can not
// be included beside these), declared only, with the guest symbol each stands for. Fields the original reads inline out
// of structures with no native layout yet are accessors, with the address or offset each stands for.
//
// The UI service calls these classes need beyond ui_xui_pending.h come first; they follow its convention (XuiFoo becomes
// ui::uiXuiFoo with the same arguments) and move there at consolidation.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::db {
struct dbModel_s;
}  // namespace detip::native::db

namespace detip::native::gpu {
struct D3DDevice;
}  // namespace detip::native::gpu

namespace detip::native::model {
struct modelInst_s;
}  // namespace detip::native::model

namespace detip::native::scenegraph {
struct scenegraphInst_s;
}  // namespace detip::native::scenegraph

namespace detip::native::pad {
struct padInfo_s;
}  // namespace detip::native::pad

namespace detip::native::stats {
struct statsCommon_s;
}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiXuiAvatarViewer_s;
struct uiXuiScrollyList_s;
struct IngameAlertsBar_s;

// ---------------------------------------------------------------------------------------------------------------------
// The UI service: calls not in ui_xui_pending.h yet
// ---------------------------------------------------------------------------------------------------------------------

// The UI service calls this group needs are in ui_xui_pending.h (uiXuiControlPlayVisualRangeEx, uiXuiControlClass,
// uiXuiDestroyBrush, uiXuiTimelineGetPlayState).

// ---------------------------------------------------------------------------------------------------------------------
// The XUI layer's other classes (the UI classes group's and the other UI groups')
// ---------------------------------------------------------------------------------------------------------------------

// XuiElementSetShow::SetShow(element, show) (sub_825C4018): the game's copy of the XDK's show helper. Native in
// ui_xui_ingame_competition_lobby_slot.cpp. (As in ui_xui_ingame_competition_lobby.h.)
void XuiElementSetShow(uiXuiHandle element, uint32_t show);

// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530, stage 1 ui_xui_system.cpp): the app scene the ui system
// plays its sounds in. (As in support_pinata_shop_pending.h.)
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// XuiSystem_c::uiXuiSystemImageElementSetTexture(element, texture) (sub_82298600, stage 1 ui_xui_system.cpp): an image
// element shows the texture. (As in ui_xui_ingame_avatar_xui_pending.h.)
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture);

// CXuiModule::XuiControlSetImagePath(handle, path) (sub_8229AC80, stage 1 ui_xui_system.cpp): the set source image
// message (2018) sent to the control's outer object. XuiSendMessage's result.
int32_t CXuiModule__XuiControlSetImagePath(uiXuiHandle handle, const char16_t* path);

// XuiTextElementSetText(element, text) (sub_82296100, stage 1 ui_xui_common_shared_video.cpp): the text element of the
// handle at `element` shows the text. (As in entity_avatar_pinata_houseblock_pending.h.)
void XuiTextElementSetText(uint32_t* element, const char16_t* text);

// XuiClass_Button_c (stage 1 ui_xui_class_button.cpp): XuiClass_Button_c::SetPressKey(button, key) (sub_8228EF90),
// and the fields the scrolly list sets on its arrows: the user it answers (+600), whether it answers only that user
// (+604) and whether a held key repeats (+528). Written inline.
struct uiXuiButton_s;
void XuiClass_Button_c__SetPressKey(uiXuiButton_s* button, uint32_t key);
void uiXuiButtonSetUser(uiXuiButton_s* button, uint32_t user);
void uiXuiButtonSetUsesUser(uiXuiButton_s* button, uint32_t usesUser);
void uiXuiButtonSetRepeats(uiXuiButton_s* button, uint32_t repeats);

// BagDisplay::SetButtonsEnabled(list, enable) (sub_825C3910, stage 1 ui_xui_ingame_bag_display.cpp): a scrolly list's
// items flag (+548) set and its two arrows enabled and shown or not.
void BagDisplay__SetButtonsEnabled(uiXuiScrollyList_s* list, uint32_t enable);

// XuiHTMLText::_MeClearTextureCache(html) (sub_825BDB60, stage 1 ui_xui_class_pinata_htmltext.cpp): the textures the
// html text holds let go. (As in ui_xui_ingame_experiencebar_pending.h.)
void XuiHTMLText___MeClearTextureCache(uiXuiHtmlText_s* html);
// The html control an html text draws into (+4116). Written inline. (As in ui_xui_ingame_experiencebar_pending.h.)
void uiXuiHtmlTextSetControl(uiXuiHtmlText_s* html, uiXuiHandle control);

// IngameAlertsBar__GetObjectFromHandle(handle) (sub_825B37D0, stage 1 ui_game.cpp). (As in
// ui_xui_ingame_journal_alerts_pending.h.)
IngameAlertsBar_s* IngameAlertsBar__GetObjectFromHandle(uiXuiHandle handle);

// uiGameCanShowAlerts() (sub_825B03C8, stage 1 ui_game.cpp). (As in ui_xui_ingame_journal_alerts_pending.h.)
uint32_t uiGameCanShowAlerts();

// The avatar viewer's own functions stage 1 has no decompiled version of (generated code there):
// XuiClassPinataAvatarViewer_c::_MeOnInit(this, data, handled) (sub_825B75E0: the render target made),
// _MeOnGhouliesTick(this, msg, handled) (sub_825B87C8: the avatar made once its bundles are in, ticked and drawn) and
// dtor(this) (sub_825B7548).
int32_t XuiClassPinataAvatarViewer_c___MeOnInit(uiXuiAvatarViewer_s* self, void* data, uint32_t* handled);
int32_t XuiClassPinataAvatarViewer_c___MeOnGhouliesTick(uiXuiAvatarViewer_s* self, uiXuiMessage_s* msg, uint32_t* handled);
void XuiClassPinataAvatarViewer_c__dtor(uiXuiAvatarViewer_s* self);

}  // namespace detip::native::ui

namespace detip::native::entity {

// XuiControlSetEnable2(control, enable) (sub_825C3F98): native in entity_avatar_pinata_slotmachine_display.cpp,
// declared in entity_avatar_pinata_slotmachine.h. (As in ui_xui_ingame_competition_pending.h.)
int32_t XuiControlSetEnable2(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::app {

// The pause state (appMainPauseWorkspace_s at 0x83D26F5C): its mode (+0, 2 paused). Read inline. (As in
// scene_main_pending.h.)
int32_t appMainGetPauseMode();

}  // namespace detip::native::app

namespace detip::native::render {

// The render globals (0x83A560A8): the front buffer's users (+228, above 0 while nothing may show over the game). Read
// inline. (As in ui_xui_ingame_experiencebar_pending.h.)
int32_t renderGetFrontBufferBusy();

// The render device (*0x83DBD520). Read inline. (As in cam_pending.h.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in support_pinata_service_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

// D3DXMatrixTranslation(out, x, y, z) (sub_82711A10, render_D3DXMatrixTranslation), D3DXMatrixMultiply(out, a, b)
// (sub_827113F0, render_D3DXMatrixMultiply) and D3DXMatrixInverse(out, determinant, m) (sub_82711658,
// render_mlMtxInverse). (As in cam_pending.h.)
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::live {

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0), liveSessionGroupUserIsSet(session, key) (sub_8223A208)
// and liveSessionGroupUserGetTag(session, key) (sub_8223A330). (As in scene_pinata_pending.h and the entity pending
// headers.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
const char16_t* liveSessionGroupUserGetTag(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::pad {

// The pad managers (g_padManager_Me at 0x83DBCC90, one of 16 bytes per padManagerPad_e): the info on top of a
// manager's stack (its list's last unit's pad, +0 and +4 of the manager), null while the stack is empty. Read inline.
padInfo_s* padManagerGetTopPad(uint32_t manager);

// A pad info's current frame (the page of its history, +0x14, that the history's current page word selects, 40 bytes
// each from +0x18): the buttons pressed this frame (+0) and the sub stick's x (+24). Read inline.
uint32_t padInfoGetCurrentPagePressed(const padInfo_s* pad);
float padInfoGetCurrentPageSubStickX(const padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::garden {

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is set.
// (As in entity_avatar_pinata_bag_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, unusedR6, tag, r8, r9, r10, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a pinata avatar of tag made. (As in
// entity_avatar_pinata_bag_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t unusedR6, int32_t tag, uint32_t r8, uint32_t r9, uint32_t r10, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h, which
// can not be included beside db_types.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0), and a model's model asset (+8) and
// scenegraph instance (+324), read inline. (As in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::db {

// A model asset's extents (the block at +28 of the model's runtime block at +16; null when absent), read inline: its
// bounding sphere's radius (+16; as in entity_avatar_pinata_seed_pending.h) and its bounding cylinder (+20 to +36: the
// offset's x, y and z, the height and the radius). avatar_pending.h has the extents' struct (dbExtent_s), which can not
// be included beside db_types.h.
const float* dbModelGetExtentBoundingSphereRadius(const dbModel_s* model);
const float* dbModelGetExtentBoundingCylinder(const dbModel_s* model);

}  // namespace detip::native::db

