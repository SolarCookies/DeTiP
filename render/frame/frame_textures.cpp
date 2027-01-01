#include "render/frame/frame_textures.h"

#include <algorithm>

#include "render/frame/frame_targets.h"
#include "render/textures/installed_textures.h"
#include "render/textures/pattern_textures.h"
#include "render/textures/render_textures.h"
#include "render/textures/stream_textures.h"

namespace detip::native::render::frame {

void FrameTextures::Init(InstalledTextures* installed, FrameTargets* targets, StreamTextures* streams, RenderTextures* renders, PatternTextures* patterns) {
  installed_ = installed;
  targets_ = targets;
  streams_ = streams;
  renders_ = renders;
  patterns_ = patterns;
}

void FrameTextures::Shutdown() {
  installed_ = nullptr;
  targets_ = nullptr;
  streams_ = nullptr;
  renders_ = nullptr;
  patterns_ = nullptr;
}

TextureBinding FrameTextures::Bind(rhi::CommandList* commands, const TextureRef& ref) {
  if (IsTargetTexture(ref.texture)) {
    return targets_->Bind(TargetOf(ref.texture), ref.sampling);
  }
  if (IsStreamTexture(ref.texture)) {
    return streams_->Bind(ref);
  }
  if (IsRenderTexture(ref.texture)) {
    return renders_->Bind(ref);
  }
  if (IsPatternTexture(ref.texture)) {
    return patterns_->Bind(ref);
  }
  return installed_->Bind(commands, ref);
}

bool FrameTextures::Average(const TextureRef& ref, float out[3]) const {
  if (IsPatternTexture(ref.texture)) {
    return patterns_->Average(ref.texture, out);
  }
  if (!IsInstalledTexture(ref.texture)) {
    return false;
  }
  return installed_->Average(ref.texture, out);
}

bool FrameTextures::Sample(const TextureRef& ref, float u, float v, float out[3]) const {
  if (!IsInstalledTexture(ref.texture)) {
    return false;
  }
  return installed_->Sample(ref.texture, ref.frame, ref.sampling, u, v, out);
}

uint32_t FrameTextures::Frames(const TextureRef& ref) const {
  if (!IsInstalledTexture(ref.texture)) {
    return 1;
  }
  const TextureInfo* const info = installed_->Info(ref.texture);
  return info != nullptr ? std::max(info->frames, 1u) : 1;
}

}  // namespace detip::native::render::frame
