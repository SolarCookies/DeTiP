#pragma once

// cursor_couchsocial, native (stage 2): a second player joining the garden on the same console (couch social): whether
// a pad's press may start it and the second cursor's place made (stage 1 game/cursor/cursor_couchsocial.cpp), and the
// steps the retail link order puts among the cookie cutter's functions (stage 1 game/cursor/cursor_cookiecutter.cpp):
// whether a second cursor may join, the host asked to let a player join, the player added to the running session and
// the second cursor spawned. The answers are the couch social HRESULTs the xui system turns into messages (negative
// when the join may not go ahead). The native versions are in cursor_couchsocial.cpp and cursor_cookiecutter.cpp.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "game/ui/ui_xui/ui_xui_pinata_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system (stage 1 game/ui)

}  // namespace detip::native::ui

namespace detip::native::cursor {

// The couch social answers.
inline constexpr int32_t kCouchSocialNotTheJoinButton = static_cast<int32_t>(0x80151101u);
inline constexpr int32_t kCouchSocialSessionClosed = static_cast<int32_t>(0x80151102u);
inline constexpr int32_t kCouchSocialHostGone = static_cast<int32_t>(0x80151103u);
inline constexpr int32_t kCouchSocialAskedHost = static_cast<int32_t>(0x80151104u);
inline constexpr int32_t kCouchSocialJoinNotAllowed = static_cast<int32_t>(0x80151105u);
inline constexpr int32_t kCouchSocialJoinNotAccepted = static_cast<int32_t>(0x80151106u);
inline constexpr int32_t kCouchSocialAlreadyJoined = static_cast<int32_t>(0x80151107u);
inline constexpr int32_t kCouchSocialNoMainCursor = static_cast<int32_t>(0x80151108u);
inline constexpr int32_t kCouchSocialMainBusy = static_cast<int32_t>(0x80151109u);
inline constexpr int32_t kCouchSocialGameScreenUp = static_cast<int32_t>(0x8015110Au);
inline constexpr int32_t kCouchSocialNoLiveSession = static_cast<int32_t>(0x8015110Bu);
inline constexpr int32_t kCouchSocialSecondCursorPending = static_cast<int32_t>(0x8015110Cu);
inline constexpr int32_t kCouchSocialTooSoon = static_cast<int32_t>(0x8015110Du);
inline constexpr int32_t kCouchSocialVisiting = static_cast<int32_t>(0x8015110Eu);
inline constexpr int32_t kCouchSocialCursorNotReady = static_cast<int32_t>(0x8015110Fu);
inline constexpr int32_t kCouchSocialSetsBusy = static_cast<int32_t>(0x80151110u);
inline constexpr int32_t kCouchSocialMenuOpen = static_cast<int32_t>(0x80151112u);

// The slot cursorCouchSocialCreateSecondCursor leaves when it found none.
inline constexpr uint8_t kCouchSocialNoSlot = 0xFE;

// cursor_couchsocial.cpp
int32_t cursorCouchSocialCanStart(ui::uiXuiSystem_s* system, const ui::uiXuiKeystroke_s* press);
int32_t cursorCouchSocialCreateSecondCursor(ui::uiXuiSystem_s* system, const ui::uiXuiKeystroke_s* press, app::appScene_s* scene, uint8_t* slot);

// cursor_cookiecutter.cpp
void cursorCouchSocialAskHost(uint32_t user);
int32_t cursorCouchSocialCanJoin(app::appScene_s* scene, uint32_t invited);
uint32_t cursorCouchSocialAddToSession(uint32_t user);
cursorInst_s* cursorInstCreateForJoiningPlayer(app::appScene_s* scene, uint8_t user, uint8_t key, uint32_t playerSlot, uint32_t tool, uint32_t toolSub, uint32_t userData, uint32_t invited, uint32_t toExit, uint32_t toEntrance);

}  // namespace detip::native::cursor
