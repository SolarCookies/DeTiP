// The particles' draws on the game's main device (render_effects.h).

#include "game/render/render_effects.h"

#include <array>
#include <memory>
#include <utility>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/draw/draw.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "render/effects/effect_work.h"

namespace detip::native::render {

namespace {

// The record being built and the pass it is for. The main device is the game thread's.
struct OpenEffects {
  std::shared_ptr<effects::EffectWork> work;
  PassId pass = PassId::kCount;
  View view;
  bool offscreen = false;  // for the device's offscreen pass, not a pass of the frame
};

// How many sprite vertices each pass drew last, the room its next record starts with. The offscreen pass is kCount.
std::array<size_t, static_cast<size_t>(PassId::kCount) + 1> g_lastSpriteVertices = {};

std::shared_ptr<effects::EffectWork> NewWork(PassId pass) {
  auto work = std::make_shared<effects::EffectWork>();
  work->sprite_vertices.reserve(g_lastSpriteVertices[static_cast<size_t>(pass)]);
  return work;
}

OpenEffects& Open() {
  static OpenEffects open;
  return open;
}

}  // namespace

EffectCamera renderEffectCamera() {
  if (const OpenEffects& open = Open(); open.offscreen) {
    return {&open.view.view, &open.view.projection};
  }
  const cam::camMainWorkspace_s& camera = *cam::camMainGetWorkspace();
  if (drawcommon::drawCommonGetPrevCamValid() != 0 && drawcommon::drawCommonGetCameraCut() == 0) {
    return {drawcommon::drawCommonGetPrevCamView(), drawcommon::drawCommonGetPrevCamProjection()};
  }
  return {&camera.viewMtx, &camera.projMtx};
}

void renderEffectsBegin(PassId pass) {
  OpenEffects& open = Open();
  const EffectCamera camera = renderEffectCamera();
  const cam::camMainWorkspace_s& main = *cam::camMainGetWorkspace();
  open.work = NewWork(pass);
  open.pass = pass;
  open.view = View{};
  open.view.view = *camera.view;
  open.view.projection = *camera.projection;
  drawcommon::drawCommonGetPrevCamPos(&open.view.position);
  open.view.viewport = {static_cast<float>(main.outputViewport.x), static_cast<float>(main.outputViewport.y), static_cast<float>(main.outputViewport.w), static_cast<float>(main.outputViewport.h)};
}

void renderEffectsBeginOffscreen(const View& view) {
  Open() = {.work = NewWork(PassId::kCount), .pass = PassId::kCount, .view = view, .offscreen = true};
}

effects::EffectWork* renderEffectsOpen() {
  return Open().work.get();
}

void renderEffectsEnd() {
  OpenEffects& open = Open();
  std::shared_ptr<effects::EffectWork> work = std::move(open.work);
  const bool offscreen = std::exchange(open.offscreen, false);
  if (work != nullptr && !work->draws.empty()) {
    g_lastSpriteVertices[static_cast<size_t>(open.pass)] = work->sprite_vertices.size();
    if (offscreen) {
      renderCommandBufferAdd(renderGetDevice(), std::move(work));
    } else {
      renderDeviceAddToFrame(open.pass, open.view, {std::move(work)});
    }
  }
  open.pass = PassId::kCount;
}

}  // namespace detip::native::render
