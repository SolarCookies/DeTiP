// pad_history, native: a controller's last two frames, flipped every frame, with how long each button has been down
// and what changed.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/gl/gl.h"
#include "game/pad/pad.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::pad {

namespace {

constexpr float kStickDelta = std::bit_cast<float>(0x3A83126Fu);     // 0x8204A4A0: 0.001
constexpr float kStickDeltaNeg = std::bit_cast<float>(0xBA83126Fu);  // 0x820CA514: -0.001
constexpr float kInactiveMax = std::bit_cast<float>(0x497423FEu);    // 0x8210AA00: 999999.875

// The inlined clamp to -1..1 by fsel (a NaN gives -1).
float ClampUnit(float value) {
  return std::min(std::max(-1.0f, value), 1.0f);
}

// A stick or trigger property: set while the value is set, the matching released property for the one frame after.
uint32_t SetFlagFromValue(uint32_t properties, uint32_t setFlag, uint32_t releasedFlag, bool wasSet, bool isSet) {
  properties = isSet ? properties | setFlag : properties & ~setFlag;
  return wasSet && !isSet ? properties | releasedFlag : properties & ~releasedFlag;
}

}  // namespace

// padHistorySetup(history): both pages cleared, the first current, no button held and nothing idle.
void padHistorySetup(padHistory_s* history) {
  history->currentPage = 0;
  history->properties = 0;
  history->inactive = 0.0f;
  for (padHistoryPage_s& page : history->history) {
    page.pressed = 0;
    page.released = 0;
    page.held = 0;
    page.buttons = 0;
    page.sticks[0].x = 0.0f;
    page.sticks[0].y = 0.0f;
    page.sticks[1].x = 0.0f;
    page.sticks[1].y = 0.0f;
    page.analogues[0] = 0.0f;
    page.analogues[1] = 0.0f;
  }
  for (uint32_t& frames : history->held) {
    frames = 0;
  }
}
DETIP_NATIVE(sub_822535D8, padHistorySetup);

// padHistoryUpdateWithReadAll(history, block): the next page, all connected controllers together: their buttons
// combined, sticks and triggers summed and clamped to -1..1. With a block nothing is read (the original tests each
// port's bit against 0, never against block, so any block blocks every port).
void padHistoryUpdateWithReadAll(padHistory_s* history, uint32_t block) {
  const uint32_t previous = CurrentPage(history)->buttons;
  const padHardwareXTL_s& xtl = *padHardwareGetWorkspace();
  const uint32_t status = xtl.status;
  uint32_t buttons = 0;
  float mainX = 0.0f;
  float mainY = 0.0f;
  float subX = 0.0f;
  float subY = 0.0f;
  float left = 0.0f;
  float right = 0.0f;
  uint32_t bit = 1;
  for (uint32_t port = 0; port < kHardwarePads; ++port, bit <<= 1) {
    if ((padGetFlag(port) & status) == 0) {
      continue;
    }
    if (block != 0 && bit != 0) {
      continue;
    }
    const padHistoryPage_s* page = CurrentPage(&xtl.pads[port]->history);
    buttons |= page->buttons;
    mainX += page->sticks[0].x;
    mainY += page->sticks[0].y;
    left += page->analogues[0];
    right += page->analogues[1];
    subX += page->sticks[1].x;
    subY += page->sticks[1].y;
  }
  padHistoryPage_s page;
  page.buttons = buttons;
  page.pressed = buttons & ~previous;
  page.released = previous & ~buttons;
  page.held = buttons & previous;
  page.sticks[0].x = ClampUnit(mainX);
  page.sticks[0].y = ClampUnit(mainY);
  page.sticks[1].x = ClampUnit(subX);
  page.sticks[1].y = ClampUnit(subY);
  page.analogues[0] = ClampUnit(left);
  page.analogues[1] = ClampUnit(right);
  padHistoryUpdateWithPage(history, &page);
}
DETIP_NATIVE(sub_82253648, padHistoryUpdateWithReadAll);

// padHistoryUpdateWithBlank(history): the next page with nothing pressed and the sticks centred.
void padHistoryUpdateWithBlank(padHistory_s* history) {
  padHistoryPage_s page;
  page.pressed = 0;
  page.released = 0;
  page.held = 0;
  page.buttons = 0;
  page.sticks[0].x = 0.0f;
  page.sticks[0].y = 0.0f;
  page.sticks[1].x = 0.0f;
  page.sticks[1].y = 0.0f;
  page.analogues[0] = 0.0f;
  page.analogues[1] = 0.0f;
  padHistoryUpdateWithPage(history, &page);
}
DETIP_NATIVE(sub_82253830, padHistoryUpdateWithBlank);

