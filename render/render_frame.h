#pragma once

// The frame API (docs/native_renderer.md 3.4): a frame is built on the game's side as records added to named passes,
// then handed to the render thread, which walks the frame script (frame/frame_script.h) and records each pass's
// records on the frame.
//
//   render::Frame& frame = renderer.BeginFrame(setup);                    // game thread
//   render::Pass& opaque = renderer.BeginPass(frame, PassId::kOpaque, view); // the job that builds the pass
//   opaque.Add(std::make_shared<const ModelWork>(...));
//   renderer.EndFrame(frame);                                           // to the render thread; waits for space
//
// A record is immutable once added (std::shared_ptr<const Work>), so the jobs that build records never share state
// with the render thread. A pass belongs to the one job that builds it; where two producers add to one pass (the
// opaque models, the ground and the race in kOpaque) each takes a producer slot of its own, recorded in slot order.

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "render/render_types.h"

namespace detip::native::render {

namespace frame {
struct FrameContext;
}

namespace overlay {
struct OverlayFrame;
}

namespace raytracing {
class RayGather;
}

// The groups of forward draws the Deferred Pass option shows alone (deferred/deferred_pass_view.h), a bit each.
constexpr uint32_t kDrawGroupFur = 1;          // a fur's shells
constexpr uint32_t kDrawGroupGrass = 2;        // the grass shells, the long grass fins and patches
constexpr uint32_t kDrawGroupWater = 4;        // the water's quad and meshes
constexpr uint32_t kDrawGroupTransparent = 8;  // blended models
constexpr uint32_t kDrawGroupParticles = 16;   // the particles' draws
constexpr uint32_t kDrawGroupCount = 5;

// A record of draws: built anywhere, recorded on the render thread at its place in its pass.
class Work {
 public:
  virtual ~Work() = default;
  // Records on the frame (frame/frame_context.h); false when it could not, which the frame counts as dropped.
  virtual bool Record(frame::FrameContext& context) const = 0;
  // Compute work the record's draws, or later ones, read in this frame (the fur physics prepass): recorded before any
  // pass of the frame, outside every render pass, in the order the records were added, on a device with compute
  // (rhi::DeviceFeatures::compute). Nothing for most records.
  virtual void RecordCompute([[maybe_unused]] frame::FrameContext& context) const {}
  // The deferred renderer's opaque pass (docs/native_deferred.md 2.1 and 4.3): the draws that have a G-buffer form
  // written into the G-buffer, on the context's G-buffer targets. True when draws are left for the forward step after
  // the lighting, which records the record again with context.deferred_remainder set, and Record then draws only what
  // this did not. A record without a G-buffer form draws nothing here and is left whole, so the deferred path never
  // loses a draw.
  virtual bool RecordGBuffer([[maybe_unused]] frame::FrameContext& context) const { return true; }
  // Whether the record has draws of a G-buffer form, which RecordGBuffer may fill. The records before the first that
  // has are drawn forward before the fill, in their order, as the forward path draws them first: a backdrop the scene
  // draws behind everything (the journal's) is then under what the fill writes, not over it.
  virtual bool MayFillGBuffer() const { return false; }
  // The record's geometry as ray queries see it (raytracing/ray_scene.h): each mesh it draws that the frame's top level
  // structure can hold, with where the record puts it in the world. Nothing for most records.
  virtual void GatherRays([[maybe_unused]] raytracing::RayGather& gather) const {}
  // What the record draws that glows but the frame's ray scene does not hold, for the emitters of the ray traced lights
  // and the bounce alone (raytracing/ray_emitters.h, docs/native_sdl_raytracing.md 19): the glowing particles' quads
  // and the cursor's tops, in the world through `view`, the camera of the record's pass. Nothing for most records.
  virtual void GatherGlow([[maybe_unused]] raytracing::RayGather& gather, [[maybe_unused]] const View& view) const {}
  // The draw groups (kDrawGroup*) the record has draws of, for the Deferred Pass option's views of them, which record it
  // again with frame::FrameContext::draw_groups set: Record then draws only its draws of those groups. 0 for most.
  virtual uint32_t DrawGroups() const { return 0; }
  // Whether the record is a model faded by drawing a checker of its pixels, which the frame smooths once the scene is done
  // (frame/frame_fade_smooth.h).
  virtual bool Faded() const { return false; }
  // Whether the record, first in its pass, draws the whole of the pass's colour target from other targets, so that the frame
  // need not put there what it would only draw over (frame/frame_script.h). When it cannot draw, it puts the scene's colour
  // there itself (frame::FrameContext::CopySceneColour).
  virtual bool DrawsWhole() const { return false; }
  // Whether the record reads the scene's colour as copied before the transparent pass (Target::kSceneColourCopy): the
  // water, what refracts the scene. A frame without such a record makes no copy.
  virtual bool ReadsSceneCopy() const { return false; }
};

struct FrameSetup {
  uint32_t width = 1280;   // the frame's targets, in pixels
  uint32_t height = 720;
  float display_aspect = 16.0f / 9.0f;  // the picture's shape, which the UI is placed for
  float shown_aspect = 0.0f;            // the shape the present shows it at in the window; display_aspect when 0
  uint64_t tick = 0;
  float clear_colour[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // the scene's clear colour (kMain at kOpaque)
};

class Pass {
 public:
  // In order, from the thread that owns this pass.
  void Add(std::shared_ptr<const Work> work) { works_.push_back(std::move(work)); }
  const View& view() const { return view_; }

 private:
  friend class Frame;
  friend class Renderer;

  View view_;
  bool begun_ = false;
  std::vector<std::shared_ptr<const Work>> works_;
};

// A pass drawn into a render texture (textures/render_textures.h) ahead of the frame's script: one face of a cube (the
// water's environment cube) or a 2D texture. Its depth is the render texture's own, cleared to 0 (the reversed depth)
// as the pass begins; its colour is cleared first when `clear` is set. Its records see the pass's view, whose viewport
// is in the texture's pixels (the whole texture when it names none).
struct Offscreen {
  TextureId texture;
  uint32_t face = 0;  // 0 to 5 of a cube: +X, -X, +Y, -Y, +Z, -Z
  bool clear = true;
  float clear_colour[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

class Frame {
 public:
  // Producers that may add to one pass, each in a slot of its own.
  static constexpr uint32_t kProducers = 4;

  const FrameSetup& setup() const { return setup_; }
  // The overlay drawn over this frame when it is presented (overlay::Capture), from ImGui's thread.
  void SetOverlay(std::shared_ptr<const overlay::OverlayFrame> overlay) { overlay_ = std::move(overlay); }
  // The frame is not to be seen: its offscreen passes and uploads are done, and the last frame's picture is presented again.
  void Hold() { held_ = true; }

 private:
  friend class Renderer;

  // An offscreen pass and where it draws, in the order they were begun.
  struct OffscreenPass {
    Offscreen target;
    Pass pass;
  };

  void Clear();

  FrameSetup setup_;
  std::deque<OffscreenPass> offscreen_;
  std::array<std::array<Pass, kProducers>, size_t(PassId::kCount)> passes_;
  std::shared_ptr<const overlay::OverlayFrame> overlay_;
  bool held_ = false;
};

}  // namespace detip::native::render
