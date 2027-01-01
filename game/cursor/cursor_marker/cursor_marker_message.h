#pragma once

// cursor_marker_message, native (stage 2): what the marker does for its messages (stage 1 game/cursor/cursor_marker/
// cursor_marker_message.cpp): an accessory added to a pinata for good, the reaction to an accessory change, the cursor
// set up for talking to a pinata and given back afterwards, the marker's message handler, and its two action handlers
// (before an action executes, cursor_marker_message_pre.cpp, and to execute it, cursor_marker_message_exec.cpp).
//
// Where the cursor's headers (cursor_inst_tick_pending.h) declared a function of these files first, the signature here
// is theirs word for word. Functions whose result no caller reads return nothing.

#include <cstdint>

#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::cursor {

// The marker's message handler: detaching (308), its shop service ending (135), avatars gone (160, 316), its actions
// (294 before, 295 executed), the cursor's new target (301), talking (522 start, 523 stop), and a reply it waited for
// that will not come (698).
void cursorMarkerMessage(cursorMarker_s* marker, obj::objMsg_s* msg);

// What the marker does for an action before it executes (message 294) and to execute it (295); picked is the avatar it
// acts on (the picked up one when null).
void cursorMarker_meHandleActionPreExecuteMessage(cursorMarker_s* marker, obj::objMsg_s* msg, avatar::avatarInst_s* picked);
void cursorMarker_meHandleActionExecuteMessage(cursorMarker_s* marker, obj::objMsg_s* msg, avatar::avatarInst_s* picked);

// The marker's cursor set up to talk to the avatar, and given back.
void cursorMarker_meSetUpTalking(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void cursorMarker_meCleanUpTalking(cursorMarker_s* marker, avatar::avatarInst_s* avatar);

// The marker's accessory taken off the pinata and added again for good, when the pinata has a free slot. Returns the
// marker's added word (accessory.worn), which that add sets.
int32_t meAddAccessoryPermanently(cursorMarker_s* marker, avatar::avatarInst_s* avatar);

// A pinata whose body allows it (or that has none) reacts to the accessory; anything else has its tag applied again.
void cursorMarker_meReactToAccessory(avatar::avatarInst_s* avatar);

}  // namespace detip::native::cursor
