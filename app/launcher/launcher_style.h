#pragma once

// The launcher's look: its fonts, colours and controls. Sizes are given for a window 720 high and grow with the window (Px). On the
// small screen of a phone, a tablet or a console everything is larger, as if the window were 540 high.

#include <filesystem>

#include <imgui.h>

namespace detip::native::app::launcher::style {

inline constexpr ImU32 kText = IM_COL32(255, 255, 255, 255);
inline constexpr ImU32 kTextDim = IM_COL32(196, 206, 222, 255);
inline constexpr ImU32 kTextBad = IM_COL32(255, 170, 150, 255);
inline constexpr ImU32 kPanel = IM_COL32(14, 20, 38, 238);
inline constexpr ImU32 kBar = IM_COL32(10, 14, 28, 255);
inline constexpr ImU32 kGreen = IM_COL32(74, 160, 48, 255);
inline constexpr ImU32 kOrange = IM_COL32(222, 120, 24, 255);
inline constexpr ImU32 kBlue = IM_COL32(46, 78, 134, 255);
inline constexpr ImU32 kGrey = IM_COL32(62, 72, 96, 255);

inline constexpr float kSmallText = 15.0f;
inline constexpr float kBodyText = 18.0f;
inline constexpr float kHeadingText = 28.0f;
inline constexpr float kButtonText = 26.0f;

// Once the ImGui context is there: the fonts of data/launcher and the colours. ImGui's own font where a file is missing.
void Init(const std::filesystem::path& folder);
// Once a frame, before anything is drawn: the sizes follow the window's.
void BeginFrame();

// A size of the layout in the window's own.
float Px(float size);

// Text of a size in the plain font, or the bold one of headings and buttons, until PopText.
void PushText(float size);
void PushBoldText(float size);
void PopText();

// A plain filled button with its label in the current text; greyed and dead when not enabled.
bool Button(const char* label, ImU32 colour, ImVec2 size, bool enabled = true);
// The one button a page is there for. Enter and a controller's A press it at once, without a direction pressed first to mark it.
bool MainButton(const char* label, ImU32 colour, ImVec2 size, bool enabled = true);

// A panel in the middle of the window with a heading, until EndPanel. Never larger than the window.
void BeginPanel(const char* heading, ImVec2 size);
void EndPanel();

// In a window that scrolls, before its end: a finger moving up or down on it moves what is in it.
void ScrollByFinger();

}  // namespace detip::native::app::launcher::style
