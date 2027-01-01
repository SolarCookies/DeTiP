#pragma once

// The frame script (docs/native_renderer.md 3.4): the pass list of docs/re/frame.md 1.1 written as data. Each step
// names its pass, the targets it draws into, what is cleared before it and what is copied before and after it. The
// render thread walks it once a frame: per step its clears and copies before, the pass's records in order, its copies
// after. Steps 15 (end of tiling) and 22 (present) have no pass: EDRAM tiling has no native meaning, and the present
// shows kFront, copied from kPost after the UI.

#include <array>
#include <cstdint>
#include <span>

#include "render/render_types.h"

namespace detip::native::render::frame {

struct ScriptClear {
  Target target = Target::kCount;  // kCount: none
  bool scene_colour = false;       // the colour is the frame's clear colour (FrameSetup), not `colour`
  float colour[4] = {};
  float depth = 0.0f;
  uint8_t stencil = 0;
};

// A copy from one target to another of the same size: a plain copy between colour targets, or a depth target read
// into a colour one through the depth resolve.
//
// A full screen copy costs a phone's GPU about a millisecond, so one is left out where the picture is the same without:
// where nothing reads `from` again before all of it is drawn anew, the two targets trade textures instead, and what a pass
// would only draw over is not put there.
enum class CopyKind : uint8_t {
  kCopy,
  kHandOver,          // `from` is drawn whole or cleared before anything reads it again: the two trade textures
  kHandOverToRedraw,  // the same when the first record of the pass `redraw` draws the whole of `from` (Work::DrawsWhole), else a copy
  kUnderRedraw,       // `to` is what the pass `redraw` draws into: nothing when its first record draws the whole of it, else a copy
  kWhereRead,         // a copy, on a frame with a record that reads `to` (Work::ReadsSceneCopy)
};

struct ScriptCopy {
  Target from = Target::kCount;  // kCount: none
  Target to = Target::kCount;
  CopyKind kind = CopyKind::kCopy;
  PassId redraw = PassId::kCount;
};

struct ScriptStep {
  PassId pass;
  std::array<Target, 2> colours;
  uint32_t colour_count;
  Target depth;  // kCount: none
  std::array<ScriptClear, 2> clears;
  std::array<ScriptCopy, 2> copies_before;
  std::array<ScriptCopy, 2> copies_after;
};

std::span<const ScriptStep> FrameScript();

// The step of a pass.
const ScriptStep& StepOf(PassId pass);

}  // namespace detip::native::render::frame
