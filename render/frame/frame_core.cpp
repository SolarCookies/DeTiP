#include "render/frame/frame_core.h"

#include "render/render_log.h"

namespace detip::native::render::frame {

FrameCore::~FrameCore() {
  Stop();
}

bool FrameCore::Start(const Surface& surface, const Options& options) {
  if (device_) {
    return true;
  }
  rhi::DeviceOptions device_options;
  device_options.driver = options.driver;
  device_options.validation = options.validation;
  device_options.vsync = options.vsync;
  device_options.shader_folder = options.shader_folder;
  device_options.pipeline_list = options.pipeline_list;
  device_options.pipeline_list_shipped = options.pipeline_list_shipped;
  device_options.ray_queries = options.ray_queries;
  device_ = rhi::Device::Create(surface, device_options, &report_);
  if (!device_) {
    LogError("frame: could not create a device on the window");
    return false;
  }
  if (!bindings_.Init(device_.get(), Commands()) || !present_.Init(device_.get())) {
    LogError("frame: could not set up the frame's bindings or the present");
    Stop();
    return false;
  }
  LogInfo("frame: {} ({}){}", device_->api_name(), device_->adapter_name(), options.validation ? ", validation on" : "");
  return true;
}

void FrameCore::Stop() {
  if (!device_) {
    return;
  }
  if (commands_) {
    device_->SubmitFrame();
    commands_ = nullptr;
  }
  device_->WaitIdle();
  present_.Shutdown();
  bindings_.Shutdown();
  device_.reset();
}

rhi::CommandList* FrameCore::Commands() {
  if (!commands_) {
    commands_ = device_->BeginFrame();
    device_->LastTimestamps(last_gpu_marks_);
    next_mark_ = 0;
    Mark(GpuMark::kStart);
  }
  return commands_;
}

void FrameCore::Mark(GpuMark mark) {
  if (!gpu_timing_ || !commands_ || uint32_t(mark) >= device_->timestamp_capacity()) {
    return;
  }
  while (next_mark_ <= uint32_t(mark)) {
    commands_->WriteTimestamp(next_mark_++);
  }
}

void FrameCore::SetVsync(bool vsync) {
  if (device_) {
    device_->SetVsync(vsync);
  }
}

void FrameCore::Present(const FrontImage& front, const Overlay& overlay) {
  if (!device_ || device_->lost()) {
    return;
  }
  rhi::CommandList* commands = Commands();
  if (rhi::Texture* image = device_->AcquireSwapchain()) {
    const uint32_t width = image->desc.width, height = image->desc.height;
    rhi::RenderPassDesc target;
    target.colour_count = 1;
    target.colours[0].texture = image;
    target.colours[0].load = rhi::LoadOp::kClear;
    target.colours[0].clear = {0.0f, 0.0f, 0.0f, 1.0f};
    present_.UploadRamp(commands);
    commands->BeginRenderPass(target);
    if (front.texture) {
      present_.Draw(commands, target, front.texture, front.width, front.height, width, height, front.aspect);
    }
    if (overlay) {
      overlay(commands, target, width, height);
    }
    commands->EndRenderPass();
  }
  Mark(GpuMark::kPresent);
  device_->SubmitFrame();
  commands_ = nullptr;
  frames_.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace detip::native::render::frame
