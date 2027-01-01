#include "render/frame/frame_context.h"

#include "render/frame/frame_targets.h"

namespace detip::native::render::frame {

void FrameContext::Resume() {
  if (!has_targets() || (commands->in_render_pass() && commands->render_pass_serial() == pass_serial)) {
    return;
  }
  commands->BeginRenderPass(first_begin.value_or(pass_targets));
  first_begin.reset();
  pass_serial = commands->render_pass_serial();
}

void FrameContext::CopySceneColour() {
  rhi::Texture* scene = targets->Texture(Target::kSceneColour);
  rhi::Texture* target = ColourTexture();
  if (colours[0] != Target::kPost || !scene || !target) {
    return;
  }
  if (commands->in_render_pass()) {
    commands->EndRenderPass();
  }
  commands->CopyTexture({target}, {scene});
  if (first_begin) {
    first_begin->colours[0].load = rhi::LoadOp::kLoad;
  }
  Resume();
}

rhi::Viewport FrameContext::FullViewport() const {
  rhi::Viewport viewport;
  viewport.width = float(width);
  viewport.height = float(height);
  return viewport;
}

rhi::Rect FrameContext::FullScissor() const {
  return {0, 0, int32_t(width), int32_t(height)};
}

rhi::Viewport FrameContext::ViewViewport() const {
  rhi::Viewport viewport = FullViewport();
  if (view && view->viewport.width > 0.0f && view->viewport.height > 0.0f) {
    viewport.x = view->viewport.x * viewport_scale;
    viewport.y = view->viewport.y * viewport_scale;
    viewport.width = view->viewport.width * viewport_scale;
    viewport.height = view->viewport.height * viewport_scale;
  }
  return viewport;
}

rhi::Texture* FrameContext::ColourTexture() const {
  return pass_targets.colour_count ? pass_targets.colours[0].texture : nullptr;
}

}  // namespace detip::native::render::frame
