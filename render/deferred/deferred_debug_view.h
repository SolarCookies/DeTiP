#pragma once

// The Deferred Pass option's views (deferred/deferred_pass_view.h, docs/native_deferred.md 11.19), drawn by the
// renderer: the G-buffer's targets read straight, the lighting's parts drawn by the lighting pass again into targets of
// their own, and the scene copied at two points of the opaque step. Nothing of it runs while the option is at Final.
//
// A frame goes: BeginFrame as its recording starts; AfterLighting and AfterOpaque from the deferred opaque step
// (Renderer::RecordOpaqueDeferred); as the UI step begins, the forward draw groups the view shows (Fur, Grass, Water,
// Transparents, Particles) drawn again by the renderer, each alone into its DrawGroupTarget (Renderer::RecordDrawGroups),
// then DrawPass for a single pass under the UI; DrawMosaic once the script is done, for Debug, into the front image with
// the picture and its UI in the middle; EndFrame to say what was shown. Render thread only.

#include <array>
#include <cstdint>

#include "render/deferred/deferred_lighting.h"
#include "render/deferred/deferred_pass_view.h"
#include "render/frame/frame_target.h"
#include "render/render_frame.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::deferred {

class DebugView {
 public:
  // The view this frame draws, the option's as the frame starts (so one frame draws one view throughout).
  void BeginFrame();
  bool active() const { return view_ != PassView::kFinal; }

  // Straight after the lighting pass, on its context: the lighting's parts the view shows, each by the lighting pass
  // again into its own target, the lit scene copied from `main`, and the camera the Depth view measures from.
  void AfterLighting(frame::FrameContext& light, const View& view, const LightTable& lights, const rhi::Buffer* point_lights, const RayLightInputs& rays, Target main);
  // After the opaque step's forward draws: the scene copied from `main`, and the point lights the step lit with (the
  // grass shells', for their drawing again).
  void AfterOpaque(frame::FrameContext& context, Target main);

  // The forward draw groups (render_frame.h kDrawGroup*) this frame's view shows, 0 for none; the targets a group is
  // drawn into alone, over black and over white (`over_white`), at the size of `main` in half floats (null when they
  // cannot be made), from which its view takes its own colour and how much it covers; that a group had draws this
  // frame; and the point lights to draw them with.
  uint32_t DrawGroupsWanted() const;
  frame::FrameTarget* DrawGroupTarget(frame::FrameContext& context, uint32_t group, bool over_white, Target main);
  void DrewGroup(uint32_t group);
  const rhi::Buffer* point_lights() const { return point_lights_; }

  // A single pass's view, as the UI step begins: drawn over the whole post surface, which the UI then draws over.
  void DrawPass(frame::FrameContext& context);
  // Debug, once the script is done: the front image redrawn as the passes on their tiles round the picture, the post
  // surface with its UI, in the middle.
  void DrawMosaic(frame::FrameContext& context);

  // The frame's view and its passes that had anything to show, for the HUD's labels.
  void EndFrame();

 private:
  // A pass's view: where its source is and how the view shader reads it.
  struct Source {
    const rhi::Texture* texture = nullptr;
    const rhi::Sampler* sampler = nullptr;
    uint32_t width = 0, height = 0;
    uint32_t reading = 0;  // shaders/render_deferred_view.hlsl kRead*
    const rhi::Texture* over_white = nullptr;  // kReadGroup: the group drawn over white
  };

  bool Needs(PassView pass) const;
  uint32_t GroupsNeeded() const;  // the draw groups the view shows, drawn deferred or not
  void Activate(PassView pass) { active_ |= 1u << uint32_t(pass); }
  bool Ready(frame::FrameContext& context);
  void Capture(frame::FrameContext& context, frame::FrameTarget& target, Target main);
  Source SourceOf(frame::FrameContext& context, PassView pass);
  // `pass` drawn over the rectangle (in the target's pixels) of the render pass open on `context`.
  void DrawView(frame::FrameContext& context, PassView pass, const rhi::Viewport& rect);
  void DrawSource(frame::FrameContext& context, const Source& source, const rhi::Viewport& rect);

  PassView view_ = PassView::kFinal;
  bool drawn_deferred_ = false;  // the frame's opaque step was lit deferred, so its G-buffer is this frame's
  uint32_t active_ = 0;          // a bit per PassView

  // The lit camera, for Depth.
  float inv_view_projection_[4][4] = {};
  float view_viewport_[4] = {};
  float camera_[4] = {};
  uint32_t row_kinds_ = 0;  // 2 bits per light row: its LightKind

  rhi::Device* device_ = nullptr;
  const rhi::Shader* vs_ = nullptr;
  const rhi::Shader* ps_ = nullptr;
  const rhi::GraphicsPipeline* pipeline_ = nullptr;
  rhi::Format pipeline_format_ = rhi::Format::kUnknown;
  frame::FrameTarget light_;      // LightingOutput::kLight
  frame::FrameTarget terms_;      // LightingOutput::kTerms
  frame::FrameTarget pools_;      // LightingOutput::kPools
  frame::FrameTarget bounce_;     // LightingOutput::kBounce
  frame::FrameTarget lit_scene_;  // the scene after the lighting
  frame::FrameTarget opaque_;     // the scene after the opaque step
  std::array<frame::FrameTarget, kDrawGroupCount> groups_;        // each draw group alone over black, by its bit's index
  std::array<frame::FrameTarget, kDrawGroupCount> groups_white_;  // and over white
  const rhi::Buffer* point_lights_ = nullptr;
};

}  // namespace detip::native::render::deferred
