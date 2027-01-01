// Geometry buffers made once and kept (model_buffers.h).

#include "render/models/model_buffers.h"

#include "core/profile.h"
#include "render/render_log.h"

namespace detip::native::render::models {

BufferId ModelBuffers::Create(std::vector<uint8_t> bytes, BufferUse use, const char* name) {
  const BufferId id{next_.fetch_add(1, std::memory_order_relaxed)};
  std::lock_guard lock(mutex_);
  requests_.push_back({id, use, name, std::move(bytes), false});
  return id;
}

void ModelBuffers::Release(BufferId buffer) {
  if (!buffer) {
    return;
  }
  std::lock_guard lock(mutex_);
  requests_.push_back({buffer, BufferUse::kVertex, "", {}, true});
}

void ModelBuffers::Update(BufferId buffer, std::vector<uint8_t> bytes) {
  if (!buffer || bytes.empty()) {
    return;
  }
  std::lock_guard lock(mutex_);
  requests_.push_back({buffer, BufferUse::kVertex, "", std::move(bytes), false, true});
}

void ModelBuffers::Detach() {
  buffers_.clear();
  updated_.clear();
  std::lock_guard lock(mutex_);
  requests_.clear();
  device_ = nullptr;
}

void ModelBuffers::Run(rhi::CommandList* commands) {
  DETIP_ZONE("model buffers");
  std::vector<Request> requests;
  {
    std::lock_guard lock(mutex_);
    requests.swap(requests_);
  }
  for (Request& request : requests) {
    if (request.release) {
      buffers_.erase(request.id.value);
      updated_.erase(request.id.value);
      continue;
    }
    if (request.bytes.empty() || !device_) {
      continue;
    }
    // An update uploads into the buffer it names; at another size the buffer is made again, as it was made.
    rhi::BufferDesc desc;
    if (request.update) {
      const auto it = buffers_.find(request.id.value);
      if (it == buffers_.end()) {
        continue;  // released before its update came
      }
      updated_.insert(request.id.value);
      if (it->second->desc.size == request.bytes.size()) {
        commands->UploadBuffer(it->second.get(), 0, request.bytes);
        continue;
      }
      desc = it->second->desc;
      desc.size = request.bytes.size();
      rhi::BufferPtr buffer = device_->CreateBuffer(desc);
      if (!buffer) {
        LogError("models: a {} byte buffer ({}) could not be made", request.bytes.size(), desc.name);
        continue;
      }
      commands->UploadBuffer(buffer.get(), 0, request.bytes);
      it->second = std::move(buffer);
      continue;
    }
    // Vertex and index data is read as storage too: a blend shape target's deltas (shaders/render_model.hlsl,
    // ModelBlendVS), and the fur physics prepass' vertices and triangle lists (shaders/render_fur_physics.hlsl).
    desc.size = request.bytes.size();
    desc.name = request.name;
    switch (request.use) {
      case BufferUse::kVertex: desc.usage = rhi::kUsageVertex | rhi::kUsageStorage; break;
      case BufferUse::kIndex: desc.usage = rhi::kUsageIndex | rhi::kUsageStorage; break;
      case BufferUse::kComputeVertex: desc.usage = rhi::kUsageVertex | rhi::kUsageStorage | rhi::kUsageComputeWrite; break;
    }
    if (request.use != BufferUse::kComputeVertex && device_->features().ray_queries) {
      desc.usage |= rhi::kUsageRayInput;  // the meshes ray queries build their structures from (raytracing/ray_scene.h)
    }
    rhi::BufferPtr buffer = device_->CreateBuffer(desc);
    if (!buffer) {
      LogError("models: a {} byte buffer ({}) could not be made", request.bytes.size(), request.name);
      continue;
    }
    commands->UploadBuffer(buffer.get(), 0, request.bytes);
    buffers_[request.id.value] = std::move(buffer);
  }
}

rhi::Buffer* ModelBuffers::Get(BufferId buffer) const {
  const auto it = buffers_.find(buffer.value);
  return it == buffers_.end() ? nullptr : it->second.get();
}

}  // namespace detip::native::render::models
