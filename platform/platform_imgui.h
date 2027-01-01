#pragma once

// Dear ImGui's input from the platform layer: the window's mouse, keyboard, text, gamepad and focus events into the
// current ImGui context, through SDL3's ImGui backend and SetRawEventHook. The renderer draws ImGui
// (render/overlay); this is only its input and display size. No SDL type shows here.
//
//   ImGui::CreateContext();
//   platform::imgui::Init(window);
//   render::overlay::InitImGui();
//   each frame: platform::PumpEvents(); platform::imgui::NewFrame(); ImGui::NewFrame(); ... ImGui::Render();
//   platform::imgui::Shutdown();
//   ImGui::DestroyContext();
//
// While ImGui wants the mouse or the keyboard (a window under the pointer, a text field with focus), those events stay
// out of the game's input. Window and quit events always reach the platform layer.

namespace detip::native::platform {

class Window;

namespace imgui {

// After ImGui::CreateContext and the window's Create. False (logged) when the backend cannot start.
bool Init(Window& window);
void Shutdown();
// Once a frame, after PumpEvents and before ImGui::NewFrame: the display size, the time and the mouse.
void NewFrame();
// Whether a finger on the screen is ImGui's mouse, for a screen that is ImGui's alone: the game's own shows the touch controls
// (platform_touch.h). Off at the start. Only where SDL leaves a touch a touch; elsewhere it makes a mouse of it by itself.
void TakeFingers(bool take);

}  // namespace imgui

}  // namespace detip::native::platform