// padHistoryUpdateWithPage(history, page): flips to the other page and copies page into it, counts each button's
// frames down, and works out the properties. Idle time grows while no property is set, up to kInactiveMax; any
// property resets it.
void padHistoryUpdateWithPage(padHistory_s* history, const padHistoryPage_s* page) {
  const uint32_t old = history->properties;
  const bool wasMainStickSet = (old & kPropertiesMainStickSet) != 0;
  const bool wasSubStickSet = (old & kPropertiesSubStickSet) != 0;
  const bool wereTriggersSet = (old & kPropertiesTriggersSet) != 0;
  const int32_t next = MakePageIndexSafe(history->currentPage + 1);
  history->currentPage = next;
  padHistoryPage_s* current = &history->history[next];
  *current = *page;
  const uint32_t buttons = current->buttons;
  uint32_t bit = 1;
  for (uint32_t& frames : history->held) {
    if ((bit & buttons) != 0) {
      ++frames;
    } else {
      frames = 0;
    }
    bit <<= 1;
  }
  const int32_t changed = padHistoryHasChanged(history);
  uint32_t properties = changed != 0 ? history->properties | kPropertiesChanged : history->properties & ~kPropertiesChanged;
  const padHistoryPage_s* now = CurrentPage(history);
  const bool mainStickSet = !(now->sticks[0].x == 0.0f && now->sticks[0].y == 0.0f);
  properties = SetFlagFromValue(properties, kPropertiesMainStickSet, kPropertiesMainStickReleased, wasMainStickSet, mainStickSet);
  const bool subStickSet = !(now->sticks[1].x == 0.0f && now->sticks[1].y == 0.0f);
  properties = SetFlagFromValue(properties, kPropertiesSubStickSet, kPropertiesSubStickReleased, wasSubStickSet, subStickSet);
  properties = now->buttons != 0 ? properties | kPropertiesButtons : properties & ~kPropertiesButtons;
  properties = now->buttons != 0 ? properties | kPropertiesButtonsHeld : properties & ~kPropertiesButtonsHeld;
  properties = now->pressed != 0 ? properties | kPropertiesButtonsPressed : properties & ~kPropertiesButtonsPressed;
  properties = now->released != 0 ? properties | kPropertiesButtonsReleased : properties & ~kPropertiesButtonsReleased;
  const bool triggersSet = now->analogues[0] + now->analogues[1] > 0.0f;
  properties = SetFlagFromValue(properties, kPropertiesTriggersSet, kPropertiesTriggersReleased, wereTriggersSet, triggersSet);
  history->properties = properties;
  if (properties != 0) {
    history->inactive = 0.0f;
    return;
  }
  const float inactive = history->inactive;
  if (!(inactive < kInactiveMax)) {
    return;
  }
  const float grown = inactive + gl::glTickerGetWorkspace()->secs;
  history->inactive = grown;
  if (!(grown < kInactiveMax)) {
    history->inactive = kInactiveMax;
  }
}
DETIP_NATIVE(sub_82253890, padHistoryUpdateWithPage);

// padHistoryHasChanged(history): 1 when the current page differs from the previous one: other buttons, a trigger, or a
// stick axis moved by more than 0.001; else 0.
int32_t padHistoryHasChanged(const padHistory_s* history) {
  const padHistoryPage_s* current = &history->history[history->currentPage];
  const padHistoryPage_s* previous = &history->history[MakePageIndexSafe(history->currentPage - 1)];
  if (current->buttons != previous->buttons) {
    return 1;
  }
  for (int i = 0; i < 2; ++i) {
    const float before = previous->analogues[i];
    const float now = current->analogues[i];
    if (now < before - kStickDelta) {
      return 1;
    }
    if (now > before + kStickDelta) {
      return 1;
    }
  }
  for (int i = 0; i < 2; ++i) {
    const float dx = current->sticks[i].x - previous->sticks[i].x;
    if (dx < kStickDeltaNeg || dx > kStickDelta) {
      return 1;
    }
    const float dy = current->sticks[i].y - previous->sticks[i].y;
    if (dy < kStickDeltaNeg || dy > kStickDelta) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82253B98, padHistoryHasChanged);

}  // namespace detip::native::pad
