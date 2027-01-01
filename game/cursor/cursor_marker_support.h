#pragma once

// cursor_marker, native: what the marker's files share: whether this box owns the marker's cursor, the modes that
// carry with the second token, the mode the marker recoils to, the ui told the cursor changed, and the ui game's can do
// counts the marker raises and lowers (stage 1 calls them the tutorial's counts).

#include <cstdint>

#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As game/ui/ui_system.h declares it; that header is not included here so
// the marker's files can take the pending headers of their own beside it.)
uint32_t uiSystemMessageHandler(void* msg);

// The ui game's can do sets (0x83DC23E8: two of 248 bytes): a set's count at a byte offset, its hold count at +244. (As
// game/ui/ui_game.h declares it.)
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0). (As in
// cursor_inst_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

}  // namespace detip::native::ui

namespace detip::native::cursor::marker_util {

// The message the ui system is told the cursor changed with (no payload).
inline constexpr uint32_t kMsgCursorChanged = 661;

// The can do counts the marker holds (byte offsets of a 248 byte set): placing an item (+88), its live reply wait
// (+84), its hidden tokens (+136), and the hold every one of them counts as well (+244).
inline constexpr uint32_t kCanDoWaitReply = 84;
inline constexpr uint32_t kCanDoPlacing = 88;
inline constexpr uint32_t kCanDoHidden = 136;
inline constexpr uint32_t kCanDoAny = 244;

// Whether this box owns the marker's cursor.
inline bool IsLocal(const cursorMarker_s* marker) {
  return util::IsLocal(marker->cursor);
}

// Whether the marker's mode carries with the second token (Outer, PackCrate, UnpackCrate and Store).
inline bool CarrierMode(const cursorMarker_s* marker) {
  const int32_t mode = marker->mode;
  return mode == kMarkerModeOuter || mode == kMarkerModePackCrate || mode == kMarkerModeUnpackCrate || mode == kMarkerModeStore;
}

// The mode a marker recoils to: Tutorial while the tutorial is frozen and not released yet, else Combined.
inline uint32_t DefaultMode() {
  return ui::uiTutorialGetFrozen() != 0 && ui::uiTutorialGetReleased() == 0 ? kMarkerModeTutorial : kMarkerModeCombined;
}

// The ui system told the cursor changed (message 661).
inline void NotifyUi() {
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgCursorChanged);
  ui::uiSystemMessageHandler(&msg);
}

// A can do count of set `set` (the byte offset of a counter, or kCanDoAny for the hold count).
inline int32_t* CanDoCount(uint32_t set, uint32_t offset) {
  return ui::uiGameCanDoGetCount(static_cast<int32_t>(set), offset);
}

// A count and the set's hold count raised; or lowered, each only while above 0.
inline void RaiseCanDo(uint32_t set, uint32_t offset) {
  *CanDoCount(set, offset) += 1;
  *CanDoCount(set, kCanDoAny) += 1;
}

inline void LowerCanDo(uint32_t set, uint32_t offset) {
  for (int32_t* count : {CanDoCount(set, offset), CanDoCount(set, kCanDoAny)}) {
    if (*count > 0) {
      *count -= 1;
    }
  }
}

}  // namespace detip::native::cursor::marker_util
