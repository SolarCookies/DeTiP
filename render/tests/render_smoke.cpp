// render_smoke: the renderer's smoke test. It opens the platform layer's window, starts the renderer on it, and builds
// frames through the frame API as the game will:
//
// * kOpaque: tiles of installed textures found by aid (and two of a model's private textures by name) drawn into the
//   main target: plain 2D textures in every installed format, sides that are not multiples of 4, a swizzled R8G8
//   texture, flipbooks, an array, cubes and a cube flipbook, and the mip levels of two textures.
// * kExposureBloom: the bloom of the post pass over the post surface (the frame script copies the scene there).
// * kUi: a UI pass of the game's UI shaders, a solid bar and an installed picture placed as XUI places them.
// * The overlay: an ImGui window showing an installed texture with ImGui::Image, and the renderer's counts.
//
// After two seconds the window is resized to 1000 x 760, which the swapchain follows, the frame fitted inside. It closes
// after a few seconds or on Escape.
//
//   render_smoke [--install <folder>] [--seconds <n>] [--screenshot <folder>] [--validation]
//
// --install is the install to read (only read), out/install/full by default. --screenshot writes: after the first
// second smoke_front.png, the frame's front image read back from the GPU (the game's frame, no overlay), and
// smoke_window.png, the window as the desktop shows it (PrintWindow, the overlay on top); after the resize
// smoke_window_resized.png. Exits 1 when the renderer cannot start, a texture is missing or fails to load, a record is
// dropped, or a screenshot fails.

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <miniz.h>

#include "platform/platform.h"
#include "platform/platform_imgui.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_textures.h"
#include "render/overlay/overlay.h"
#include "render/post/post_work.h"
#include "render/render_frame.h"
#include "render/render_log.h"
#include "render/render_surface.h"
#include "render/renderer.h"
#include "render/ui/ui_draw.h"

namespace {

using namespace detip::native;
using render::Aid;
using render::TextureId;

constexpr uint32_t kFrameWidth = 1280;
constexpr uint32_t kFrameHeight = 720;

// The platform layer's window as the renderer sees any window. The size is read on the render thread, so the game
// thread hands it over through atomics when the window reports a resize. (Moves to app with the main loop.)
class PlatformSurface final : public render::Surface {
 public:
  explicit PlatformSurface(const platform::Window& window) : window_(window) { Update(window.PixelWidth(), window.PixelHeight()); }

  render::SurfaceHandle NativeHandle() const override {
    const platform::WindowHandle handle = window_.NativeHandle();
    render::SurfaceHandle out;
    out.window = handle.window;
    out.display = handle.display;
    out.sdl_window = window_.SdlWindow();
    switch (handle.type) {
      case platform::WindowHandle::Type::kX11: out.type = render::SurfaceHandle::Type::kX11; break;
      case platform::WindowHandle::Type::kWayland: out.type = render::SurfaceHandle::Type::kWayland; break;
      case platform::WindowHandle::Type::kCocoa: out.type = render::SurfaceHandle::Type::kCocoa; break;
      default: out.type = render::SurfaceHandle::Type::kWin32; break;
    }
    return out;
  }

  render::SurfaceSize PixelSize() const override { return {width_.load(std::memory_order_relaxed), height_.load(std::memory_order_relaxed)}; }

  void Update(uint32_t width, uint32_t height) {
    width_.store(width, std::memory_order_relaxed);
    height_.store(height, std::memory_order_relaxed);
  }

 private:
  const platform::Window& window_;
  std::atomic<uint32_t> width_{0}, height_{0};
};

// How a tile reads its texture (render_smoke.hlsl).
enum class Read : uint32_t { kSampled = 0, kLevel = 1, kCube = 2 };

// One tile: which texture, which frame, how it is read and sampled.
struct Tile {
  TextureId texture;
  Read read = Read::kSampled;
  uint32_t level = 0;
  bool animated = false;  // the flipbook's frame at its frames per second
  uint16_t frame = 0;
  render::Sampling sampling = render::kLinearClamp;
  bool checker = true;
};

// render_smoke.hlsl's constants.
struct SmokeConstants {
  float rect[4];
  uint32_t texture[4];
  float params[4];
};

// The tiles of one frame as a record: the background, then seven tiles of 160 pixels a row, 16 apart, four rows.
class TileWork final : public render::Work {
 public:
  bool Record(render::frame::FrameContext& context) const override {
    Resources& r = context.cache->Get<Resources>();
    if (!r.Init(context)) {
      return false;
    }
    context.Resume();
    context.commands->SetPipeline(r.pipeline);
    context.commands->SetViewport(context.FullViewport());
    context.commands->SetScissor(context.FullScissor());
    Draw(context, background, 0.0f, 0.0f, float(context.width), float(context.height));
    constexpr float kTile = 160.0f, kGap = 16.0f;
    for (size_t i = 0; i < tiles.size(); ++i) {
      Draw(context, tiles[i], kGap + float(i % 7) * (kTile + kGap), kGap + float(i / 7) * (kTile + kGap), kTile, kTile);
    }
    return true;
  }

  Tile background;
  std::vector<Tile> tiles;
  double seconds = 0.0;

 private:
  // The pipeline for the main target, kept in the frame's cache.
  struct Resources {
    bool Init(const render::frame::FrameContext& context) {
      if (device == context.device) {
        return pipeline != nullptr;
      }
      *this = {};
      device = context.device;
      render::rhi::GraphicsPipelineDesc desc;
      context.TargetFormats(desc);
      desc.vertex = device->GetShader(render::rhi::Stage::kVertex, "SmokeTileVS");
      desc.fragment = device->GetShader(render::rhi::Stage::kFragment, "SmokeTilePS");
      desc.primitive = render::rhi::Primitive::kTriangleStrip;
      pipeline = device->GetPipeline(desc);
      return pipeline != nullptr;
    }

    render::rhi::Device* device = nullptr;
    const render::rhi::GraphicsPipeline* pipeline = nullptr;
  };

  // A tile: its texture in slot 0 (2D) or 1 (a cube), the null texture of the kind in the other.
  void Draw(render::frame::FrameContext& context, const Tile& tile, float left, float top, float width, float height) const {
    render::TextureRef ref{tile.texture, tile.frame, tile.sampling};
    const render::TextureInfo* info = context.textures->installed()->Info(tile.texture);
    if (tile.animated && info && info->frames > 1) {
      ref.frame = uint16_t(uint64_t(seconds * double(info->frames_per_second > 0.0f ? info->frames_per_second : 10.0f)) % info->frames);
    }
    const render::TextureBinding binding = context.textures->Bind(context.commands, ref);
    const std::array<render::rhi::TextureBinding, 2> slots = {context.bindings->Slot(binding), context.bindings->Slot(binding, render::TextureKind::kCube)};
    SmokeConstants constants = {};
    constants.rect[0] = left / float(context.width) * 2.0f - 1.0f;
    constants.rect[1] = 1.0f - top / float(context.height) * 2.0f;
    constants.rect[2] = (left + width) / float(context.width) * 2.0f - 1.0f;
    constants.rect[3] = 1.0f - (top + height) / float(context.height) * 2.0f;
    constants.texture[2] = uint32_t(tile.read);
    constants.texture[3] = tile.level;
    constants.params[0] = float(seconds * 0.6);
    constants.params[1] = tile.checker ? 1.0f : 0.0f;
    context.commands->SetTextures(render::rhi::Stage::kFragment, 0, slots);
    context.commands->PushUniformsBoth(0, constants);
    context.commands->Draw(4);
  }
};

// The textures the test reads, by aid, each with what it shows.
struct Wanted {
  Aid aid;
  const char* what;
};

constexpr Wanted kBackground = {0x029f57dd90e49960, "loading background 9, BC2 1280 x 720"};
constexpr Wanted kRow1[] = {
    {0x034c358ae8b09da7, "competition costalot yay, BC2 514 x 500 (rounded to blocks)"},
    {0x03f0d87751ee1c5a, "unlocked image animal 4, BC2 1267 x 714 (rounded to blocks)"},
    {0x03f78cae07cc36c7, "UI character beggar, BC2"},
    {0x0349dc88d660814f, "UI icon judge oldsworth, B8G8R8A8"},
    {0x02503cb8dc65dde7, "dark soil normal map, BC5 with 11 levels"},
    {0x03d5cf61dddda743, "shared 08fd8070, R8 (DXT3A) flipbook of 16 with mips"},
};
constexpr Wanted kRow2[] = {
    {0x03235e2e14e9f1cf, "grass fur, BC1 flipbook of 12 with mips"},
    {0x0214f418fb8a207a, "fog cube map, BC1 cube with 9 levels"},
    {0x02de721886b95dcc, "snowflake, the BC3 array, slice 0"},
    {0x02de721886b95dcc, "snowflake, the BC3 array, slice 1"},
    {0x0240f9cf783bba43, "glow spike 1, BC3 flipbook of 25"},
    {0x03cde192b76c179c, "joypad button A, BC2"},
};
constexpr Wanted kMipTexture = {0x03235e2e14e9f1cf, "grass fur's levels 0, 2, 4, 6, 7, 8, 9"};
constexpr Wanted kMipTexture2 = {0x03b898c963b9c06b, "rain spot's levels 0 to 6, B8G8R8A8"};
// A model's private textures have no aid of their own; they are found by name.
constexpr const char* kSwizzled = "aid_model_pinata_avatar_wateringcan_glass_default#1";  // R8G8, swizzle rg11
constexpr const char* kCubeFlipbook = "aid_model_pinata_background_homes_props_lights_volumelightfirefly#1";  // BC1 cube flipbook of 30

// Every texture the test draws, by aid or name; false when any is not in the install.
bool FindTiles(const render::Renderer& renderer, TileWork& work) {
  bool all = true;
  auto find = [&](const Wanted& wanted) {
    const TextureId id = renderer.FindTexture(wanted.aid);
    if (!id) {
      render::LogError("smoke: {:016x} ({}) is not in the install", wanted.aid, wanted.what);
      all = false;
    }
    return id;
  };
  auto find_name = [&](const char* name) {
    const TextureId id = renderer.textures().FindByName(name);
    if (!id) {
      render::LogError("smoke: {} is not in the install", name);
      all = false;
    }
    return id;
  };
  work.background = {find(kBackground), Read::kSampled, 0, false, 0, render::kLinearClamp, false};

  // Row 1: plain textures of every format, sides not multiples of 4, the swizzled R8G8.
  for (const Wanted& wanted : kRow1) {
    work.tiles.push_back({find(wanted), Read::kSampled, 0, true});
  }
  work.tiles.push_back({find_name(kSwizzled)});
  // Row 2: flipbooks, the cube and the cube flipbook turning, the array's two slices.
  const Read row2_reads[] = {Read::kSampled, Read::kCube, Read::kSampled, Read::kSampled, Read::kSampled, Read::kSampled};
  for (size_t i = 0; i < std::size(kRow2); ++i) {
    Tile tile{find(kRow2[i]), row2_reads[i], 0, i != 2 && i != 3};
    tile.frame = i == 3 ? 1 : 0;
    tile.sampling = i == 1 ? render::kLinearWrap : render::kLinearClamp;
    work.tiles.push_back(tile);
  }
  work.tiles.push_back({find_name(kCubeFlipbook), Read::kCube, 0, true, 0, render::kLinearWrap});
  // Rows 3 and 4: mip levels, read point sampled so each level's texels show.
  for (uint32_t level : {0u, 2u, 4u, 6u, 7u, 8u, 9u}) {
    work.tiles.push_back({find(kMipTexture), Read::kLevel, level, false, 0, render::kPointClamp});
  }
  for (uint32_t level = 0; level < 7; ++level) {
    work.tiles.push_back({find(kMipTexture2), Read::kLevel, level, false, 0, render::kPointClamp});
  }
  return all;
}

// UiConstants for a draw on the 1280 x 720 canvas, as XUI's device context sets them: WorldViewProj the identity in
// canvas pixels (rows 0, 1 and 3), InvViewport (rows 4 to 7) from canvas pixels to clip space, every clip plane open,
// the colour factor white.
render::ui::UiConstants CanvasConstants() {
  render::ui::UiConstants c{};
  c.vs[0][0] = 1.0f;
  c.vs[1][1] = 1.0f;
  c.vs[3][3] = 1.0f;
  c.vs[4][0] = 2.0f / render::ui::kCanvasWidth;
  c.vs[4][3] = -1.0f;
  c.vs[5][1] = -2.0f / render::ui::kCanvasHeight;
  c.vs[5][3] = 1.0f;
  c.vs[7][3] = 1.0f;
  for (auto& plane : c.clip_planes) {
    plane[3] = 1.0f;
  }
  c.ps[1][0] = c.ps[1][1] = c.ps[1][2] = c.ps[1][3] = 1.0f;
  c.target[2] = 1.0f / render::ui::kCanvasWidth;
  c.target[3] = -1.0f / render::ui::kCanvasHeight;
  return c;
}

// A rectangle of the canvas as two triangles, its uv over the whole of a texture.
std::vector<render::ui::UiVertex> CanvasRect(float left, float top, float right, float bottom) {
  const float corners[4][4] = {{left, top, 0.0f, 0.0f}, {right, top, 1.0f, 0.0f}, {left, bottom, 0.0f, 1.0f}, {right, bottom, 1.0f, 1.0f}};
  std::vector<render::ui::UiVertex> vertices;
  for (int corner : {0, 1, 2, 2, 1, 3}) {
    render::ui::UiVertex v{};
    v.position[0] = corners[corner][0];
    v.position[1] = corners[corner][1];
    v.uv[0] = corners[corner][2];
    v.uv[1] = corners[corner][3];
    v.colour[0] = v.colour[1] = v.colour[2] = v.colour[3] = 1.0f;
    vertices.push_back(v);
  }
  return vertices;
}

// The UI pass: a dark translucent bar along the bottom (kSolid) and the joypad's A button on it (kImage), as the HUD
// draws its prompts.
std::shared_ptr<const render::ui::UiWork> MakeUi(TextureId button) {
  auto work = std::make_shared<render::ui::UiWork>();
  render::ui::UiDraw bar;
  bar.program = render::ui::UiProgram::kSolid;
  bar.constants = CanvasConstants();
  bar.constants.ps[0][0] = 0.05f;
  bar.constants.ps[0][1] = 0.05f;
  bar.constants.ps[0][2] = 0.1f;
  bar.constants.ps[0][3] = 0.7f;
  bar.vertices = CanvasRect(0.0f, 664.0f, 1280.0f, 720.0f);
  work->draws.push_back(std::move(bar));
  render::ui::UiDraw image;
  image.program = render::ui::UiProgram::kImage;
  image.constants = CanvasConstants();
  image.textures[0] = render::TextureRef{button, 0, render::kLinearClamp};
  image.vertices = CanvasRect(1200.0f, 668.0f, 1248.0f, 716.0f);
  work->draws.push_back(std::move(image));
  for (render::ui::UiDraw& draw : work->draws) {
    render::ui::MeasureExtent(&draw);
  }
  return work;
}

// The post pass: bloom only, from level 2, as the gardens set it.
std::shared_ptr<const render::post::PostWork> MakePost() {
  auto work = std::make_shared<render::post::PostWork>();
  work->params.bloom = true;
  work->params.level = 2;
  work->params.blur_radius = 1.0f;
  work->params.bloom_strength = 1.1f;
  return work;
}

bool WritePng(const std::filesystem::path& file, const uint8_t* rgba, uint32_t width, uint32_t height) {
  size_t size = 0;
  void* png = tdefl_write_image_to_png_file_in_memory_ex(rgba, int(width), int(height), 4, &size, 6, MZ_FALSE);
  if (!png) {
    return false;
  }
  std::ofstream out(file, std::ios::binary);
  out.write(static_cast<const char*>(png), std::streamsize(size));
  mz_free(png);
  return bool(out);
}

// The window's client area as the desktop composes it, through PrintWindow (which sees flip model swapchains).
bool CaptureWindow(HWND window, const std::filesystem::path& file) {
  RECT rect = {};
  GetClientRect(window, &rect);
  const int width = rect.right - rect.left, height = rect.bottom - rect.top;
  if (width <= 0 || height <= 0) {
    return false;
  }
  HDC window_dc = GetDC(window);
  HDC memory_dc = CreateCompatibleDC(window_dc);
  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof(info.bmiHeader);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  HBITMAP bitmap = CreateDIBSection(window_dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  HGDIOBJ previous = SelectObject(memory_dc, bitmap);
  constexpr UINT kClientOnly = 0x1, kRenderFullContent = 0x2;
  const bool printed = PrintWindow(window, memory_dc, kClientOnly | kRenderFullContent) != 0;
  std::vector<uint8_t> rgba(size_t(width) * height * 4);
  if (printed) {
    const auto* bgra = static_cast<const uint8_t*>(bits);
    for (size_t i = 0; i < size_t(width) * height; ++i) {
      rgba[i * 4 + 0] = bgra[i * 4 + 2];
      rgba[i * 4 + 1] = bgra[i * 4 + 1];
      rgba[i * 4 + 2] = bgra[i * 4 + 0];
      rgba[i * 4 + 3] = 255;
    }
  }
  SelectObject(memory_dc, previous);
  DeleteObject(bitmap);
  DeleteDC(memory_dc);
  ReleaseDC(window, window_dc);
  return printed && WritePng(file, rgba.data(), uint32_t(width), uint32_t(height));
}

struct Arguments {
  std::filesystem::path install = "out/install/full";
  double seconds = 5.0;
  std::optional<std::filesystem::path> screenshots;
  bool validation = false;
};

std::optional<Arguments> ParseArguments(int argc, char** argv) {
  Arguments arguments;
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    const bool has_value = i + 1 < argc;
    if (arg == "--install" && has_value) {
      arguments.install = argv[++i];
    } else if (arg == "--seconds" && has_value) {
      arguments.seconds = std::atof(argv[++i]);
    } else if (arg == "--screenshot" && has_value) {
      arguments.screenshots = std::filesystem::path(argv[++i]);
    } else if (arg == "--validation") {
      arguments.validation = true;
    } else {
      std::fprintf(stderr, "usage: render_smoke [--install <folder>] [--seconds <n>] [--screenshot <folder>] [--validation]\n");
      return std::nullopt;
    }
  }
  return arguments;
}

// The renderer's lines into the platform layer's log.
void RenderLogToPlatform(render::LogLevel level, std::string_view text) {
  const platform::LogLevel platform_level = level == render::LogLevel::kError ? platform::LogLevel::kError : level == render::LogLevel::kWarn ? platform::LogLevel::kWarn : platform::LogLevel::kInfo;
  platform::LogWrite(platform_level, std::string("render: ") + std::string(text));
}

// The ImGui window: the competition picture through ImGui::Image, and the renderer's counts.
void BuildImGui(const render::Renderer& renderer, TextureId picture, double seconds) {
  ImGui::SetNextWindowPos(ImVec2(820.0f, 380.0f), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(300.0f, 0.0f), ImGuiCond_Always);
  ImGui::Begin("Installed texture");
  ImGui::TextUnformatted("aid 034c358ae8b09da7, BC2 514 x 500");
  ImGui::Image(render::overlay::TextureImage(picture), ImVec2(257.0f, 250.0f));
  const render::Renderer::Stats stats = renderer.stats();
  ImGui::Text("frames %llu, records %llu, dropped %llu", static_cast<unsigned long long>(stats.frames), static_cast<unsigned long long>(stats.recorded), static_cast<unsigned long long>(stats.dropped));
  ImGui::Text("%.1f s", seconds);
  ImGui::End();
}

}  // namespace

int main(int argc, char** argv) {
  const std::optional<Arguments> arguments = ParseArguments(argc, argv);
  if (!arguments) {
    return 1;
  }
  platform::PlatformOptions platform_options;
  platform_options.openAudio = false;
  platform_options.logFile.clear();
  platform_options.files.contentRoot = arguments->install / "content";
  platform_options.files.saveRoot = std::filesystem::temp_directory_path() / "detip_render_smoke";
  if (!platform::Init(platform_options)) {
    return 1;
  }
  render::SetLogSink(RenderLogToPlatform);
  platform::Window window;
  platform::WindowDesc desc;
  desc.title = "DeTiP native renderer: smoke test";
  desc.width = kFrameWidth;
  desc.height = kFrameHeight;
  if (!window.Create(desc)) {
    platform::Shutdown();
    return 1;
  }
  PlatformSurface surface(window);

  render::Renderer renderer;
  render::Renderer::Options options;
  options.install = arguments->install;
  options.validation = arguments->validation;
  int result = 0;
  auto tiles = std::make_shared<TileWork>();
  if (!renderer.Start(surface, options) || !FindTiles(renderer, *tiles)) {
    renderer.Stop();
    window.Destroy();
    platform::Shutdown();
    return 1;
  }
  const TextureId picture = renderer.FindTexture(kRow1[0].aid);
  const std::shared_ptr<const render::ui::UiWork> ui = MakeUi(renderer.FindTexture(kRow2[5].aid));
  const std::shared_ptr<const render::post::PostWork> post = MakePost();

  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::StyleColorsDark();
  platform::imgui::Init(window);
  render::overlay::InitImGui();

  std::atomic<int> front_result{-1};  // -1 not yet, 0 failed, 1 written
  bool shot = !arguments->screenshots;
  bool resized = false;
  bool resized_shot = !arguments->screenshots;
  const render::View view;
  const auto start = std::chrono::steady_clock::now();
  while (platform::PumpEvents()) {
    if (platform::input::KeyPressed(platform::input::Key::kEscape)) {
      break;
    }
    uint32_t width = 0, height = 0;
    if (window.TakeResize(width, height)) {
      surface.Update(width, height);
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (seconds >= arguments->seconds) {
      break;
    }

    // A frame as the game builds it: records into named passes, the overlay captured after ImGui renders.
    render::FrameSetup setup;
    setup.width = kFrameWidth;
    setup.height = kFrameHeight;
    setup.tick = uint64_t(seconds * 60.0);
    render::Frame& frame = renderer.BeginFrame(setup);
    auto frame_tiles = std::make_shared<TileWork>(*tiles);
    frame_tiles->seconds = seconds;
    renderer.BeginPass(frame, render::PassId::kOpaque, view).Add(std::move(frame_tiles));
    renderer.BeginPass(frame, render::PassId::kExposureBloom, view).Add(post);
    renderer.BeginPass(frame, render::PassId::kUi, view).Add(ui);
    platform::imgui::NewFrame();
    ImGui::NewFrame();
    BuildImGui(renderer, picture, seconds);
    ImGui::Render();
    frame.SetOverlay(render::overlay::Capture(ImGui::GetDrawData()));
    renderer.EndFrame(frame);

    if (!shot && seconds >= 1.0) {
      shot = true;
      std::filesystem::create_directories(*arguments->screenshots);
      const std::filesystem::path front_file = *arguments->screenshots / "smoke_front.png";
      renderer.ReadFront([front_file, &front_result](std::optional<render::rhi::ReadImage> image) { front_result = image && WritePng(front_file, image->pixels.data(), image->width, image->height) ? 1 : 0; });
      const bool written = CaptureWindow(static_cast<HWND>(window.NativeHandle().window), *arguments->screenshots / "smoke_window.png");
      render::LogInfo("smoke: the window {}", written ? "written" : "failed");
      if (!written) {
        result = 1;
      }
    }
    if (!resized && seconds >= 2.0) {
      resized = true;
      window.SetSize(1000, 760);
    }
    if (!resized_shot && seconds >= 2.5) {
      resized_shot = true;
      const bool written = CaptureWindow(static_cast<HWND>(window.NativeHandle().window), *arguments->screenshots / "smoke_window_resized.png");
      render::LogInfo("smoke: the resized window {}", written ? "written" : "failed");
      if (!written) {
        result = 1;
      }
    }
  }

  platform::imgui::Shutdown();
  render::overlay::ShutdownImGui();
  ImGui::DestroyContext();
  renderer.Stop();
  const render::Renderer::Stats stats = renderer.stats();
  const render::InstalledTextures::Stats& loaded = renderer.textures().stats();
  render::LogInfo("smoke: {} frames, {} records ({} dropped), {} textures loaded ({:.1f} MB uploaded), {} failed", stats.frames, stats.recorded, stats.dropped, loaded.loaded, double(loaded.uploaded_bytes) / 1048576.0, loaded.failed);
  if (arguments->screenshots) {
    render::LogInfo("smoke: the front image {}", front_result == 1 ? "written" : "failed");
    if (front_result != 1) {
      result = 1;
    }
  }
  if (stats.dropped || loaded.failed) {
    result = 1;
  }
  window.Destroy();
  platform::Shutdown();
  return result;
}
