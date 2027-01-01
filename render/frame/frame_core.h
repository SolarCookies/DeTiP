#pragma once

// The frame core: the device on a surface (render/rhi/rhi.h, the build's backend), the frame's command list, what every
// pass binds (frame_bindings.h), and the present of the frame's front image with an overlay drawn over it.
//
// One render thread owns it: Commands opens the frame's command list, passes record on it, Present ends the frame. The
// GPU works on at most kFramesInFlight frames at once; the backend keeps everything a frame in flight uses alive.

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_present.h"
#include "render/frame/frame_shaders.h"
#include "render/render_surface.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

// What a frame shows: an image the passes drew, and the aspect it is shown at (its own when 0).
struct FrontImage {
  rhi::Texture* texture = nullptr;
  uint32_t width = 0;
  uint32_t height = 0;
  float aspect = 0.0f;
};

// The GPU timestamps a timed frame writes (docs/native_profiling.md 13), in the order written: the frame's start, then
// the end of its uploads, its compute, its offscreen passes, each of the frame script's 16 passes, the overlay drawn into
// the frame, and the present. The time between a mark and the one before is the GPU's time for what ends at it.
enum class GpuMark : uint8_t {
  kStart,
  kUploads,
  kCompute,
  kOffscreen,
  kPassFirst,
  kPassLast = kPassFirst + 16,
  kInFrame,
  kPresent,
  kCount,
};

class FrameCore {
 public:
  struct Options {
    rhi::Driver driver = rhi::Driver::kAuto;
    bool validation = false;
    bool vsync = true;
    std::filesystem::path shader_folder = DefaultShaderFolder();
    std::filesystem::path pipeline_list;  // rhi::DeviceOptions::pipeline_list and pipeline_list_shipped
    std::filesystem::path pipeline_list_shipped;
    bool ray_queries = false;  // rhi::DeviceOptions::ray_queries
  };

  // Drawn after the front image, into the render pass on the swapchain image (the UI's overlays, ImGui).
  using Overlay = std::function<void(rhi::CommandList* commands, const rhi::RenderPassDesc& target, uint32_t width, uint32_t height)>;

  FrameCore() = default;
  ~FrameCore();
  FrameCore(const FrameCore&) = delete;
  FrameCore& operator=(const FrameCore&) = delete;

  // A device on the surface; false (logged) when it cannot be made. The surface must outlive Stop. Opens the first
  // frame, whose command list uploads the null textures.
  bool Start(const Surface& surface, const Options& options);
  void Stop();
  bool started() const { return device_ != nullptr; }

  // The device, null before Start and after Stop.
  rhi::Device* device() const { return device_.get(); }
  // How the last Start went: the drivers tried, and the message for the player when none could be used.
  const rhi::DeviceReport& device_report() const { return report_; }
  FrameBindings& bindings() { return bindings_; }

  // Render thread: the frame's command list, opened on first use once the frame in flight in its slot has finished.
  rhi::CommandList* Commands();

  // Render thread: whether the frames opened from now on time their GPU work, writing their marks (GpuMark).
  void SetGpuTiming(bool on) { gpu_timing_ = on; }
  // The open frame's timestamps up to `mark`, any skipped written at the same point so a frame's marks leave no gap.
  // Nothing when the frame is not timed or the device has no timestamps.
  void Mark(GpuMark mark);
  // The marks of the frame the device last finished with, read as Commands opened this one: milliseconds after its
  // start for each mark it wrote (GpuMark's order); empty when it wrote none.
  const std::vector<double>& last_gpu_marks() const { return last_gpu_marks_; }
  // Frames presented so far.
  uint64_t frame() const { return frames_.load(std::memory_order_relaxed); }

  // Any thread: whether presents wait for the display's refresh.
  void SetVsync(bool vsync);
  // Render thread: the ramp the next present draws through.
  void SetGammaRamp(const GammaRamp& ramp) { present_.SetGammaRamp(ramp); }

  // Ends the frame: the swapchain image cleared to black, the front image (if any) fitted onto it, the overlay drawn,
  // the frame submitted and the image presented. The swapchain follows the surface's size by itself.
  void Present(const FrontImage& front, const Overlay& overlay = {});

 private:
  std::unique_ptr<rhi::Device> device_;
  rhi::DeviceReport report_;
  rhi::CommandList* commands_ = nullptr;  // the open frame's, or null
  bool gpu_timing_ = false;
  uint32_t next_mark_ = 0;  // the open frame's next GpuMark to write
  std::vector<double> last_gpu_marks_;
  std::atomic<uint64_t> frames_{0};

  FrameBindings bindings_;
  FramePresent present_;
};

}  // namespace detip::native::render::frame
