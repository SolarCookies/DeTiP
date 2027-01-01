#include "render/textures/pattern_textures.h"

#include <algorithm>
#include <chrono>
#include <utility>

#include "core/profile.h"
#include "render/frame/frame_bindings.h"
#include "render/render_log.h"

namespace detip::native::render {

PatternTextures::~PatternTextures() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  changed_.notify_all();
  if (worker_.joinable()) {
    worker_.join();
  }
}

TextureId PatternTextures::Create(std::string name, Reader read) {
  std::lock_guard lock(mutex_);
  for (uint32_t slot = 0; slot < kCapacity; ++slot) {
    Slot& at = slots_[slot];
    // A slot whose texture the render thread has not let go of yet stays taken.
    if (at.live || at.released || at.texture) {
      continue;
    }
    at = {.live = true, .generation = at.generation + 1, .name = std::move(name), .read = std::move(read)};
    queue_.push_back(slot);
    if (!worker_.joinable()) {
      worker_ = std::thread([this] { WorkerMain(); });
    }
    changed_.notify_one();
    return PatternTexture(slot, at.generation);
  }
  LogWarn("pattern textures: all {} are in use, {} is not drawn", kCapacity, name);
  return {};
}

PatternTextures::Slot* PatternTextures::Find(TextureId texture) {
  if (!IsPatternTexture(texture)) {
    return nullptr;
  }
  Slot& at = slots_[PatternSlotOf(texture)];
  return at.live && (at.generation & kPatternGenerationMask) == PatternGenerationOf(texture) ? &at : nullptr;
}

void PatternTextures::Refresh(TextureId texture) {
  std::lock_guard lock(mutex_);
  if (const uint32_t slot = PatternSlotOf(texture); Find(texture) != nullptr && !std::ranges::contains(queue_, slot)) {
    queue_.push_back(slot);
    changed_.notify_one();
  }
}

void PatternTextures::Release(TextureId texture) {
  std::lock_guard lock(mutex_);
  if (Slot* const at = Find(texture); at != nullptr) {
    at->live = false;
    at->released = true;
    at->read = nullptr;
    at->levels.reset();
  }
}

void PatternTextures::SetLargest(uint32_t largest) {
  std::lock_guard lock(mutex_);
  if (largest == largest_ || largest == 0) {
    return;
  }
  largest_ = largest;
  for (uint32_t slot = 0; slot < kCapacity; ++slot) {
    slots_[slot].said = false;  // the sizes are others now
    if (slots_[slot].live && !std::ranges::contains(queue_, slot)) {
      queue_.push_back(slot);
    }
  }
  changed_.notify_one();
}

PatternTextures::Levels PatternTextures::LevelsFor(PartPicture picture, uint32_t largest) {
  Levels levels{.format = rhi::Format::kR8};
  for (PartPicture& level : LevelsOf(HeldTo(std::move(picture), largest))) {
    levels.width = std::max(levels.width, level.width);
    levels.height = std::max(levels.height, level.height);
    levels.texels.push_back(std::move(level.parts));
  }
  return levels;
}

PatternTextures::Levels PatternTextures::LevelsFor(MapPicture picture, uint32_t largest) {
  constexpr uint32_t kAverageSide = 64;  // the level the average is taken from is no wider, as an installed texture's
  Levels levels{.format = rhi::Format::kRGBA8};
  for (MapPicture& level : LevelsOf(HeldTo(std::move(picture), std::max(largest / 2, 1u)))) {
    levels.width = std::max(levels.width, level.width);
    levels.height = std::max(levels.height, level.height);
    if (!levels.average && level.width <= kAverageSide) {
      levels.average = ShedColour(level);
    }
    levels.texels.push_back(std::move(level.rgba));
  }
  return levels;
}

