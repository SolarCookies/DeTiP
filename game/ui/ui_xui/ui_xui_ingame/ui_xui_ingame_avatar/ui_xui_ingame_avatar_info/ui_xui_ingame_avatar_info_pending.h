#pragma once

// ui_xui_ingame_avatar_info, native: what the avatar info card and its pages call that has no native version yet,
// other than the XUI side (ui_xui_ingame_avatar_xui_pending.h) and the avatar scenes' (ui_xui_ingame_avatar_pending.h,
// included). Declared only, with the guest symbol each stands for; fields of structures with no native layout yet are
// accessors with the offset the original reads.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "ml/ml_types.h"
#include "render/render_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::support {
struct supportPinataTimeCtrl_s;  // a time control (game/support)
}  // namespace detip::native::support

namespace detip::native::app {

// The garden clock of a scene (its pinata workspace +18944, that one's +2276, the float at +19964 of it): the seconds
// the garden has played. Read inline.
float appSceneGetGardenClock(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body (an actor's body, +2416 of the avatar)

// The body's flag byte at +1120 (set while the body is hidden). Read inline. (As in pinatajuice_pending.h.)
uint8_t entityBodyGetHidden(const entityBodyPinataInst_s* body);

// The body's fields the info pages read inline: the distance travelled (+1360), the medal (+4148, 1 to 3), the two
// tricks learnt (+4112 and +4116, 1 when learnt), the helper's working time control (+1308) and the colour displacement
// of its variant (+2948, below 0 for none).
float entityBodyGetDistanceTravelled(const entityBodyPinataInst_s* body);
int32_t entityBodyGetMedal(const entityBodyPinataInst_s* body);
int32_t entityBodyGetTrickLearnt(const entityBodyPinataInst_s* body, uint32_t trick);
support::supportPinataTimeCtrl_s* entityBodyGetTimeCtrl(entityBodyPinataInst_s* body);
int32_t entityBodyGetColourDisplacement(const entityBodyPinataInst_s* body);

}  // namespace detip::native::entity

namespace detip::native::game {

// The bytes of an aid text buffer.
inline constexpr uint32_t kAidTextChars = 128;

// gameAssetRefGetAidString(label, aidText) (sub_822214B0) and gameAssetRefGetAid(label, aid) (sub_822215D8). (As in
// entity_scenecontrol_misc_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// entity_scenecontrol_pinata_competition_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user. (As
// in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataactor {

// The pinata actor's accessories (its accessory workspace's list, +4392 of the avatar: pinataactorAccessory_s blocks),
// read inline; natively in pinataactor_accessory.cpp. (As in pinataactor_accessory.h.)
ds::dsList_s* pinataactorGetAccessoryList(const avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::player {

// The player workspace's just for fun flag (0x83DBED4C +52). Read inline. (As in
// entity_avatar_pinata_crate_pending.h.)
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::render {

// The renderer's resources let go (docs/native_renderer.md 3.3). (Release(TextureId) as in scene_main_pending.h.)
void Release(TextureId texture);

}  // namespace detip::native::render

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

// uiLocTextArgListInit() (sub_825B4F30, the glMemAlloc and dsList2ConstructX(list, 4, 3, 0) the callers inline),
// uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and uiLocTextArgListRelease(list) (sub_825B4F78). (As
// in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiLocTextPinataGetParsedTextFromOpenAsset(data, tag, name, args) (sub_825B5448) and uiLocTextGetText(aid, group,
// name) (sub_8228D9B8): a loc text's string filled with its arguments, and a loc text's string by its aid.
const char16_t* uiLocTextPinataGetParsedTextFromOpenAsset(const void* data, const char* tag, const char* name, uiLocTextArgList_s* args);
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);

// uiSetText(handle, text) (sub_82294B28): a control's text set. (As in
// entity_scenecontrol_pinata_competition_pending.h.)
int32_t uiSetText(uint32_t handle, const char16_t* text);

// The tab scene element's object (Xui::XuiTabSceneElement): its flags (+4, read and written inline) and GotoTab(object,
// page, a) (sub_826D15F8).
uint32_t uiXuiTabSceneElementGetFlags(const void* tabScene);
void uiXuiTabSceneElementSetFlags(void* tabScene, uint32_t flags);
void uiXuiTabSceneElementGotoTab(void* tabScene, uint32_t page, uint32_t a);

// XuiSystem_c::uiXuiSystemControlSetTexture_Obj(control, texture) (sub_82298680): a control shows an open texture.
// (As in ui_xui_ingame_competition_pending.h.)
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture);

}  // namespace detip::native::ui
