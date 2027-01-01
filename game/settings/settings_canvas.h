#pragma once

// settings canvas, native only: what the program's screens in the game's look draw with (stage 1 game_ui/canvas.h,
// pins.h and images.h): the game's 1280 by 720 screen, centred in the window and scaled to fit it as the game lays out
// its scenes, and the parts its menus are made of, in its colours (docs/re/ui_style.md 4 and 9): the gold circuit board
// with its lime monitor frame round the pip's cyan screen, the pip menu's pins hopping round it, the blue list header
// and tabs, the front end's olive list cells with the sun ring cursor on the focused one, the dark green LCD a value
// shows in, the light paper strip, and the button prompts with the game's own button pictures. Every position and size
// is in the game's 720 line units.

#include <span>
#include <string_view>

#include <imgui.h>

namespace detip::native::settings {

enum class Align { kLeft, kCentre, kRight };

// The game's menu colours (docs/re/ui_style.md 4.2).
namespace colours {
inline constexpr ImU32 kInk = IM_COL32(0x0F, 0x0F, 0x0F, 0xFF);
inline constexpr ImU32 kTextWhite = IM_COL32(0xEB, 0xEB, 0xEB, 0xFF);
inline constexpr ImU32 kOlive = IM_COL32(0xDD, 0xEB, 0xA2, 0xFF);
inline constexpr ImU32 kOliveRim = IM_COL32(0xCC, 0xD2, 0x4D, 0xFF);
inline constexpr ImU32 kOliveFocus = IM_COL32(0x89, 0x9B, 0x38, 0xFF);
inline constexpr ImU32 kHeaderBlue = IM_COL32(0x0F, 0x7B, 0xBF, 0xFF);
inline constexpr ImU32 kHeaderRim = IM_COL32(0x9F, 0xDA, 0xEB, 0xFF);
inline constexpr ImU32 kSkyRim = IM_COL32(0x9F, 0xDA, 0xFF, 0xFF);
inline constexpr ImU32 kPipScreen = IM_COL32(0xAE, 0xEB, 0xEB, 0xFF);
inline constexpr ImU32 kPipScreenDeep = IM_COL32(0x8E, 0xDA, 0xE0, 0xFF);
inline constexpr ImU32 kPaperLight = IM_COL32(0xE4, 0xFC, 0xFC, 0xFF);
inline constexpr ImU32 kPcbGold = IM_COL32(0xAC, 0x84, 0x44, 0xFF);
inline constexpr ImU32 kPcbGoldEdge = IM_COL32(0x7C, 0x5C, 0x2C, 0xFF);
inline constexpr ImU32 kPcbTrace = IM_COL32(0xF4, 0xD4, 0x3C, 0xFF);
inline constexpr ImU32 kMonitorLime = IM_COL32(0xE4, 0xFC, 0x9C, 0xFF);
inline constexpr ImU32 kLcdDark = IM_COL32(0x14, 0x3C, 0x3C, 0xFF);
inline constexpr ImU32 kLcdText = IM_COL32(0xC4, 0xFC, 0x3C, 0xFF);
inline constexpr ImU32 kCountOrange = IM_COL32(0xEB, 0xAB, 0x0F, 0xFF);
inline constexpr ImU32 kPromptA = IM_COL32(0x78, 0xEB, 0x0F, 0xFF);
inline constexpr ImU32 kPromptB = IM_COL32(0xEB, 0x34, 0x0F, 0xFF);
inline constexpr ImU32 kPromptX = IM_COL32(0x0F, 0x70, 0xE7, 0xFF);
inline constexpr ImU32 kPromptY = IM_COL32(0xDF, 0xD6, 0x0F, 0xFF);
inline constexpr ImU32 kPromptShoulder = IM_COL32(0xEB, 0xEB, 0xEB, 0xFF);
inline constexpr ImU32 kCursorRed = IM_COL32(0xEB, 0x34, 0x0F, 0xFF);
inline constexpr ImU32 kCursorYellow = IM_COL32(0xF4, 0xBC, 0x14, 0xFF);
}  // namespace colours

// The game's text sizes, in 720 line units.
inline constexpr float kTextSize = 22.0f;
inline constexpr float kHeaderSize = 28.0f;
inline constexpr float kSmallSize = 18.0f;

// One of the game's installed pictures (its asset name, aid_texture_pinata_ui_button_a), as ImGui draws it; no texture
// before the render device runs or for a picture the install lacks.
struct Picture {
  ImTextureID texture = ImTextureID_Invalid;
  ImVec2 size{0.0f, 0.0f};  // its texels, for its shape
};
const Picture* FindPicture(std::string_view name);

class Canvas {
 public:
  // The game's screen fitted into the box from `min`, `size` pixels, drawn with `font` (the game's, or ImGui's own
  // without it).
  Canvas(ImDrawList& list, ImFont* font, const ImVec2& min, const ImVec2& size);
  static constexpr ImVec2 kScreen{1280.0f, 720.0f};

