#pragma once

// The frame's named targets (docs/native_renderer.md 3.3): the game's render targets and resolve destinations as
// textures keyed by Target, sized from the frame's setup, each drawn into and sampled by later passes (render_types.h
// TargetTexture). This replaces the old game's FrameTargets, which kept the game's EDRAM surfaces by
// guest address and the resolve destinations by guest base.
//
// Sizes: the full targets at the frame's size, the reflection and the downsample at half of it, the sun shadow
// cascades at 1344 x 1344 and the point light cube at 512 x 512, as the game makes them (docs/re/frame.md 1.1). The
// sun shadow cascades follow the Shadow Resolution option (render_quality.h), made again when it changes.
// Formats: the game's A8R8G8B8 targets as RGBA8, its depth (D24S8 and the float D24FS8) as D32S8, the shadow maps as
// D32, the scene depth copies as R32_FLOAT (frame_depth_resolve.h).

#include <array>
#include <cstdint>
#include <span>
#include <utility>

#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render::frame {

class FrameBindings;

// The sun shadow maps' side as the game makes them, and as its shadow passes' viewports name it.
inline constexpr uint32_t kGameSunShadowSize = 1344;

// The point light's cube shadow (g_pointShadowCubeTex, a 512 x 512 cube on the console). Natively its six faces lie side
// by side in one 2D map, three across and two down in the console's face order (+X, -X, +Y on top, -Y, +Z, -Z below),
// so its passes and its lookups work alike on every backend. Its passes' viewports name a face in the game's 512 pixels.
inline constexpr uint32_t kGameCubeShadowFaceSize = 512;
inline constexpr uint32_t kCubeShadowFacesAcross = 3;
inline constexpr uint32_t kCubeShadowFacesDown = 2;

enum class TargetSize : uint8_t { kFull, kHalf, kSunShadow, kCubeShadow };

struct TargetSpec {
  const char* name;
  rhi::Format format;
  TargetSize size;
  bool depth;
  bool cube;
  bool deferred = false;  // the deferred renderer's G-buffer: made only while SetDeferred holds it
};

class FrameTargets {
 public:
  static const TargetSpec& Spec(Target target);

  void Init(rhi::Device* device, FrameBindings* bindings);
  void Shutdown();

  // Every target at the frame's size, made again (the old ones retired) when it changed. False when one could not be.
  bool Resize(uint32_t width, uint32_t height);
  // The deferred renderer's G-buffer targets (docs/native_deferred.md 4.4) made at the frame's size, or let go. Made again
  // with every Resize while held. False when one could not be made (none is held then). A texture let go stays alive
  // while frames in flight use it.
  bool SetDeferred(bool held);
  bool deferred() const { return deferred_; }
  // How many targets have been made: unchanged, every target is the texture it was.
  uint64_t made() const { return made_; }
  uint32_t frame_width() const { return width_; }
  uint32_t frame_height() const { return height_; }

  rhi::Texture* Texture(Target target) const { return target < Target::kCount ? entries_[size_t(target)].texture.get() : nullptr; }
  // The texture itself, to keep it alive past a resize.
  rhi::TexturePtr Shared(Target target) const { return entries_[size_t(target)].texture; }
  uint32_t Width(Target target) const { return entries_[size_t(target)].width; }
  uint32_t Height(Target target) const { return entries_[size_t(target)].height; }
  // The textures of two targets of the same size and format traded, what each held now the other's.
  void Trade(Target a, Target b) { std::swap(entries_[size_t(a)].texture, entries_[size_t(b)].texture); }
  // A target as a draw binds it: its texture and the sampling's sampler.
  TextureBinding Bind(Target target, const Sampling& sampling);

  // A render pass on these colour targets and depth target (Target::kCount for none), loading what they hold.
  rhi::RenderPassDesc Pass(std::span<const Target> colours, Target depth) const;

 private:
  struct Entry {
    rhi::TexturePtr texture;
    uint32_t width = 0, height = 0;
  };

  void Release();
  // One target made at the frame's size; false (logged) when it could not be.
  bool Make(size_t index, uint32_t width, uint32_t height);
  void ReleaseDeferred();

  rhi::Device* device_ = nullptr;
  bool deferred_ = false;
  FrameBindings* bindings_ = nullptr;
  uint32_t width_ = 0, height_ = 0;
  uint64_t made_ = 0;
  std::array<Entry, size_t(Target::kCount)> entries_;
};

}  // namespace detip::native::render::frame
