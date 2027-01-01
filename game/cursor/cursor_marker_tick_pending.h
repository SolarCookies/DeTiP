#pragma once

// cursor_marker_tick, native: what the marker's tick, init and kill (cursor_marker_tick.cpp) call that has no native
// version yet, beyond what game/cursor/cursor_inst_tick_pending.h and game/cursor/cursor_pending.h declare. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Signatures
// repeat the ones other pending headers already have, word for word (the header each is copied from is named).
//
// Fields the original reads or writes inline in structures of modules that are not native (the live sessions, the pads'
// huds, a drawn model's tint) are declared as accessors with the offset they stand for.

#include <cstdint>

namespace detip::native::model {

struct modelInst_s;

// The two words at +588 and +592 of a drawn model a lit paving slab (or a cursor marker's tint) sets, cleared. Written
// inline. (As in entity_avatar_pinata_bag_pending.h and entity_avatar_pinata_paving_pending.h.)
void modelInstClearPavingLight(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::live {

struct liveSessionInst_s;    // a live session
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address

// A session's member table (+176). Read inline. (As in avatar_pending.h.)
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);

// liveSessionGroupRemoveByKeyOrAddress(group, key, address, reason) (sub_82234858): a member taken out of the session.
// (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t liveSessionGroupRemoveByKeyOrAddress(liveSessionGroup_s* group, uint32_t key, const liveNetworkAddress_s* address, uint32_t reason);

}  // namespace detip::native::live

namespace detip::native::ui {

struct uiXuiScene_s;

// The pads' huds (from 0x83E9A1BC) and their count (the byte at 0x83E9A1C0). Read inline. (As in
// cursor_marker_message_pending.h and player_pending.h.)
uiXuiScene_s* uiGamePadHudGet(uint32_t pad);
uint8_t uiGamePadHudGetCount();

}  // namespace detip::native::ui

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in cursor_inst_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt
