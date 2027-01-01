#pragma once

// cursor controls, native (stage 2): the functions of cursor_controls.cpp (stage 1 game/cursor/cursor_controls.cpp, all
// but the cookie cutter's tick the game compiled into that file), and the pad state the tick reads its inputs from.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// cursorControlsPadState_s: the pad state cursorControlsReadInput reads (28 bytes on the guest's stack), built by the
// tick from the pad's current frame: the two sticks, the frame's buttons pressed (padHistoryPage_s.pressed, the frame's
// +4) and held (padHistoryPage_s.held, its +12), and the right trigger less the left.
struct cursorControlsPadState_s {
  float leftX;       // +0x00
  float leftY;       // +0x04
  float rightX;      // +0x08
  float rightY;      // +0x0C
  uint32_t pressed;  // +0x10
  uint32_t held;     // +0x14
  float triggers;    // +0x18
};

// cursorControlsSchemeRecord_s: a control scheme asset (controls_advanced, controls_basic and their couch versions,
// aid_misc_pinata_cursor_controls_*), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native
// records): the six inputs as the controls hold them, the json's inputs[i] (kind, sensitivity, inverted, value, scale).
struct cursorControlsSchemeRecord_s {
  cursorControlInput_s inputs[kCursorControlInputs];
};

static_assert(sizeof(cursorControlsPadState_s) == 28 && sizeof(cursorControlsSchemeRecord_s) == 120);

void cursorControlsInit(Ptr<cursorControls_s>* holder, cursorInst_s* cursor, uint32_t type);
void cursorControlsKill(Ptr<cursorControls_s>* holder);
void cursorControlsSetType(cursorControls_s* controls, uint32_t type);
float cursorControlsReadInput(uint32_t input, const cursorControlsPadState_s* state);
void cursorControlsTick(cursorControls_s* controls);
float cursorControlsGetDeltaValue(cursorControls_s* controls, uint32_t input, float value, float scale);

}  // namespace detip::native::cursor
