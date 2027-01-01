#pragma once

// cursor_marker_crate, native (stage 2): the marker's crate handling (stage 1 game/cursor/cursor_marker/
// cursor_marker_crate.cpp): packing the target into a crate, unpacking its avatars one by one (asking the host when this
// box is a client), picking an unpacked avatar up and dropping what the marker carries, undoing an unpack, dropping an
// unpacked avatar, clearing what was unpacked, giving the unpacked items to the garden and showing what the crate or
// its target is in the crate's display box. A crate is an avatar::avatarInst_s (its own part is entity::CrateOf).
//
// Where the cursor's headers (cursor_inst_tick_pending.h, cursor_netsync_pending.h) declared a function of this file
// first, the signature here is theirs word for word. Functions whose result no caller reads return nothing.

#include <cstdint>

#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// The avatar packed into the crate; a client asks the host and waits for its reply (0). Else what the crate's storage
// add returns.
uint32_t cursorMarkerCrateSendTargetToCrate(cursorMarker_s* marker, avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar);

// The next avatar made from the crate and picked up, when there is room for it; a client of a running session asks the
// host instead. Returns the avatar, or null.
avatar::avatarInst_s* cursorMarkerCrateUnpackAvatarFromCrate(cursorMarker_s* marker, avatar::avatarInst_s* crate);

// The unpacked avatar dropped back into the crate and the one before it unpacked. Returns that avatar, or null.
avatar::avatarInst_s* cursorMarkerCrateUndoUnpack(cursorMarker_s* marker, avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar);

// The next avatar unpacked from the marker's crate while it has some left; with none left (or none made) the unpack
// ends, and with none left a client tells the host.
void cursorMarkerCrateUnpackNext(cursorMarker_s* marker);

// The avatar dropped, and (outside a client's running session) every unpack undone.
void cursorMarkerCrateClearUnpackedItems(cursorMarker_s* marker, avatar::avatarInst_s* avatar);

// Outside a client's running session, the cursor's crate made interactive again, its unpacked avatars taken out of the
// scene and the crate forgotten; any game id patch up task cancelled.
void cursorMarkerCrateRelease(cursorInst_s* cursor);

// The avatar placed where it is, as from a crate.
void cursorMarkerCrateDropUnpackedAvatar(cursorMarker_s* marker, avatar::avatarInst_s* avatar);

// An avatar just unpacked from the crate handed to the marker and picked up by its carrier.
void cursorMarkerCratePickUpUnpackedAvatar(cursorMarker_s* marker, avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar);

// The marker lets go of what it carries (a cash crate is cashed in); unless `stay`, the next item is unpacked.
void cursorMarkerCrateDropCarried(cursorMarker_s* marker, avatar::avatarInst_s* fallback, uint32_t stay);

// The host hands every unpacked item to the garden; a client takes the crate's count it was given (`count`; `a` is not
// read). An emptied crate is cashed in, else the marker recoils.
void cursorMarkerCrateGiveUnpackedItemsToGarden(cursorMarker_s* marker, uint32_t a, uint32_t count);

// The crate the marker points at unpacked by this box, when it holds something there is room for.
void cursorMarkerCrateStartUnpacking(cursorMarker_s* marker, avatar::avatarInst_s* crate);

// Native only: a crate in no scene unpacked at once, its first thing in the marker's hand. False when nothing in it can be
// placed now. For the host's own cursor with nothing in hand.
bool cursorMarkerCrateOpenInHand(cursorMarker_s* marker, avatar::avatarInst_s* crate);

// The crate the marker carries and what it points at shown. Returns whether the crate can take the target.
uint32_t cursorMarkerCrateShowTargetInfo(cursorMarker_s* marker, avatar::avatarInst_s* target);

}  // namespace detip::native::cursor
