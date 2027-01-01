#pragma once

// render effects, native only: the particles' draws on the game's main device (docs/native_renderer.md 3.9). On the
// console fxEmitterGroupDraw drew the emitters inline on the main device between the replays of the render jobs: after
// the opaque models (emitter lists 0 to 2) and after the transparent ones (3 to 5), each draw a batch of vertices the
// CPU built that frame (docs/re/effects.md 2.3, 3.4). Natively those draws go into one record of the pass they fell in
// (render/effects/effect_work.h), opened by the scene's pass around its emitter lists and added to the frame when it is
// closed. The fx module's draws add to the open record; outside one they draw nothing.

#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::render {

namespace effects {
class EffectWork;
}  // namespace effects

// The camera the effects are drawn with (docs/re/effects.md 2.2: g_effectCamView, g_effectCamProj): the one the last
// frame was drawn with while it is kept and the render jobs run (the models the jobs drew a tick behind line up with
// it), else the main camera as it is now.
struct EffectCamera {
  const ml::mlMtx44* view;
  const ml::mlMtx44* projection;
};
EffectCamera renderEffectCamera();

// The record of `pass` opened, seen through the effect camera and the main camera's output viewport; one at a time.
void renderEffectsBegin(PassId pass);

// Native only. The same for the offscreen pass the game's device has open (render_command_buffer.h): the record is seen
// through `view`, which is the effect camera until it is closed, and is added to that pass.
void renderEffectsBeginOffscreen(const View& view);

// The open record, null when none is open.
effects::EffectWork* renderEffectsOpen();

// The open record added to the game's open frame (or the offscreen pass it is for) when it holds a draw, and closed.
void renderEffectsEnd();

}  // namespace detip::native::render
