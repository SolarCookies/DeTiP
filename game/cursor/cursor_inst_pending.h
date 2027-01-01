#pragma once

// cursor_inst, native: what the first part of cursor_inst.cpp (the class table, the parts, the modes, the garden
// limits, the offset, the tools opened and hot swapped, the owner, the controller, the look at and the draw) calls that
// has no native version yet. Declared only, with the guest symbol each stands for; they get their definitions when
// their modules go native. Signatures repeat the ones other pending headers already have, word for word, where one
// exists.
//
// Fields the original reads or writes inline in structures of modules that are not native (the garden's widths, the
// pad and the pad hardware's rumble workspace, the tutorial's words, the ui system, its handle manager and the button
// menu, the marker) are declared as accessors with the offset or address they stand for. The cursor's own pending
// declarations (the marker's mode, cursor, wedges, help mode, active token and carried avatar, the player keys, the
// garden's closest region) are in cursor_pending.h, which this header includes.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::hit {

struct HitResult_s;  // game/hit/hit_types.h

}  // namespace detip::native::hit

namespace detip::native::scene {

struct scenePathObject_s;  // game/scene/scene_region_types.h

// The scene's diggable surface avatar (the word at +1644 points 2400 bytes into it; null when the word is 0). Read
// inline. (As in cursor_cookiecutter_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::garden {

struct gardenShopBorder_s;  // the shop's border, a ShopBorder XUI scene (stage 1 game/ui)

// gardenShopGetShopBorder(garden) (sub_824E8AB0): the shop's border, null while it is down. (As game/garden/garden.h
// declares it; entity_scenecontrol_pinata_ruffians_pending.h and support_pinata_shop_pending.h return a word.)
gardenShopBorder_s* gardenShopGetShopBorder(gardenMain_s* garden);

// The garden's half width (the int at +8 of gardenMainWorkspace_s), the edge of its inner region along x and z. Read
// inline. (As in entity_mind_pinata_animal_achievegoal_pending.h.)
int32_t gardenMainGetHalfWidth(const gardenMain_s* garden);

// The garden's half widths the cursor may reach: with the default cursor or an open spade (+20, cursorLimitHalfWidth)
// and in birds eye (+36, gardenMaxHalfWidth). Read inline.
int32_t gardenMainGetCursorLimitHalfWidth(const gardenMain_s* garden);
int32_t gardenMainGetMaxHalfWidth(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::pad {

// The pad's user slot (its function at +264): the pad given to a user. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.) The user a pad's class reports (its function at +260 called with
// the pad). Called inline. (As in support_pinata_world_pending.h.)
void padInfoSetUser(padInfo_s* pad, uint32_t user);
uint32_t padInfoGetUser(padInfo_s* pad);

// The pad hardware's rumble workspace (padHardwareRumbleWorkspace_s at 0x82C4E5A0): a controller's count of users
// (+20 + 36 * controller, its meController_s.active), its two motor powers (+32 and +36 + 36 * controller, powerBass
// and powerTreble), and the word after the workspace (+156) that, set, leaves the counts alone. Read and written
// inline. (As in cursor_camera_pending.h.)
uint32_t* padHardwareRumbleGetControllerUsers(uint32_t controller);
float* padHardwareRumbleGetControllerPower(uint32_t controller);
uint32_t padHardwareRumbleGetLocked();

}  // namespace detip::native::pad

namespace detip::native::pinatabg {

// pinatabgClassHitTestMovingPoint(background, from, to, mask, ignoreMask, result) (sub_82516348): the move tested
// against the background's ground and models, to cut short at the hit; nonzero on a hit. (As in scene_obj_pending.h.)
uint32_t pinatabgClassHitTestMovingPoint(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result);

}  // namespace detip::native::pinatabg

namespace detip::native::traps {

// trapsManagerCanTrapBeBaited(trap) (sub_825AB618). (As in support_pinata_garden_pending.h.)
uint32_t trapsManagerCanTrapBeBaited(avatar::avatarInst_s* trap);

}  // namespace detip::native::traps

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::ui {

struct uiButtonMenu_s;         // a ButtonMenu instance
struct uiButtonMenuPanel_s;    // one of a button menu's two player panels (156 bytes from its +640)
struct uiXuiHandleManager_s;   // an XUI system's handle manager
struct uiXuiSystem_s;          // the XUI system
struct XuiButtonMenuProxy_s;   // the button menu's proxy (ButtonMenu +632), owned by the ingame button menu

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0). (As in
// entity_body_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset`. Read and written inline. (As in cursor_tool_bag_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8). Read inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// An XUI system's handle manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// The first id of a handle manager's button menu list (+0x1F4, the handle list of scene id 125: its +8 list, the list's
// +8 count and +4 ids; -1 when it has none or there is no list). Read inline. (As in cursor_tool_pending.h.)
uint32_t uiXuiHandleManagerGetFirstButtonMenuId(const uiXuiHandleManager_s* manager);

// ButtonMenu::GetObjectFromHandle(object) (sub_822C57D0). (As in entity_scenecontrol_pinata_frontend_pending.h.)
uiButtonMenu_s* uiButtonMenuGetObjectFromHandle(uint32_t object);

// uiGameGetButtonMenuProxy() (sub_825B38C0): the button menu's proxy, null without a button menu.
XuiButtonMenuProxy_s* uiGameGetButtonMenuProxy();

// A button menu proxy's menu handle (+0) and the XUI system it was made on (+4). Read inline.
uint32_t uiButtonMenuProxyGetHandle(const XuiButtonMenuProxy_s* proxy);
uiXuiSystem_s* uiButtonMenuProxyGetXuiSystem(const XuiButtonMenuProxy_s* proxy);

// A button menu's panel of the main cursor (+640) or the couch cursor (+796), and the action group a panel shows (its
// +64: the menu's +704 and +860). Read inline.
uiButtonMenuPanel_s* uiButtonMenuGetPanel(uiButtonMenu_s* menu, uint32_t couch);
uint32_t uiButtonMenuPanelGetGroup(const uiButtonMenuPanel_s* panel);

// ButtonMenu::_MeSetPanelPlayerAndState(menu, panel, user) (sub_825E7F68): the panel given to the pad user.
void ButtonMenu___MeSetPanelPlayerAndState(uiButtonMenu_s* menu, uiButtonMenuPanel_s* panel, uint32_t user);

}  // namespace detip::native::ui

namespace detip::native::cursor {

struct cursorCookieCutterAppearance_s;  // a garden cursor's wedge appearance (its colours first)

// cursorCookieCutterStepState(cursor, a) (sub_822C5388): the cookie cutter's state stepped on. Stage 1 decompiles it
// in game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.cpp. (As in cursor_cookiecutter_pending.h.)
void cursorCookieCutterStepState(cursorInst_s* cursor, uint32_t a);

// cursorCookieCutterFillAppearance(cursor, appearance) (sub_822C5010): the two wedge appearances of the cursor's key.
// (As in entity_scenecontrol_pinata_gardenparts_pending.h, which lays the 44 byte appearance out.)
void cursorCookieCutterFillAppearance(cursorInst_s* cursor, cursorCookieCutterAppearance_s* appearance);

// cursor_meDrawSprites(cursor) (sub_822C4AE8): the cursor's second draw pass, its own 2.5D sprites. Not decompiled in
// stage 1.
void cursor_meDrawSprites(cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// The marker (stage 1 cursor_marker.cpp and cursor_marker/): its functions and the fields the cursor reads, for the
// marker's agent to define over its native cursorMarker_s
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerInit(holder, cursor, scene, params) (sub_822DA110): a new marker for the cursor from its parameters (the
// cursor's own copy, cursorParams_s.markerParams); *holder set to it.
void cursorMarkerInit(Ptr<cursorMarker_s>* holder, cursorInst_s* cursor, app::appScene_s* scene, const char* params);

// cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30). (As in cursor_tool_bag_pending.h.)
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);

// cursorMarkerPickedUpAffectAStar(marker, carried, flagged, on) (sub_822E0298): with `on`, a path object made for the
// carried avatar so the A* routes round it; else that path object freed.
void cursorMarkerPickedUpAffectAStar(cursorMarker_s* marker, avatar::avatarInst_s* carried, uint32_t flagged, uint32_t on);

// cursorMarkerSetAppearance(marker, appearance, load) (sub_822DEAD0): the tokens' looks, sizes, styles and rings set
// from a tool's appearance.
void cursorMarkerSetAppearance(cursorMarker_s* marker, const cursorAppearance_s* appearance, uint32_t load);

// cursorMarker_meDrawAccessory(marker) (sub_822DFDF8) and cursorMarker_meDrawCrate(marker) (sub_822DFF28): the
// accessory drawn above the active token, and the carried crate above the second token.
void cursorMarker_meDrawAccessory(cursorMarker_s* marker);
void cursorMarker_meDrawCrate(cursorMarker_s* marker);

// A marker's busy word (+928), set while it may not let its cursor go. Read inline. (As in ui_xui_pinata_pending.h.)
int32_t cursorMarkerGetBusy(const cursorMarker_s* marker);

// The marker's menu open word (+832), whether its accessory shows (+976) and the scene of its star menu (+1028, -1
// while the star menu is shut). Read inline.
int32_t cursorMarkerGetMenuOpen(const cursorMarker_s* marker);
int32_t cursorMarkerGetAccessoryShown(const cursorMarker_s* marker);
int32_t cursorMarkerGetStarMenuScene(const cursorMarker_s* marker);

// The path object the marker keeps for its cursor (+1036; cursor_inst frees it once a hand or cursor tool is open, and
// ticks it along the cursor's position). Read and written inline.
Ptr<scene::scenePathObject_s>* cursorMarkerGetPathObject(cursorMarker_s* marker);

}  // namespace detip::native::cursor