void PatternTextures::WorkerMain() {
  DETIP_THREAD_NAME("pattern reader");
  std::unique_lock lock(mutex_);
  while (true) {
    changed_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
    if (stopping_) {
      return;
    }
    const uint32_t slot = queue_.front();
    queue_.pop_front();
    const Slot& at = slots_[slot];
    if (!at.live || !at.read) {
      continue;  // released before its turn
    }
    const Reader read = at.read;
    const uint32_t generation = at.generation;
    const uint32_t largest = largest_;
    const std::string name = at.name;
    const bool said = std::exchange(slots_[slot].said, true);
    lock.unlock();
    const auto start = std::chrono::steady_clock::now();
    std::optional<Picture> picture = read();
    const auto [width, height] = picture ? std::visit([](const auto& read_picture) { return std::pair(read_picture.width, read_picture.height); }, *picture) : std::pair(0u, 0u);
    std::optional<Levels> levels;
    if (width != 0 && height != 0) {
      levels = std::visit([&](auto& read_picture) { return LevelsFor(std::move(read_picture), largest); }, *picture);
      size_t bytes = 0;
      for (const std::vector<uint8_t>& level : levels->texels) {
        bytes += level.size();
      }
      const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
      if (!said) {  // once, not at each refresh
        LogInfo("pattern textures: {}: {}x{} drawn at {}x{}, {} levels, {:.1f} MiB, read in {:.0f} ms", name, width, height, levels->width, levels->height, levels->texels.size(), double(bytes) / (1024.0 * 1024.0), took.count());
      }
    } else if (!said) {
      LogWarn("pattern textures: {} could not be read; the pinata keeps its own colours there", name);
    }
    lock.lock();
    if (Slot& now = slots_[slot]; levels && now.live && now.generation == generation) {
      now.levels = std::move(levels);
    }
  }
}

void PatternTextures::Attach(rhi::Device* device, frame::FrameBindings* bindings) {
  device_ = device;
  bindings_ = bindings;
}

void PatternTextures::Detach() {
  std::lock_guard lock(mutex_);
  queue_.clear();
  for (Slot& at : slots_) {
    at = {.generation = at.generation + 1};
  }
  device_ = nullptr;
  bindings_ = nullptr;
}

void PatternTextures::Run(rhi::CommandList* commands) {
  if (device_ == nullptr || bindings_ == nullptr) {
    return;
  }
  std::lock_guard lock(mutex_);
  for (Slot& at : slots_) {
    if (at.released) {
      at = {.generation = at.generation};  // the backend keeps the texture while frames in flight read it
    } else if (at.live && at.levels) {
      Upload(commands, at);
    }
  }
}

void PatternTextures::Upload(rhi::CommandList* commands, Slot& at) {
  const Levels levels = std::move(*std::exchange(at.levels, std::nullopt));
  rhi::TextureDesc desc;
  desc.width = levels.width;
  desc.height = levels.height;
  desc.levels = uint32_t(levels.texels.size());
  desc.format = levels.format;
  desc.name = "pattern " + at.name;
  rhi::TexturePtr texture = device_->CreateTexture(desc);
  if (!texture) {
    LogError("pattern textures: the device refused {} at {}x{}", at.name, desc.width, desc.height);
    return;
  }
  for (uint32_t level = 0; level < desc.levels; ++level) {
    commands->UploadTexture({texture.get(), 0, level}, levels.texels[level]);
  }
  at.texture = std::move(texture);
  at.width = desc.width;
  at.height = desc.height;
  at.average = levels.average;
  ++at.uploads;
}

TextureBinding PatternTextures::Bind(const TextureRef& ref) {
  TextureBinding binding;
  if (bindings_ == nullptr) {
    return binding;
  }
  binding.texture = bindings_->null_texture(TextureKind::k2D);
  binding.sampler = bindings_->Sampler(ref.sampling);
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(ref.texture);
  if (at == nullptr || !at->texture) {
    return binding;
  }
  binding.texture = at->texture.get();
  binding.width = at->width;
  binding.height = at->height;
  binding.revision = at->uploads;
  binding.found = true;
  return binding;
}

bool PatternTextures::Average(TextureId texture, float out[3]) {
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(texture);
  if (at == nullptr || !at->texture || !at->average) {
    return false;
  }
  std::ranges::copy(*at->average, out);
  return true;
}

}  // namespace detip::native::render
