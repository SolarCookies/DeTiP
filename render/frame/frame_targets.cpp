#include "render/frame/frame_targets.h"

#include <algorithm>

#include "render/frame/frame_bindings.h"
#include "render/render_log.h"
#include "render/render_quality.h"

namespace detip::native::render::frame {

namespace {

constexpr rhi::Format kColour = rhi::Format::kRGBA8;
constexpr rhi::Format kDepth = rhi::Format::kD32S8;
constexpr rhi::Format kShadow = rhi::Format::kD32;
constexpr rhi::Format kDepthCopy = rhi::Format::kR32Float;
// The G-buffer (docs/native_deferred.md 2.2): half floats where a value needs its alpha or more than 0 to 1, packed
// floats for the colours that do not.
constexpr rhi::Format kGBufferColour = rhi::Format::kRGBA16Float;
constexpr rhi::Format kGBufferPacked = rhi::Format::kRG11B10Float;

constexpr uint32_t kSunShadowSize = kGameSunShadowSize;

// The sun shadow maps' side at the Shadow Resolution option (render_quality.h). Off keeps a one texel map, cleared to
// the far depth and drawn into by nothing, so every point that reads it is lit.
uint32_t SunShadowSize() {
  switch (quality::Shadows()) {
    case quality::ShadowResolution::kOff: return 1;
    case quality::ShadowResolution::kHalf: return kSunShadowSize / 2;
    case quality::ShadowResolution::kOriginal: return kSunShadowSize;
    case quality::ShadowResolution::kDouble: return kSunShadowSize * 2;
    case quality::ShadowResolution::kQuadruple: return kSunShadowSize * 4;
  }
  return kSunShadowSize;
}

// A cube shadow face's side at the Shadow Resolution option, as the sun's: Off keeps one texel a face, cleared and
// drawn into by nothing.
uint32_t CubeShadowFaceSize() {
  switch (quality::Shadows()) {
    case quality::ShadowResolution::kOff: return 1;
    case quality::ShadowResolution::kHalf: return kGameCubeShadowFaceSize / 2;
    case quality::ShadowResolution::kOriginal: return kGameCubeShadowFaceSize;
    case quality::ShadowResolution::kDouble: return kGameCubeShadowFaceSize * 2;
    case quality::ShadowResolution::kQuadruple: return kGameCubeShadowFaceSize * 4;
  }
  return kGameCubeShadowFaceSize;
}

constexpr TargetSpec kSpecs[] = {
    {"sun shadow 0", kShadow, TargetSize::kSunShadow, true, false},
    {"sun shadow 1", kShadow, TargetSize::kSunShadow, true, false},
    {"cube shadow", kShadow, TargetSize::kCubeShadow, true, false},
    {"screen mask", kColour, TargetSize::kFull, false, false},
    {"screen mask depth", kDepth, TargetSize::kFull, true, false},
    {"reflection", kColour, TargetSize::kHalf, false, false},
    {"reflection depth", kDepth, TargetSize::kHalf, true, false},
    {"main", kColour, TargetSize::kFull, false, false},
    {"main depth", kDepth, TargetSize::kFull, true, false},
    {"scene colour", kColour, TargetSize::kFull, false, false},
    {"scene colour copy", kColour, TargetSize::kFull, false, false},
    {"scene depth", kDepthCopy, TargetSize::kFull, false, false},
    {"post", kColour, TargetSize::kFull, false, false},
    {"post depth", kDepth, TargetSize::kFull, true, false},
    {"downsample", kColour, TargetSize::kHalf, false, false},
    {"front", kColour, TargetSize::kFull, false, false},
    {"g-buffer base", kGBufferColour, TargetSize::kFull, false, false, true},
    {"g-buffer normal", kGBufferColour, TargetSize::kFull, false, false, true},
    {"g-buffer specular", kGBufferPacked, TargetSize::kFull, false, false, true},
    {"g-buffer rim", kGBufferPacked, TargetSize::kFull, false, false, true},
    {"g-buffer emissive", kGBufferPacked, TargetSize::kFull, false, false, true},
};
static_assert(std::size(kSpecs) == size_t(Target::kCount), "a spec per target");

std::array<uint32_t, 2> SizeOf(TargetSize size, uint32_t width, uint32_t height) {
  switch (size) {
    case TargetSize::kFull: return {width, height};
    case TargetSize::kHalf: return {std::max(width / 2, 1u), std::max(height / 2, 1u)};
    case TargetSize::kSunShadow: return {SunShadowSize(), SunShadowSize()};
    case TargetSize::kCubeShadow: return {CubeShadowFaceSize() * kCubeShadowFacesAcross, CubeShadowFaceSize() * kCubeShadowFacesDown};
  }
  return {width, height};
}

}  // namespace

const TargetSpec& FrameTargets::Spec(Target target) {
  return kSpecs[size_t(target)];
}

void FrameTargets::Init(rhi::Device* device, FrameBindings* bindings) {
  device_ = device;
  bindings_ = bindings;
  width_ = height_ = 0;
}

void FrameTargets::Shutdown() {
  Release();
  deferred_ = false;
  bindings_ = nullptr;
  device_ = nullptr;
}

void FrameTargets::Release() {
  for (Entry& entry : entries_) {
    entry = {};  // the backend keeps a texture while frames in flight use it
  }
  width_ = height_ = 0;
}

bool FrameTargets::Make(size_t index, uint32_t width, uint32_t height) {
  const TargetSpec& spec = kSpecs[index];
  Entry& entry = entries_[index];
  const std::array<uint32_t, 2> size = SizeOf(spec.size, width, height);
  entry.width = size[0];
  entry.height = size[1];
  rhi::TextureDesc desc;
  desc.type = spec.cube ? rhi::TextureType::kCube : rhi::TextureType::k2D;
  desc.width = entry.width;
  desc.height = entry.height;
  desc.format = spec.format;
  desc.usage = rhi::kUsageSampled | (spec.depth ? rhi::kUsageDepthTarget : rhi::kUsageColourTarget);
  desc.name = spec.name;
  entry.texture = device_->CreateTexture(desc);
  ++made_;
  if (!entry.texture) {
    LogError("frame: could not create the {} target ({}x{})", spec.name, entry.width, entry.height);
    return false;
  }
  return true;
}

bool FrameTargets::Resize(uint32_t width, uint32_t height) {
  if (width == width_ && height == height_ && entries_[0].texture) {
    const uint32_t sunShadow = SunShadowSize();
    const uint32_t cubeShadow = CubeShadowFaceSize() * kCubeShadowFacesAcross;
    if (entries_[size_t(Target::kSunShadow0)].width == sunShadow && entries_[size_t(Target::kSunShadow1)].width == sunShadow && entries_[size_t(Target::kCubeShadow)].width == cubeShadow) {
      return true;
    }
    // Only the Shadow Resolution option changed: the shadow maps alone are made again.
    for (const Target target : {Target::kSunShadow0, Target::kSunShadow1, Target::kCubeShadow}) {
      if (!Make(size_t(target), width, height)) {
        Release();
        return false;
      }
    }
    return true;
  }
  Release();
  for (size_t i = 0; i < entries_.size(); ++i) {
    if (kSpecs[i].deferred && !deferred_) {
      continue;
    }
    if (!Make(i, width, height)) {
      Release();
      return false;
    }
  }
  width_ = width;
  height_ = height;
  return true;
}

void FrameTargets::ReleaseDeferred() {
  for (size_t i = 0; i < entries_.size(); ++i) {
    if (kSpecs[i].deferred) {
      entries_[i] = {};  // the backend keeps a texture while frames in flight use it
    }
  }
  deferred_ = false;
}

bool FrameTargets::SetDeferred(bool held) {
  if (held == deferred_) {
    return true;
  }
  if (!held) {
    ReleaseDeferred();
    return true;
  }
  deferred_ = true;
  if (width_ == 0 || height_ == 0) {
    return true;  // made with the first Resize
  }
  for (size_t i = 0; i < entries_.size(); ++i) {
    if (kSpecs[i].deferred && !Make(i, width_, height_)) {
      ReleaseDeferred();
      return false;
    }
  }
  return true;
}

TextureBinding FrameTargets::Bind(Target target, const Sampling& sampling) {
  TextureBinding binding;
  const bool cube = target < Target::kCount && kSpecs[size_t(target)].cube;
  binding.kind = cube ? TextureKind::kCube : TextureKind::k2D;
  binding.texture = bindings_->null_texture(binding.kind);
  binding.sampler = bindings_->Sampler(sampling);
  if (target >= Target::kCount || !entries_[size_t(target)].texture) {
    return binding;
  }
  const Entry& entry = entries_[size_t(target)];
  binding.texture = entry.texture.get();
  binding.width = entry.width;
  binding.height = entry.height;
  binding.found = true;
  return binding;
}

rhi::RenderPassDesc FrameTargets::Pass(std::span<const Target> colours, Target depth) const {
  rhi::RenderPassDesc pass;
  for (Target colour : colours) {
    if (pass.colour_count < rhi::kMaxColourTargets) {
      pass.colours[pass.colour_count++].texture = Texture(colour);
    }
  }
  pass.depth.texture = Texture(depth);
  return pass;
}

}  // namespace detip::native::render::frame
