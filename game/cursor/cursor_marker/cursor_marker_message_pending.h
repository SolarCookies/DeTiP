#pragma once

// cursor_marker_message, native: what the marker's message files (cursor_marker_message*.cpp) call that has no native
// version yet, beyond what cursor_marker_crate_pending.h declares. Declared only, with the guest symbol each stands for;
// they get their definitions when their modules go native. Signatures repeat the ones other pending headers already
// have, word for word, where one exists.
//
// Fields the original reads inline in structures of modules that are not native (the user groups, the ui system, the
// pads' huds) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/cursor/cursor_marker/cursor_marker_crate_pending.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;

}  // namespace detip::native::cursor

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFrontendInst_s;

// entitySceneControlPinataFrontendSignpostSelected(inst, signpost) (sub_823D2F48) and
// entitySceneControlPinataFrontendNotifyEx(inst, event) (sub_823D2490): native in entity_scenecontrol_pinata_frontend.cpp;
// their signatures copied here, as the frontend's header types clash with the garden's (both define
// kGuestLoadUnitSize; as cursor_inst_tick_pending.h does for its navigation).
void entitySceneControlPinataFrontendSignpostSelected(entitySceneControlPinataFrontendInst_s* inst, avatar::avatarInst_s* signpost);
int32_t entitySceneControlPinataFrontendNotifyEx(entitySceneControlPinataFrontendInst_s* inst, uint32_t event);

// entitySceneControlPinataStore_meSendMarkerPurchase(marker, avatar) (sub_82408240) and
// entitySceneControlPinataStore_meSendCursorPurchase(cursor, avatar) (sub_82407DB8): native in
// entity_scenecontrol_pinata_statusbar.cpp; their signatures copied here, as the status bar's types header takes
// entity_scenecontrol_pinata_gardenparts_pending.h, whose declarations clash with the marker's and the garden's.
void entitySceneControlPinataStore_meSendMarkerPurchase(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void entitySceneControlPinataStore_meSendCursorPurchase(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::live {

// Whether a user of the user groups (0x82C4AC80, 72 bytes a user) is signed in (its first word nonzero), its name (+12,
// 16 wide characters) and its xuid (+48). Read inline. (As in entity_avatar_pinata_crate_pending.h.)
int32_t liveUserGroupIsSignedIn(uint32_t user);
const char16_t* liveUserGroupGetUserName(uint32_t user);
uint64_t liveUserGroupGetUserXuid(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pinataactor {

// pinataactorNetSyncSendToHost(actor) (sub_8250E828): the actor sent to the host.
void pinataactorNetSyncSendToHost(avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::traps {

// trapsManagerBaitTrap(trap, bait) (sub_825AB540) and trapsManagerNetSendBaitRemoved(trap, bait) (sub_825AABA0). (As
// in entity_avatar_pinata_bag_pending.h.)
void trapsManagerBaitTrap(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);
uint32_t trapsManagerNetSendBaitRemoved(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);

}  // namespace detip::native::traps

namespace detip::native::ui {

struct uiXuiScene_s;

// The index of the ui system's signed in user (MeUiSystemInst, 0x83DBD4C0 +0x2C). Read inline. (As in
// cursor_netsync_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// The pads' huds (from 0x83E9A1BC) and their count (the byte at 0x83E9A1C0). Read inline. (As in player_pending.h.)
uiXuiScene_s* uiGamePadHudGet(uint32_t pad);
uint8_t uiGamePadHudGetCount();

}  // namespace detip::native::ui
