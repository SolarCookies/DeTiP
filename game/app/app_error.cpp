// app_error, native: the fatal error screens (stage 1 game/app/app_error.cpp): the message a dirty disk or a missing
// asset leaves on the TV.

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"

namespace detip::native::app {

namespace {

constexpr uint32_t kMessageColour = 0xFF0000FF;  // 0x820E8FE8, red
constexpr uint32_t kMessageAlpha = 0xFF;         // 0x820E8FFC
constexpr const char* kDirtyDiskMessage = "Dirty disk, or missing asset";  // 0x82113094

constexpr uint32_t kMessageX = 4;
constexpr uint32_t kMessageY = 6;

// debugTvTextEnd's count, inlined after each print: the text ends when the count drops to 0.
void EndText(debug::debugTvTextState_s* text) {
  const int32_t count = text->beginCount - 1;
  text->beginCount = count;
  if (count == 0) {
    debug::debugTvTextEnd();
  }
}

}  // namespace

// meDrawMessage(): "Dirty disk, or missing asset" printed in red at (4, 6). The first time, an empty text frame follows
// (begun and ended again) so the message reaches the screen.
void meDrawMessage() {
  debug::debugTvTextBegin();
  debug::debugTvTextState_s* text = debug::debugTvTextGetState();
  text->x = kMessageX;
  text->y = kMessageY;
  text->colour = kMessageColour;
  text->alpha = kMessageAlpha;
  debug::debugTvTextPrintf(kDirtyDiskMessage);
  EndText(text);
  if (text->drawnOnce == 0) {
    text->drawnOnce = 1;
    debug::debugTvTextBegin();
    EndText(text);
  }
}
DETIP_NATIVE(sub_821C4D28, meDrawMessage);

}  // namespace detip::native::app
