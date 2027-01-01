#pragma once

// ui_xui_ingame_pip, native: what the pip file's scenes call that has no native version yet, or whose native header can
// not be included beside the party map's and the crate's headers (copied word for word, as noted). The party map's
// pending header (ui_xui_ingame_partymap_pending.h) and the crate send menu's (ui_xui_ingame_crate_sendmenu_pending.h)
// are included beside this one for the rest.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

struct uiXuiObject_s;
struct uiPhotosVisioncard_s;

}  // namespace detip::native::ui

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in support_pinata_service_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveUserGroupIsDefaultUserSignedInLive() (sub_8223EB58). (As in entity_avatar_pinata_slotmachine_pending.h.)
int32_t liveUserGroupIsDefaultUserSignedInLive();

// liveUserGroupGetSessionKey(user, key) (sub_8223EA30). (As in avatar_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

// The live user group's users (0x82C4AC70, 72 bytes a user): signed in (+16), the gamer tag (+28) and the xuid (+64).
// Read inline. (As in entity_avatar_pinata_home_pending.h, ui_xui_ingame_cheque.cpp and cursor_cookiecutter_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);
const char16_t* liveUserGroupGetName(uint32_t user);
uint64_t liveUserGroupGetXuid(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2) (rex_spawn_supportPinataCreateGeneralEx,
// 0x82575C30): a new pinata, or null. (As in cursor_camera_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::ui {

// XuiElementHasFocus (sub_826B2B88). (As in ui_xui_ingame_competition_pending.h.)
int32_t uiXuiElementHasFocus(uiXuiHandle element);

// XuiControlIsEnabled, the pip's copy (sub_8262EAD0, native in ui_xui_ingame_competition_options.cpp; as in
// ui_xui_ingame_competition.h, which brings the competition's types).
uint32_t XuiControlIsEnabled_8262EAD0(uiXuiHandle control);

// XuiElementSetShow(element, 0), the pip's copy (sub_8262EB10, native in ui_xui_ingame_competition_lobby_slot.cpp; as
// in ui_xui_ingame_competition_lobby.h).
int32_t XuiElementSetShowHidden(uiXuiHandle element);

// Xui::XuiElementGetBounds(element, width, height) (sub_823F1958, native in ui_xui_ingame_journal_entry.cpp; as in
// ui_xui_ingame_journal.h, which brings the journal's list stand ins).
int32_t XuiElementGetBounds(uiXuiHandle element, float* width, float* height);

// PhotosVisioncard::_MeRenderCode(this) (sub_8262B260): the encoded card (+548) drawn into the barcode's texture as
// rows of bars (meVisionDrawBarcode, whose quads are not native) and the barcode shown. Not decompiled yet.
void PhotosVisioncard___MeRenderCode(uiPhotosVisioncard_s* self);

// The scenes' copy of the pinata ui's short down sound (sub_825B6DF8) is in ui_xui_ingame_options_audio_pending.h.

}  // namespace detip::native::ui
