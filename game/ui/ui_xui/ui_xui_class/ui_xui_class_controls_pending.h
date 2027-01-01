#pragma once

// ui_xui_class_controls, native: what the button, the dynamic texture and the speech bubble call that has no native
// version yet, declared only, with the guest symbol each stands for. Fields the original reads inline out of structures
// with no native layout yet are accessors, with the address or offset each stands for.
//
// The UI service calls these classes need beyond ui_xui_pending.h come first; they follow its convention (XuiFoo becomes
// ui::uiXuiFoo with the same arguments) and move there at consolidation.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::app {

struct appScene_s;      // a scene's main workspace
struct appSceneSlot_s;  // one of the app's five scene slots (504 bytes from 0x83D27000)

// The app's scene slots (0x83D27000, five of 504 bytes): the slot's id (+16). Read inline. (As in
// ui_xui_ingame_competition_lobby_pending.h.)
appSceneSlot_s* appSceneGetSlot(uint32_t index);
int32_t appSceneSlotGetId(const appSceneSlot_s* slot);

}  // namespace detip::native::app

namespace detip::native::gl {

// glModelKill(model) (sub_82224F30): a model freed. (As in avatar_pending.h.)
void glModelKill(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// wcsncmp(a, b, count) (sub_82AE0A68): the guest CRT's.
int32_t wcsncmp(const char16_t* a, const char16_t* b, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::platform::online {

struct liveSessionInst_s;     // a live session
struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), the
// current group's (101) at +28. Read inline. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's key (+4) and its member table (+176, 68 bytes a member, the member's user at +4). Read inline. (As in
// avatar_pending.h and ui_xui_ingame_competition_lobby_pending.h.)
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);

// A member table's members in play (+276). Read inline. (As in ui_xui_ingame_competition_lobby_pending.h.)
int32_t liveSessionMembersGetPlaying(const liveSessionMember_s* members);

// The session a member table's first word names (the table's +0, read as a session: its key at +4 is the key whose in
// session words count). Read inline.
liveSessionInst_s* liveSessionMembersGetSession(const liveSessionMember_s* members);

// A session user's flags at +12 (bit 0 connected) and its in session word of a key (the word (key + 14024) * 4 into
// the user, which liveSessionUserIsInSession reads). Read and written inline. (As in avatar_pending.h.)
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
uint32_t* liveSessionUserGetInSession(liveSessionUser_s* user, uint32_t key);

}  // namespace detip::native::platform::online

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The UI service: calls not in ui_xui_pending.h yet
// ---------------------------------------------------------------------------------------------------------------------

// XMemFree(memory, the XUI allocator's attributes 0x248E0000): a string the UI handed over (a button's image path,
// which the property setter keeps and the destructor frees) given back.
void uiXuiMemFree(const void* memory);

// XuiHtmlControlGetVScrollInfo(html, info) (sub_8293CA78): the html control's vertical scroll info into the block (its
// +0 set while the layout is not settled). ui_xui_pending.h's three pointer form lacks the +0 flag the speech bubble
// tests, so this is the block form.
int32_t uiXuiHtmlControlGetVScrollInfo(uiXuiHandle html, uiXuiHtmlScrollInfo_s* info);

// ---------------------------------------------------------------------------------------------------------------------
// The XUI layer's other classes
// ---------------------------------------------------------------------------------------------------------------------

// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530, stage 1 ui_xui_system.cpp): the app scene the ui system
// plays its sounds in. (As in ui_xui_class_pinata_views_pending.h.)
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// XuiElementSetShow::SetShow(element, show) (sub_825C4018): the game's copy of the XDK's show helper. Native in
// ui_xui_ingame_competition_lobby_slot.cpp. (As in ui_xui_class_pinata_views_pending.h.)
void XuiElementSetShow(uiXuiHandle element, uint32_t show);

// XuiClass_DynamicTexture_c::_MeOnInit(this, data, handled) (sub_82290A60) and _MeOnGhouliesTick(this, msg, handled)
// (sub_82290CF0): not decompiled in stage 1. The init sizes the texture from the element's bounds (rounded up to 32),
// makes its render target, depth surface and texture, cleared, and sets the brush as the element's image; the tick draws
// the model (or the draw callback) into the target with the separate alpha blend and resolves it into the texture.
int32_t XuiClass_DynamicTexture_c___MeOnInit(uiXuiDynamicTexture_s* self, const uiXuiInit_s* init, uint32_t* handled);
int32_t XuiClass_DynamicTexture_c___MeOnGhouliesTick(uiXuiDynamicTexture_s* self, uiXuiGameMessage_s* msg, uint32_t* handled);

// The pinata ui system's state block (0x82BA1618, stage 1 ui_system_pinata.cpp): the button press effect's length in
// seconds (+472) and its two curves of 10 keys, the opacity (+476) and the scale (+516), which the system's init fills
// from the params assets. Read inline.
float uiSystemPinataGetPressEffectLength();
const float* uiSystemPinataGetPressEffectOpacityKeys();
const float* uiSystemPinataGetPressEffectScaleKeys();

}  // namespace detip::native::ui
