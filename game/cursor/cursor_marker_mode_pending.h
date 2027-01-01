#pragma once

// cursor_marker_mode, native: what the marker's mode change (cursor_marker_mode.cpp) calls that has no native version
// yet, beyond what cursor_marker/cursor_marker_crate_pending.h and cursor_inst_tick_pending.h declare. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. Signatures repeat the
// ones other pending headers already have, word for word (the header each is copied from is named).
//
// Fields the original reads inline in structures of modules that are not native (the game's live sessions) are
// declared as accessors with the address they stand for.

#include <cstdint>

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelMake(aid, a) (sub_822245A0) and glModelKill(model) (sub_82224F30). (As in avatar_pending.h.)
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
void glModelKill(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// Whether this box has been booted from the game's live session (gameLiveSessionHaveBeenBootedFromGame, the word at
// 0x83A5A7D4: g_gameLiveSessions 0x83A5A7A8 +44). Read inline. The same word is gameUserStateClearWord2C's (user 0,
// entity_scenecontrol_pinata_frontend_pending.h) and the alerts bar's block (ui_xui_ingame_alertsbar.cpp).
int32_t gameLiveSessionGetBootedFromGame();

}  // namespace detip::native::game

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the localised name of a pinata tag. (As in cursor_marker_shop_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::platform::online {

struct liveSessionInst_s;  // a live session
struct liveMsgAddress_s;   // where a live message goes

// The sessions by key (g_liveSessions: the word at 0x82C4A4EC + 4 * key) and a session's state (+12). Read inline. A
// session's host address (+116) and meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, c,
// buffer, bits, d) (sub_822342A0). (All four as in cursor_netsync_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

}  // namespace detip::native::platform::online
