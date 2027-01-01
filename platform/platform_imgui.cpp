#include "platform/platform_imgui.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include "platform/platform.h"
#include "platform/platform_input.h"
#include "platform/platform_input_script.h"
#include "platform/platform_internal.h"
#include "platform/platform_log.h"
#include "platform/platform_window.h"

namespace detip::native::platform::imgui {

namespace {

bool gStarted = false;
bool gTakesFingers = false;
SDL_FingerID gFinger = 0;  // the one that is the mouse, the first put down; 0 for none

bool IsMouseEvent(uint32_t type) {
  return type == SDL_EVENT_MOUSE_MOTION || type == SDL_EVENT_MOUSE_BUTTON_DOWN || type == SDL_EVENT_MOUSE_BUTTON_UP || type == SDL_EVENT_MOUSE_WHEEL;
}

bool IsKeyboardEvent(uint32_t type) {
  return type == SDL_EVENT_KEY_DOWN || type == SDL_EVENT_KEY_UP || type == SDL_EVENT_TEXT_INPUT || type == SDL_EVENT_TEXT_EDITING;
}

void TakeFinger(const SDL_TouchFingerEvent& event) {
  if (event.type == SDL_EVENT_FINGER_DOWN && gFinger == 0) gFinger = event.fingerID;
  if (event.fingerID != gFinger) return;
  ImGuiIO& io = ImGui::GetIO();
  io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
  io.AddMousePosEvent(event.x * io.DisplaySize.x, event.y * io.DisplaySize.y);
  if (event.type == SDL_EVENT_FINGER_MOTION) return;
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, event.type == SDL_EVENT_FINGER_DOWN);
  if (event.type != SDL_EVENT_FINGER_DOWN) gFinger = 0;
}

// Every event goes to ImGui; mouse and keyboard events it wants are kept from the game.
bool OnEvent(const void* sdlEvent, void* user) {
  const auto* event = static_cast<const SDL_Event*>(sdlEvent);
  ImGui_ImplSDL3_ProcessEvent(event);
  if (detail::kTouchControls && gTakesFingers && event->type >= SDL_EVENT_FINGER_DOWN && event->type <= SDL_EVENT_FINGER_CANCELED) TakeFinger(event->tfinger);
  const ImGuiIO& io = ImGui::GetIO();
  return (io.WantCaptureMouse && IsMouseEvent(event->type)) || (io.WantCaptureKeyboard && IsKeyboardEvent(event->type));
}

}  // namespace

bool Init(Window& window) {
  if (gStarted) {
    return true;
  }
  if (!ImGui::GetCurrentContext() || !ImGui_ImplSDL3_InitForOther(static_cast<SDL_Window*>(window.SdlWindow()))) {
    LogError("platform: ImGui's SDL3 backend could not start");
    return false;
  }
  SetRawEventHook(OnEvent, nullptr);
  gStarted = true;
  return true;
}

void Shutdown() {
  if (!gStarted) {
    return;
  }
  SetRawEventHook(nullptr, nullptr);
  ImGui_ImplSDL3_Shutdown();
  gStarted = false;
}

void TakeFingers(bool take) {
  gTakesFingers = take;
  gFinger = 0;
}

void NewFrame() {
  if (!gStarted) {
    return;
  }
  ImGui_ImplSDL3_NewFrame();
  // A scripted run's pointer moves without the system's events (platform_input_script.h), so ImGui is given it here, as
  // the screens drawn with ImGui (the PC settings) read their pointer from ImGui.
  const input::MouseState& mouse = input::Mouse();
  if (input::InputScriptLoaded() && mouse.hasPosition && !mouse.relative) {
    ImGui::GetIO().AddMousePosEvent(mouse.x, mouse.y);
  }
  // The screens lay out over the window the pointer is in, which in a replay is the recorded one: the guide's keyboard
  // then puts its keys where the recorded clicks land, whatever size the replay's own window is.
  if (mouse.spaceWidth > 0.0f && mouse.spaceHeight > 0.0f) {
    ImGui::GetIO().DisplaySize = ImVec2(mouse.spaceWidth, mouse.spaceHeight);
  }
}

}  // namespace detip::native::platform::imgui
