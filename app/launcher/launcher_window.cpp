#include "app/launcher/launcher_window.h"

#include <chrono>
#include <fstream>
#include <optional>
#include <string>
#include <thread>

#include <imgui.h>
#include <stb_image_write.h>

#include "platform/platform.h"
#include "platform/platform_imgui.h"
#include "render/render_log.h"

namespace detip::native::app::launcher {

namespace {

constexpr uint32_t kWidth = 1280;
constexpr uint32_t kHeight = 720;
// Between two frames nobody sees, which no display's refresh holds back.
constexpr std::chrono::milliseconds kUnseenWait{30};

void RenderLogToPlatform(render::LogLevel level, std::string_view text) {
  const platform::LogLevel platform_level = level == render::LogLevel::kError ? platform::LogLevel::kError : level == render::LogLevel::kWarn ? platform::LogLevel::kWarn : platform::LogLevel::kInfo;
  platform::LogWrite(platform_level, "launcher: " + std::string(text));
}

bool WritePng(const std::filesystem::path& file, const render::rhi::ReadImage& image) {
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  std::ofstream out(file, std::ios::binary);
  const auto write = [](void* stream, void* data, int bytes) { static_cast<std::ofstream*>(stream)->write(static_cast<const char*>(data), bytes); };
  return stbi_write_png_to_func(write, &out, int(image.width), int(image.height), 4, image.pixels.data(), int(image.row_bytes)) != 0 && out.good();
}

}  // namespace

bool LauncherWindow::Open(const Options& options) {
  is_hidden_ = options.hidden;
  render::SetLogSink(RenderLogToPlatform);
  platform::WindowDesc desc;
  desc.width = kWidth;
  desc.height = kHeight;
  desc.hidden = options.hidden;
  desc.opengl = render::rhi::WindowNeedsOpenGL(options.driver);
  if (!window_.Create(desc)) {
    return false;
  }
  surface_ = std::make_unique<render::WindowSurface>(window_);
  render::frame::FrameCore::Options core;
  core.driver = options.driver;
  core.validation = options.validation;
  core.shader_folder = platform::ShippedFolder() / "shaders";
  if (!core_.Start(*surface_, core) || !overlay_.Init(core_.device(), core_.bindings())) {
    platform::LogWarn("launcher: no graphics device for its window: {}", core_.device_report().failure);
    Close();
    return false;
  }
  ImGui::CreateContext();
  has_imgui_ = true;
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  if (!platform::imgui::Init(window_)) {
    Close();
    return false;
  }
  platform::imgui::TakeFingers(true);
  render::overlay::InitImGui();
  return true;
}

void LauncherWindow::Close() {
  if (has_imgui_) {
    render::overlay::ShutdownImGui();
    platform::imgui::TakeFingers(false);
    platform::imgui::Shutdown();
    ImGui::DestroyContext();
    has_imgui_ = false;
  }
  overlay_.Shutdown();
  core_.Stop();
  surface_.reset();
  window_.Destroy();
}

bool LauncherWindow::BeginFrame() {
  if (!platform::PumpEvents()) {
    return false;
  }
  if (is_hidden_ || window_.IsMinimised()) {
    std::this_thread::sleep_for(kUnseenWait);
  }
  if (uint32_t width = 0, height = 0; window_.TakeResize(width, height)) {
    surface_->Update(width, height);
  }
  platform::imgui::NewFrame();
  ImGui::NewFrame();
  return true;
}

std::shared_ptr<const render::overlay::OverlayFrame> LauncherWindow::Render() {
  ImGui::Render();
  std::shared_ptr<const render::overlay::OverlayFrame> frame = render::overlay::Capture(ImGui::GetDrawData());
  if (frame) {
    overlay_.ApplyImages(core_.Commands(), *frame);
  }
  return frame;
}

void LauncherWindow::EndFrame() {
  const std::shared_ptr<const render::overlay::OverlayFrame> frame = Render();
  core_.Present({}, [&](render::rhi::CommandList* commands, const render::rhi::RenderPassDesc& target, uint32_t width, uint32_t height) {
    if (frame) {
      overlay_.Draw(commands, target, width, height, *frame, false, textures_);
    }
  });
}

bool LauncherWindow::EndFrameInto(const std::filesystem::path& file) {
  const std::shared_ptr<const render::overlay::OverlayFrame> frame = Render();
  render::rhi::TextureDesc desc;
  desc.width = window_.PixelWidth();
  desc.height = window_.PixelHeight();
  desc.usage = render::rhi::kUsageSampled | render::rhi::kUsageColourTarget;
  desc.name = "launcher picture";
  const render::rhi::TexturePtr picture = core_.device()->CreateTexture(desc);
  if (!picture || !frame) {
    platform::LogWarn("launcher: {} could not be drawn", file.string());
    return false;
  }
  render::rhi::CommandList* const commands = core_.Commands();
  render::rhi::RenderPassDesc target;
  target.colour_count = 1;
  target.colours[0].texture = picture.get();
  target.colours[0].load = render::rhi::LoadOp::kClear;
  target.colours[0].clear = {0.0f, 0.0f, 0.0f, 1.0f};
  commands->BeginRenderPass(target);
  overlay_.Draw(commands, target, desc.width, desc.height, *frame, false, textures_);
  commands->EndRenderPass();
  core_.Present({picture.get(), desc.width, desc.height});
  const std::optional<render::rhi::ReadImage> image = core_.device()->ReadTexture(picture.get());
  if (!image || !WritePng(file, *image)) {
    platform::LogWarn("launcher: {} could not be written", file.string());
    return false;
  }
  platform::LogInfo("launcher: wrote {}", file.string());
  return true;
}

}  // namespace detip::native::app::launcher
