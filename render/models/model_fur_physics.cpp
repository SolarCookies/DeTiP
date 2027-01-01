// The fur physics prepass recorded on the frame (model_fur_physics.h): a compute pass per dispatch, writing the
// dispatch's tip buffer from its vertices, triangle list, last frame's tips and blend shapes (shaders/
// render_fur_physics.hlsl).

#include "render/models/model_fur_physics.h"

#include <algorithm>
#include <cstring>
#include <unordered_set>

#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/models/model_buffers.h"
#include "render/render_log.h"

namespace detip::native::render::models {

namespace {

constexpr uint32_t kThreadsPerGroup = 64;  // render_fur_physics.hlsl [numthreads]

// FurPhysicsConstants in shaders/render_fur_physics.hlsl, row for row.
struct FurPhysicsConstants {
  float world[4][4];
  float fur[4];        // the hair length, the anchor's distance, the reach, the share kept
  uint32_t skin[4];    // ModelSkinning, the bone influences, the palette's first register, the indices
  uint32_t blend[4];   // the targets, the node's vertices
  float blend_weights[2][4];
  uint32_t blend_targets[2][4];
};

struct FurPhysicsBones {
  float rows[kMaxBones * 3][4];
};

// The tip buffers written in the frame being recorded.
struct WrittenTips {
  uint64_t frame = UINT64_MAX;
  std::unordered_set<uint32_t> buffers;

  std::unordered_set<uint32_t>& Of(uint64_t now) {
    if (frame != now) {
      frame = now;
      buffers.clear();
    }
    return buffers;
  }
};

// The blend shape slot's buffer for a fur without deltas: a small zeroed storage buffer the shader never reads (its
// blend count is 0). Binding the vertices there instead put one buffer in two storage slots of a pass, which D3D12's
// debug layer reports as a resource state mismatch on every dispatch.
struct NoDeltas {
  rhi::BufferPtr buffer;

  const rhi::Buffer* Get(frame::FrameContext& context) {
    if (!buffer) {
      static constexpr uint8_t kZeros[16] = {};
      buffer = context.device->CreateBuffer({sizeof(kZeros), rhi::kUsageStorage, "fur physics no deltas"});
      if (buffer) {
        context.commands->UploadBuffer(buffer.get(), 0, kZeros);
      }
    }
    return buffer.get();
  }
};

}  // namespace

void FurPhysicsWork::RecordCompute(frame::FrameContext& context) const {
  if (dispatches.empty() || !context.buffers) {
    return;
  }
  const rhi::ComputePipeline* pipeline = context.device->GetComputePipeline("FurPhysicsCS");
  if (!pipeline) {
    return;
  }
  std::unordered_set<uint32_t>& written = context.cache->Get<WrittenTips>().Of(context.frame);
  static bool logged = false;
  if (!logged) {
    logged = true;
    LogInfo("models: the fur physics prepass runs on the GPU (compute), {} dispatches for the first furry model", dispatches.size());
  }
  rhi::CommandList* commands = context.commands;
  FurPhysicsBones palette{};
  for (const FurPhysicsDispatch& d : dispatches) {
    rhi::Buffer* vertices = context.buffers->Get(d.vertices);
    rhi::Buffer* indices = context.buffers->Get(d.indices);
    rhi::Buffer* previous = context.buffers->Get(d.previous);
    rhi::Buffer* tips = context.buffers->Get(d.tips);
    if (!vertices || !indices || !previous || !tips || d.index_count == 0) {
      continue;
    }
    // Without its deltas the vertices move by no blend shape; the slot still holds a buffer of its own (NoDeltas).
    rhi::Buffer* deltas = d.deltas ? context.buffers->Get(d.deltas) : nullptr;
    const uint32_t blend_count = deltas ? std::min(d.blend_count, kMaxBlendTargets) : 0;

    FurPhysicsConstants constants{};
    std::memcpy(constants.world, world, sizeof(constants.world));
    constants.fur[0] = d.length;
    constants.fur[1] = d.anchor;
    constants.fur[2] = d.reach;
    constants.fur[3] = d.keep;
    const uint32_t bone_count = std::min(d.bone_count, kMaxBones);
    const bool skinned = d.skinning != ModelSkinning::kNone && bone_count != 0 && size_t(d.first_bone + bone_count) * 12 <= bones.size();
    constants.skin[0] = uint32_t(skinned ? d.skinning : ModelSkinning::kNone);
    constants.skin[1] = d.bone_influences;
    constants.skin[2] = palette_base;
    constants.skin[3] = d.index_count;
    constants.blend[0] = blend_count;
    constants.blend[1] = d.vertex_count;
    for (uint32_t k = 0; k < blend_count; ++k) {
      constants.blend_weights[k / 4][k % 4] = d.blend_weights[k];
      constants.blend_targets[k / 4][k % 4] = d.blend_targets[k];
    }
    // The rows past the palette are zero, as for the model's draws.
    std::memset(palette.rows, 0, sizeof(palette.rows));
    if (skinned) {
      std::memcpy(palette.rows, bones.data() + size_t(d.first_bone) * 12, size_t(bone_count) * 12 * sizeof(float));
    }

    const rhi::Buffer* const written_buffers[] = {tips};
    commands->BeginComputePass(written_buffers);
    commands->SetComputePipeline(pipeline);
    const rhi::Buffer* const no_deltas = deltas ? nullptr : context.cache->Get<NoDeltas>().Get(context);
    if (!deltas && !no_deltas) {
      continue;
    }
    const rhi::Buffer* const inputs[] = {vertices, indices, previous, deltas ? deltas : no_deltas};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, inputs);
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    commands->PushUniforms(rhi::Stage::kCompute, 1, palette);
    commands->Dispatch((d.index_count + kThreadsPerGroup - 1) / kThreadsPerGroup);
    commands->EndComputePass();
    written.insert(d.tips.value);
  }
}

bool FurTipsWritten(frame::FrameContext& context, BufferId tips) {
  return tips && context.cache->Get<WrittenTips>().Of(context.frame).contains(tips.value);
}

}  // namespace detip::native::render::models
