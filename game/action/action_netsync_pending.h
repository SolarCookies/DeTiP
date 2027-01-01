#pragma once

// action net sync, native: what the action messages call that has no native version yet. Declared only, with the
// guest symbol each stands for.

#include <cstdint>

#include "game/net/net_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::obj {

struct gameIdComplete_s;

}  // namespace detip::native::obj

namespace detip::native::cursor {

struct cursorMain_s;

}  // namespace detip::native::cursor

namespace detip::native::scene {

struct sceneMainPinataWorkspace_s;

// The pinata workspace's cursors (+2280). (As in entity_scenecontrol_misc_pending.h.)
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::ui {

// Pip::CloseForOwner(owner) (sub_8262E9C8): a pip's dealings closed for its owner. Native in
// ui_xui_ingame_competition_options.cpp, declared by ui_xui_ingame_competition.h.
void Pip__CloseForOwner(const void* owner);

}  // namespace detip::native::ui

namespace detip::native::platform::online {

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// cursor_netsync_pending.h, which declares it with platform::online's own netPackInst_s.)
net::netPackInst_s* liveMsgsInstGetHeaderPack();

}  // namespace detip::native::platform::online