  // A point and a length in the game's 720 line units, in the window's pixels.
  ImVec2 At(float x, float y) const { return ImVec2(origin_.x + x * scale_, origin_.y + y * scale_); }
  float Px(float units) const { return units * scale_; }
  // The pointer, in 720 line units, and whether it is over a box.
  ImVec2 Pointer() const;
  bool Hovered(const ImVec2& min, const ImVec2& max) const;

  // The game behind the screen, darkened: the whole box.
  void Dim(float amount = 0.45f);
  // The gold circuit board round a screen: a board with traces and pads, its lime monitor frame and the pip's cyan
  // screen inside, `min` to `max` inset by kBoardBorder.
  void Board(const ImVec2& min, const ImVec2& max);
  static constexpr float kBoardBorder = 34.0f;
  // The pip menu's pins round the edge of a box, hopping on the visual's own timeline (stage 1 pins.cpp): drawn first,
  // so the board after them hides all but their heads.
  void Pins(const ImVec2& min, const ImVec2& max);
  // The blue list header, with `text` centred in white with the game's rim.
  void Header(const ImVec2& min, const ImVec2& max, std::string_view text);
  // A tab along the top: the header's blue when selected, sky blue when not.
  void Tab(const ImVec2& min, const ImVec2& max, std::string_view text, bool selected, bool hovered);
  // A front end list cell: olive in its rim, the focus olive when focused, with the sun ring cursor at its left.
  void Cell(const ImVec2& min, const ImVec2& max, bool focused, bool dimmed);
  // The dark green LCD a value shows in, with arrows either side when it can change.
  void Lcd(const ImVec2& min, const ImVec2& max, std::string_view text, bool arrows);
  // The light paper strip help text sits on.
  void Paper(const ImVec2& min, const ImVec2& max);

  // A bar in the LCD's dark frame, filled from the left with its sections in their colours (each its share of the bar's
  // width), the highlighted one (an index, or -1) outlined in the sun ring's red and yellow, and a dotted mark at
  // `markShare` of the width (none when 0).
  struct BarSection {
    float share = 0.0f;
    ImU32 colour = 0;
  };
  void Bar(const ImVec2& min, const ImVec2& max, std::span<const BarSection> sections, int highlighted, float markShare);

  // A small paper note with one line of text, its top left at `at` (moved in to stay on the screen).
  void Note(const ImVec2& at, std::string_view text);
  // A triangle filled with `fill` (none when 0) and outlined `thickness` units wide in `edge` (none when 0).
  void Triangle(const ImVec2& a, const ImVec2& b, const ImVec2& c, ImU32 fill, ImU32 edge, float thickness);
  // A screen of the pip's sunk into the board: a deeper cyan, its sides and bottom rimmed in the header's blue and its
  // top open for a row of tabs to stand on, rounded `rounding` at the bottom, with fine scan lines across it and the pip
  // menu's band of light sweeping down it now and then (down the screen in 35 of XUI's frames, once every 222).
  void Monitor(const ImVec2& min, const ImVec2& max, float rounding);
  // A button prompt: the game's pictures of the buttons `buttons` names ("A", "LB RB"), side by side, then its label.
  // Returns its width, to place the next.
  float Prompt(const ImVec2& at, std::string_view buttons, std::string_view label);
  float PromptWidth(std::string_view buttons, std::string_view label) const;
  static constexpr float kPromptGap = 28.0f;  // after each prompt
  static constexpr float kPromptHeight = 30.0f;
  // The sun ring cursor, centred on `at`.
  void SunRing(const ImVec2& at, float radius);

  // Text at `at` (its top, aligned to `align`), with the game's dark rim when `rim`.
  void Text(const ImVec2& at, float size, ImU32 colour, std::string_view text, Align align = Align::kLeft, bool rim = false);
  // Text centred down a box, aligned across it.
  void TextIn(const ImVec2& min, const ImVec2& max, float size, ImU32 colour, std::string_view text, Align align, bool rim = false, float pad = 14.0f);
  // Text wrapped to a box's width, each line aligned across it and the lines centred down it.
  void WrappedIn(const ImVec2& min, const ImVec2& max, float size, ImU32 colour, std::string_view text, Align align);
  float TextWidth(float size, std::string_view text) const;

  // A picture over a box, turned `radians` clockwise about `centre`.
  void Image(const ImVec2& min, const ImVec2& max, ImTextureID texture, float radians, const ImVec2& centre);
  // The part of a picture from `uvMin` to `uvMax` (shares of its width and height) over a box.
  void ImageUv(const ImVec2& min, const ImVec2& max, ImTextureID texture, const ImVec2& uvMin, const ImVec2& uvMax);
  // A picture over the whole box (the window), in place of the game behind the screen.
  void Fill(ImTextureID texture);
  // A box filled with `colour`, rounded `rounding` units, and a line `thickness` units wide.
  void Rect(const ImVec2& min, const ImVec2& max, ImU32 colour, float rounding = 0.0f);
  void Line(const ImVec2& a, const ImVec2& b, ImU32 colour, float thickness);

 private:
  ImDrawList& list_;
  ImFont* font_;
  ImVec2 min_, size_;
  ImVec2 origin_;
  float scale_ = 1.0f;
};

}  // namespace detip::native::settings
