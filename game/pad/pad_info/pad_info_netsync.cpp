// pad_info_netsync, native: the generic and net sync kinds of pad info, and the reset every kind shares.

#include "core/native.h"
#include "game/pad/pad.h"
#include "game/pad/pad_types.h"

namespace detip::native::pad {

// padInfoReadAllReset(info): both history pages cleared. The linker folded every kind's reset into this one.
void padInfoReadAllReset(padInfo_s* info) {
  for (padHistoryPage_s& page : info->history.history) {
    page.buttons = 0;
    page.pressed = 0;
    page.released = 0;
    page.held = 0;
    page.sticks[0].x = 0.0f;
    page.sticks[0].y = 0.0f;
    page.sticks[1].y = 0.0f;
    page.sticks[1].x = 0.0f;
    page.analogues[0] = 0.0f;
    page.analogues[1] = 0.0f;
  }
}
DETIP_NATIVE(sub_82253CC8, padInfoReadAllReset);

// padInfoGenericUpdate(info): a generic info never has input.
void padInfoGenericUpdate(padInfo_s* info) {
  padHistoryUpdateWithBlank(&info->history);
}
DETIP_NATIVE(sub_82253D18, padInfoGenericUpdate);

// padInfoNetSyncUpdate(info): no buttons and no triggers; the sticks stay as the network last set them. (IDA names it
// padInfoNetSyncInit; padInfoInit installs it as the net sync kind's update.)
void padInfoNetSyncUpdate(padInfo_s* info) {
  padHistory_s* history = &info->history;
  padHistoryPage_s page = {};
  const padHistoryPage_s& current = history->history[history->currentPage];
  page.sticks[0] = current.sticks[0];
  page.sticks[1] = current.sticks[1];
  padHistoryUpdateWithPage(history, &page);
}
DETIP_NATIVE(sub_82253D20, padInfoNetSyncUpdate);

}  // namespace detip::native::pad
