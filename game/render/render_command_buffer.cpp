// The render jobs' command buffers as lists of records (render_command_buffer.h).

#include "game/render/render_command_buffer.h"

#include <deque>
#include <mutex>
#include <optional>
#include <vector>

#include "render/frame/frame_view_work.h"
#include "render/models/model_work.h"
#include "render/render_frame.h"

namespace detip::native::render {

namespace {

// A run of a buffer's records: the pass they are for (or the offscreen pass), its view and the records.
struct Section {
  PassId pass = PassId::kCount;
  std::optional<Offscreen> offscreen;
  View view;
  std::vector<std::shared_ptr<const Work>> works;
};

struct CommandBuffer {
  std::vector<Section> sections;
};

// Every buffer made, by handle less one. A deque keeps them in place while more are made.
struct CommandBuffers {
  std::mutex mutex;
  std::deque<CommandBuffer> buffers;
};

CommandBuffers& Buffers() {
  static CommandBuffers* const buffers = new CommandBuffers();
  return *buffers;
}

CommandBuffer* Find(uint32_t handle) {
  CommandBuffers& all = Buffers();
  const std::lock_guard lock(all.mutex);
  return handle != 0 && handle <= all.buffers.size() ? &all.buffers[handle - 1] : nullptr;
}

}  // namespace

uint32_t renderCommandBufferCreate() {
  CommandBuffers& all = Buffers();
  const std::lock_guard lock(all.mutex);
  all.buffers.emplace_back();
  return static_cast<uint32_t>(all.buffers.size());
}

void renderCommandBufferBegin(gpu::D3DDevice* device, uint32_t buffer, PassId pass, const View& view) {
  device->recording = buffer;
  if (CommandBuffer* const commands = Find(buffer); commands != nullptr) {
    commands->sections.clear();
    commands->sections.push_back({pass, std::nullopt, view, {}});
  }
}

void renderCommandBufferNextPass(const gpu::D3DDevice* device, PassId pass, const View& view) {
  if (CommandBuffer* const commands = device != nullptr ? Find(device->recording) : nullptr; commands != nullptr) {
    commands->sections.push_back({pass, std::nullopt, view, {}});
  }
}

void renderCommandBufferEnd(gpu::D3DDevice* device) {
  device->recording = 0;
}

void renderCommandBufferAdd(const gpu::D3DDevice* device, std::shared_ptr<const Work> work) {
  CommandBuffer* const commands = device != nullptr ? Find(device->recording) : nullptr;
  if (commands != nullptr && !commands->sections.empty()) {
    commands->sections.back().works.push_back(std::move(work));
  }
}

void renderCommandBufferSetView(const gpu::D3DDevice* device, const View& view) {
  renderCommandBufferAdd(device, std::make_shared<const frame::ViewWork>(view));
}

void renderDeviceEnableAlphaToMask(gpu::D3DDevice* device, uint32_t offsets) {
  if (device != nullptr) {
    device->alphaToMask = models::kAlphaToMaskOn | (offsets & 0xFF);
  }
}

void renderCommandBufferRun(uint32_t buffer) {
  const CommandBuffer* const commands = Find(buffer);
  if (commands == nullptr) {
    return;
  }
  for (const Section& section : commands->sections) {
    if (section.offscreen) {
      renderDeviceAddOffscreenToFrame(*section.offscreen, section.view, section.works);
    } else if (section.pass != PassId::kCount) {
      renderDeviceAddToFrame(section.pass, section.view, section.works);
    }
  }
}

void renderDeviceBeginOffscreen(gpu::D3DDevice* device, const View& view) {
  if (device == nullptr || device->offscreen != 0) {
    return;
  }
  // Each thread keeps one buffer for its offscreen passes, made at its first (a device draws on one thread at a time).
  static thread_local uint32_t buffer = 0;
  if (buffer == 0) {
    buffer = renderCommandBufferCreate();
  }
  device->offscreenSaved = device->recording;
  device->offscreen = buffer;
  device->recording = buffer;
  if (CommandBuffer* const commands = Find(buffer); commands != nullptr) {
    commands->sections.clear();
    commands->sections.push_back({PassId::kCount, std::nullopt, view, {}});
  }
}

void renderDeviceSetOffscreenView(gpu::D3DDevice* device, const View& view) {
  if (device == nullptr || device->offscreen == 0) {
    return;
  }
  if (CommandBuffer* const commands = Find(device->offscreen); commands != nullptr && !commands->sections.empty()) {
    commands->sections.back().view = view;
  }
}

void renderDeviceEndOffscreen(gpu::D3DDevice* device, const Offscreen& target) {
  if (device == nullptr || device->offscreen == 0) {
    return;
  }
  // The section was begun without its texture, which the resolve names.
  if (CommandBuffer* const commands = Find(device->offscreen); commands != nullptr && !commands->sections.empty()) {
    commands->sections.back().offscreen = target;
  }
  renderCommandBufferRun(device->offscreen);
  device->recording = device->offscreenSaved;
  device->offscreen = 0;
  device->offscreenSaved = 0;
}

}  // namespace detip::native::render
