#pragma once

// What a pass's work records with on the frame: the device and the frame's command list (render/rhi/rhi.h), the targets
// the pass draws into, the pass's view, the bindings every draw shares (null textures and samplers), every texture a
// TextureRef can name, and the caches passes keep.
//
// The renderer begins the pass's render pass on its targets before the first record (its clears are that pass's load
// operations). A record draws into it after Resume, which begins it again (loading what is there) when a record before
// left it to draw into targets of its own or to copy: render passes and copies cannot nest.
//
// The HLSL ports' layout (shaders/render_slots.hlsli): a pass's constants are uniform slot 0 of the stages that read
// them, its textures fragment (or vertex) slots from 0.

#include <array>
#include <cstdint>
#include <optional>

#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::models {
class ModelBuffers;
}

namespace detip::native::render::deferred {
class LightTable;
}

namespace detip::native::render::frame {

class FrameBindings;
class FrameCache;
class FrameDepthResolve;
class FrameRectClear;
class FrameTargets;
class FrameTextures;

struct FrameContext {
  rhi::Device* device = nullptr;
  rhi::CommandList* commands = nullptr;
  PassId pass = PassId::kCount;
  const View* view = nullptr;
  // The targets the pass draws into (frame_script.h), the render pass of them, and their size in pixels. An offscreen
  // pass draws into a render texture instead: one colour, named kCount.
  std::array<Target, 2> colours{Target::kCount, Target::kCount};
  uint32_t colour_count = 0;
  Target depth = Target::kCount;
  rhi::RenderPassDesc pass_targets;  // every load kLoad: what Resume begins
  uint64_t pass_serial = 0;          // the command list's render pass that is the pass's own
  // The pass's first render pass, its clears as load operations, while it has not begun: a pass whose first record draws the
  // whole target is begun by that record's Resume, after the passes the record makes its sources in.
  std::optional<rhi::RenderPassDesc> first_begin;
  uint32_t width = 0, height = 0;
  // How many target pixels a pixel of the view's viewport is: 1, but the sun shadow maps' side over the game's 1344
  // when the Shadow Resolution option sizes them otherwise (the game's shadow passes name a 1344 texel viewport).
  float viewport_scale = 1.0f;
  uint64_t frame = 0;
  // The aspect ratio the frame is shown at: 16:9, or wider when the 3D view is widened to the display.
  float display_aspect = 16.0f / 9.0f;
  FrameBindings* bindings = nullptr;
  FrameTextures* textures = nullptr;
  FrameTargets* targets = nullptr;
  FrameRectClear* rect_clear = nullptr;
  FrameDepthResolve* depth_resolve = nullptr;
  FrameCache* cache = nullptr;  // what passes keep between frames
  models::ModelBuffers* buffers = nullptr;  // geometry made once (the models' meshes), by BufferId
  // The deferred renderer's opaque pass (render_frame.h, Work::RecordGBuffer): the frame's light table while the
  // G-buffer is filled and its draws are left out of the forward step after the lighting (deferred_remainder). Null
  // on the forward path.
  deferred::LightTable* lights = nullptr;
  bool deferred_remainder = false;
  // The improved lighting's point lights (deferred/deferred_lighting.h BuildPointLights) for the deferred renderer's
  // forward step after the lighting, which the grass shells read; null when the frame has none.
  const rhi::Buffer* point_lights = nullptr;
  // The Deferred Pass option's views of the forward draws (deferred/deferred_debug_view.h): when not 0, a record draws
  // only its draws of these groups (render_frame.h kDrawGroup*). 0 on every other recording: all of them.
  uint32_t draw_groups = 0;

  // Whether the pass has targets to draw into.
  bool has_targets() const { return pass_targets.colour_count != 0 || pass_targets.depth.texture != nullptr; }
  // The pass's render pass open again, as it was left, for the record's draws into the pass's targets.
  void Resume();
  // The scene's colour copied into the pass's first colour target, for a record that draws the whole of it and could not
  // (Work::DrawsWhole); nothing in another pass than the frame script's own.
  void CopySceneColour();
  // The formats of the pass's targets, for a pipeline that draws into them.
  void TargetFormats(rhi::GraphicsPipelineDesc& desc) const { pass_targets.TargetFormats(desc); }
  // A viewport over the whole of the targets, and its scissor.
  rhi::Viewport FullViewport() const;
  rhi::Rect FullScissor() const;
  // The view's viewport in pixels of the targets, the whole targets when it names none.
  rhi::Viewport ViewViewport() const;
  // The first colour target's texture, or null.
  rhi::Texture* ColourTexture() const;
};

}  // namespace detip::native::render::frame
