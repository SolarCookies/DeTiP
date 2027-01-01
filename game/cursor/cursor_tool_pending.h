#pragma once

// cursor_tool, native: what cursor_tool.cpp calls that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native. Signatures repeat the ones other pending
// headers already have.
//
// Fields the original reads or writes inline in structures of modules that are not native (the ui system and its
// handle manager, the tinker's tickets, a pad, the marker) are declared as accessors with the offset they stand for.
// The cursor's own pending declarations (the players, the marker's active token, the player stat query) are in
// cursor_pending.h, which this header includes.

#include <cstdint>

#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in cursor_cookiecutter_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::pad {

// The pad's index and setting it, through its class's slots at +0x104 and +0x108 (-1 for no index). (As in
// scene_misc_pending.h.)
int32_t padInfoGetPadIndex(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::ui {

struct uiButtonMenu_s;        // a ButtonMenu instance
struct uiXuiHandleManager_s;  // an XUI system's handle manager
struct uiXuiSystem_s;         // the XUI system

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8). Read inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// An XUI system's handle manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// The first id of a handle manager's button menu list (+0x1F4, the handle list of scene id 125: its +8 list, the list's
// +8 count and +4 ids; -1 when it has none or there is no list). Read inline.
uint32_t uiXuiHandleManagerGetFirstButtonMenuId(const uiXuiHandleManager_s* manager);

// ButtonMenu::GetObjectFromHandle(object) (sub_822C57D0). (As in entity_scenecontrol_pinata_frontend_pending.h.)
uiButtonMenu_s* uiButtonMenuGetObjectFromHandle(uint32_t object);

// A button menu's message handler (the slot at +104 of its class's table), given an obj message.
void uiButtonMenuMessage(uiButtonMenu_s* menu, obj::objMsg_s* msg);

// The cursor a new bag belongs to (MeUiSystemInst +480, 0x83DBD6A0), set when a bag tool is made. Written inline. (The
// bag reads it through uiSystemInstGetBagCursor, entity_avatar_pinata_bag_pending.h.)
void uiSystemInstSetBagCursor(cursor::cursorInst_s* cursor);

// The appearance asset name of a tinker's ticket (+260 of the tickets at 0x83D1F298, 440 bytes a ticket; the slot
// machine reads the same tickets' other fields). Read inline.
const char* uiGameShopTinkerGetTicketAppearance(uint32_t ticket);

}  // namespace detip::native::ui

namespace detip::native::cursor {

// The word the marker's gift ends with (+924; written by cursorMarkerSetGift in cursor_tool_bag_pending.h): the tinker's
// ticket of a crate the cursor tool places (cursorMarker_s.gift.extra). Read inline. (The tinker controller reads the
// same field directly.)
uint32_t cursorMarkerGetGiftExtra(const cursorMarker_s* marker);

}  // namespace detip::native::cursor
