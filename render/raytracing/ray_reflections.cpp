#include "render/raytracing/ray_reflections.h"

#include <array>
#include <cstdlib>

#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_log.h"

namespace detip::native::render::raytracing {

namespace {

// The frame's reflections kept for the draws of every step after the ray scene is built.
struct KeptReflections {
  uint64_t frame = ~uint64_t(0);
  FrameReflections reflections;
  bool logged = false;
};

}  // namespace

bool ReflectView() {
  static const bool on = [] {
    const char* value = std::getenv("DETIP_REFLECT_VIEW");
    return value != nullptr && value[0] == '1';
  }();
  return on;
}

const FrameReflections& FrameReflectionsOf(const frame::FrameContext& context) {
  static const FrameReflections kNone;
  const KeptReflections& kept = context.cache->Get<KeptReflections>();
  return kept.frame == context.frame ? kept.reflections : kNone;
}

void KeepReflections(frame::FrameContext& context, const RayScene& scene, quality::RayReflections mode) {
  KeptReflections& kept = context.cache->Get<KeptReflections>();
  if (mode == quality::RayReflections::kOff || scene.top() == nullptr || scene.materials() == nullptr || scene.uvs() == nullptr) {
    return;
  }
  kept.frame = context.frame;
  kept.reflections = {mode, scene.top(), scene.atlas(), scene.materials(), scene.uvs()};
  if (!kept.logged) {
    LogInfo("raytracing: the first frame with ray traced reflections ({})", mode == quality::RayReflections::kAll ? "the water and the shiny surfaces" : "the water");
    kept.logged = true;
  }
}

void BindReflections(rhi::CommandList* commands, const FrameReflections& reflections, uint32_t first_storage) {
  const std::array<const rhi::Buffer*, 2> storage = {reflections.materials, reflections.uvs};
  commands->SetStorageBuffers(rhi::Stage::kFragment, first_storage, storage);
  commands->SetFragmentAccelerationStructures(0, std::span(&reflections.top, 1));
}

}  // namespace detip::native::render::raytracing
