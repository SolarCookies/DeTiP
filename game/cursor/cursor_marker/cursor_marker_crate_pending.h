#pragma once

// cursor_marker_crate, native: what the marker's crate and message files (cursor_marker_crate.cpp and
// cursor_marker_message*.cpp) call that has no native version yet. Declared only, with the guest symbol each stands
// for; they get their definitions when their modules go native. Signatures repeat the ones other pending headers
// already have, word for word, where one exists.
//
// Fields the original reads inline in structures of modules that are not native (the live sessions) are declared as
// accessors with the offset they stand for.

#include <cstdint>

#include "game/pinataobj/pinataobj.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (As in
// cursor_camera_pending.h and cursor_cookiecutter_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in entity_avatar_pinata_crate_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// The sessions by key (g_liveSessions: the word at 0x82C4A4EC + 4 * key), a session's state (+12, 0 idle) and whether
// this box hosts it (+484). Read inline. (As in cursor_cookiecutter_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a pending game id patch up

// gameIdPatchupCancelTask(task) (sub_82221C28). (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

}  // namespace detip::native::game

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68). (As in
// entity_avatar_pinata_crate_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice
