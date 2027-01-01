// render_hud, native only: the frame rate over the game's frame (render_hud.h).

#include "game/render/render_hud.h"

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <string_view>

#include <imgui.h>

#include "game/debug/debug_nav.h"
#include "game/modding/ui/ui_window.h"
#include "game/render/render_touch.h"
#include "game/replay/replay.h"
#include "game/settings/settings.h"
#include "game/settings/settings_screen.h"
#include "platform/platform_guide.h"
#include "platform/platform_imgui.h"
#include "render/deferred/deferred_pass_view.h"
#include "render/overlay/overlay.h"

namespace detip::native::render {

namespace {

using Clock = std::chrono::steady_clock;

constexpr double kFpsWindowSeconds = 0.5;  // the rate is the average over this long, so the digits stay readable
constexpr float kTextScale = 1.5f;         // ImGui's built in font (13 pixels) scaled up for a 720 line window
constexpr float kMargin = 8.0f;            // from the window's corner, in window pixels
constexpr float kPadding = 4.0f;           // around the text, inside its backing
constexpr ImU32 kBacking = IM_COL32(0, 0, 0, 160);
constexpr ImU32 kTextColour = IM_COL32(255, 255, 255, 255);
// The Deferred Pass option's labels: in each tile's lower left corner (or the screen's, for a single pass), a soft yellow
// with a dark shadow, at ImGui's built in font scaled to the display's height (kLabelLines lines of it).
constexpr ImU32 kLabelColour = IM_COL32(255, 228, 140, 255);
constexpr ImU32 kLabelShadow = IM_COL32(0, 0, 0, 200);
constexpr ImU32 kLabelDim = IM_COL32(150, 150, 150, 255);
constexpr float kLabelLines = 60.0f;

struct HudState {
  RenderHudOptions options;
  bool running = false;
  // The frame rate: frames counted since `windowStart`, turned into `fps` and `frameMs` every kFpsWindowSeconds.
  Clock::time_point windowStart{};
  uint32_t windowFrames = 0;
  double fps = 0.0;
  double frameMs = 0.0;
};

HudState& State() {
  static HudState state;
  return state;
}

// The frame counted, and the rate worked out again once its window has passed.
void CountFrame(HudState& state) {
  const Clock::time_point now = Clock::now();
  if (state.windowFrames == 0 && state.windowStart == Clock::time_point{}) {
    state.windowStart = now;
  }
  ++state.windowFrames;
  const double seconds = std::chrono::duration<double>(now - state.windowStart).count();
  if (seconds >= kFpsWindowSeconds) {
    state.fps = state.windowFrames / seconds;
    state.frameMs = state.windowFrames != 0 ? seconds * 1000.0 / state.windowFrames : 0.0;
    state.windowStart = now;
    state.windowFrames = 0;
  }
}

// The frame rate in the top left corner, on a dark backing so it reads over any scene.
void DrawFps(const HudState& state) {
  char text[48];
  std::snprintf(text, sizeof(text), "%.0f fps  %.1f ms", state.fps, state.frameMs);
  ImDrawList* const list = ImGui::GetForegroundDrawList();
  ImFont* const font = ImGui::GetFont();
  const float size = ImGui::GetFontSize() * kTextScale;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  const ImVec2 origin(kMargin + kPadding, kMargin + kPadding);
  list->AddRectFilled(ImVec2(kMargin, kMargin), ImVec2(origin.x + extent.x + kPadding, origin.y + extent.y + kPadding), kBacking, 3.0f);
  list->AddText(font, size, origin, kTextColour, text);
}

// One label at the lower left corner of a rectangle in shares of the display, with a second line under its name when its
// pass had nothing this frame.
void DrawPassLabel(ImDrawList* list, const ImVec2& display, const render::deferred::ScreenRect& rect, std::string_view name, bool active) {
  ImFont* const font = ImGui::GetFont();
  const float size = std::max(display.y / kLabelLines, ImGui::GetFontSize());
  const float margin = size * 0.4f;
  const char* const note = "Not active";
  const float bottom = rect.bottom * display.y - margin;
  const ImVec2 origin(rect.left * display.x + margin, bottom - size * (active ? 1.0f : 2.0f));
  const auto text = [&](const ImVec2& at, ImU32 colour, const char* begin, const char* end) {
    list->AddText(font, size, ImVec2(at.x + 1.0f, at.y + 1.0f), kLabelShadow, begin, end);
    list->AddText(font, size, at, colour, begin, end);
  };
  text(origin, kLabelColour, name.data(), name.data() + name.size());
  if (!active) {
    text(ImVec2(origin.x, origin.y + size), kLabelDim, note, nullptr);
  }
}

// The Deferred Pass option's labels over the passes the renderer drew last (render/deferred/deferred_pass_view.h), on
// the background list so they are part of the game's frame, under the program's own screens.
void DrawPassLabels() {
  namespace deferred = render::deferred;
  const deferred::ShownPassView shown = deferred::GetShownPassView();
  if (shown.view == deferred::PassView::kFinal) {
    return;
  }
  ImDrawList* const list = ImGui::GetBackgroundDrawList();
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  if (shown.view != deferred::PassView::kDebug) {
    DrawPassLabel(list, display, {}, deferred::PassViewInfoOf(shown.view).label, shown.Active(shown.view));
    return;
  }
  for (uint32_t i = 0; i < deferred::kMosaicTiles.size(); ++i) {
    const deferred::PassView pass = deferred::kMosaicTiles[i];
    DrawPassLabel(list, display, deferred::MosaicTileRect(i), deferred::PassViewInfoOf(pass).label, shown.Active(pass));
  }
  DrawPassLabel(list, display, deferred::MosaicFinalRect(), deferred::PassViewInfoOf(deferred::PassView::kFinal).label, true);
}

}  // namespace

void renderHudInit(platform::Window& window, const RenderHudOptions& options) {
  HudState& state = State();
  state.options = options;
  if (state.running) {
    return;
  }
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  if (!platform::imgui::Init(window)) {
    ImGui::DestroyContext();
    return;
  }
  overlay::InitImGui();
  platform::guide::Init(overlay::CreateImage, overlay::DestroyImage);
  settings::settingsScreenInit();
  state.running = true;
}

void renderHudSetFps(bool fps) {
  State().options.fps = fps;
}

void renderHudShutdown() {
  HudState& state = State();
  if (!state.running) {
    return;
  }
  modding::ui::Shutdown();
  platform::guide::Shutdown();
  overlay::ShutdownImGui();
  platform::imgui::Shutdown();
  ImGui::DestroyContext();
  state.running = false;
}

std::shared_ptr<const overlay::OverlayFrame> renderHudCapture() {
  HudState& state = State();
  if (!state.running) {
    return nullptr;
  }
  CountFrame(state);
  platform::imgui::NewFrame();
  ImGui::NewFrame();
  debug::debugNavDraw();  // under the program's own screens, over the game's 3D view
  DrawPassLabels();
  settings::settingsFrame();
  settings::settingsScreenFrame();
  replay::replayScreenFrame();
  modding::ui::Frame();
  renderTouchDraw();
  platform::guide::Frame();  // the guide's keyboard, over everything but the frame rate
  if (state.options.fps) {
    DrawFps(state);
  }
  ImGui::Render();
  return overlay::Capture(ImGui::GetDrawData());
}

}  // namespace detip::native::render
