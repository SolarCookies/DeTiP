// settings canvas, native only: the game's menu parts drawn with ImGui (settings_canvas.h).

#include "game/settings/settings_canvas.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>
#include <numbers>
#include <span>
#include <string>
#include <vector>

#include "game/render/render_device.h"
#include "render/overlay/overlay.h"

namespace detip::native::settings {

namespace {

// The board: its rounding, the rim and traces' widths, its pads.
constexpr float kBoardRounding = 26.0f;
constexpr float kBoardRim = 4.0f;
constexpr float kTraceWidth = 3.0f;
constexpr float kPadRadius = 5.0f;
constexpr float kBoardEdgeDepth = 6.0f;
// The monitor frame inside it, and the screen inside that.
constexpr float kMonitorWidth = 8.0f;
constexpr float kScreenRounding = 14.0f;
// A list cell's rim (3 px in the game's data) and rounding (about a fifth of its height).
constexpr float kCellRim = 3.0f;
constexpr float kCellRounding = 9.0f;
// The header's rim (5 px in the data).
constexpr float kHeaderRimWidth = 5.0f;
// The sun ring cursor's rays.
constexpr int kRays = 10;
// A prompt: the gap after its pictures, a button picture's height (the game's have a margin round the button, so they
// stand out of the row a little) and the gap between two.
constexpr float kPromptPictureGap = 8.0f;
constexpr float kPictureHeight = 40.0f;
constexpr float kPictureGap = 2.0f;
// A monitor: its rim, how far apart its scan lines are, and its band of light: its height as a share of the screen's,
// how strong it is, and when it sweeps in the pip menu's timeline (frames 8 to 43 of 222).
constexpr float kMonitorRim = 3.0f;
constexpr float kScanLineGap = 4.0f;
constexpr float kBandShare = 0.186f;
constexpr int kBandAlpha = 64;
constexpr double kLoopFrames = 222.0;
constexpr double kBandStart = 8.0;
constexpr double kBandEnd = 43.0;
constexpr double kFramesASecond = 60.0;
// How many points a monitor's rounded corner is followed with where the band crosses it.
constexpr int kCornerSteps = 8;

// The prompt buttons' pictures and colours.
struct Button {
  std::string_view name;
  std::string_view picture;
  ImU32 colour;
};
constexpr Button kButtons[] = {
    {"A", "aid_texture_pinata_ui_button_a", colours::kPromptA},
    {"B", "aid_texture_pinata_ui_button_b", colours::kPromptB},
    {"X", "aid_texture_pinata_ui_button_x", colours::kPromptX},
    {"Y", "aid_texture_pinata_ui_button_y", colours::kPromptY},
    {"LB", "aid_texture_pinata_ui_icon_leftbumper", colours::kPromptShoulder},
    {"RB", "aid_texture_pinata_ui_icon_rightbumper", colours::kPromptShoulder},
    {"Start", "aid_texture_pinata_ui_button_start", colours::kPromptShoulder},
    {"Back", "aid_texture_pinata_ui_button_back", colours::kPromptShoulder},
};

// One key of a pin's track, in the visual's units: where its base is (the pivot it turns about, the foot of its stem),
// how far it is turned clockwise in degrees, and where that pivot is in its picture. Between two keys a pin moves
// straight, as XUI's linear keys go.
struct Key {
  int frame;
  float x, y, angle, pivotX, pivotY;
};

// A pin: its picture and its size in the visual, and its track.
struct Track {
  std::string_view picture;
  float width, height;
  std::span<const Key> keys;
};

// The visual's board (its pipback nine grid), which a pin's place is carried from onto the box it is drawn round, and
// how big a pin is drawn beside it as a share of the board's own scale (smaller than the game's, whose board is smaller
// in its screen, so a pin's head stays inside the screen above a tall board).
constexpr ImVec2 kPinBoardMin{115.5f, 141.5f};
constexpr ImVec2 kPinBoardSize{777.5f, 487.5f};
constexpr float kPinScale = 0.7f;

// The visual's timeline (XUITimeline_Run, 826B8400): the blue circle and the purple square set off from the top right
// corner 17 frames apart, along the top, down the left side, along the bottom and in again at the bottom right; the blue
// square follows the same way later, a little further out; the triangle peeks out of the left edge and ducks back twice
// a loop. Each starts and ends behind the board.
constexpr Key kCircleBlue[] = {
    {0, 847.49f, 191.00f, 220.45f, 34.50f, 85.50f},     {17, 847.49f, 191.00f, 220.45f, 34.50f, 85.50f},    {24, 844.49f, 177.50f, 45.92f, 30.17f, 83.58f},
    {30, 814.48f, 152.00f, 43.29f, 30.16f, 83.58f},     {39, 704.98f, 152.00f, -0.13f, 30.16f, 83.58f},     {54, 508.48f, 148.99f, 3.59f, 30.16f, 83.58f},
    {69, 313.48f, 144.49f, -2.51f, 30.16f, 83.58f},     {77, 209.98f, 148.99f, 15.70f, 30.16f, 83.58f},     {83, 161.98f, 163.99f, -31.44f, 30.16f, 83.58f},
    {88, 132.29f, 243.45f, -79.21f, 30.16f, 83.58f},    {91, 126.48f, 286.33f, -84.14f, 30.16f, 83.58f},    {96, 125.98f, 334.99f, -94.09f, 30.16f, 83.58f},
    {108, 115.48f, 555.49f, -86.68f, 30.16f, 83.58f},   {112, 132.41f, 598.56f, -121.16f, 30.16f, 83.58f},  {115, 152.98f, 612.49f, -154.58f, 30.16f, 83.58f},
    {123, 299.98f, 612.49f, -177.01f, 30.16f, 83.58f},  {135, 595.48f, 609.49f, -184.88f, 30.16f, 83.58f},  {148, 838.48f, 609.49f, -174.82f, 30.16f, 83.58f},
    {154, 850.87f, 588.33f, -296.08f, 30.17f, 83.58f},  {159, 834.37f, 576.33f, -358.69f, 30.17f, 83.58f},  {222, 834.37f, 576.33f, -358.69f, 30.17f, 83.58f},
};
constexpr Key kSquarePurple[] = {
    {0, 847.49f, 191.00f, 220.45f, 34.50f, 85.50f},     {7, 844.49f, 177.50f, 45.92f, 30.17f, 83.58f},      {13, 814.48f, 152.00f, 43.29f, 30.16f, 83.58f},
    {22, 704.98f, 152.00f, -0.13f, 30.16f, 83.58f},     {37, 508.48f, 148.99f, 3.59f, 30.16f, 83.58f},      {52, 313.48f, 144.49f, -2.51f, 30.16f, 83.58f},
    {60, 209.98f, 148.99f, 15.70f, 30.16f, 83.58f},     {66, 161.98f, 163.99f, -31.44f, 30.16f, 83.58f},    {71, 132.29f, 243.45f, -79.21f, 30.16f, 83.58f},
    {74, 126.48f, 286.33f, -84.14f, 30.16f, 83.58f},    {79, 125.98f, 334.99f, -94.09f, 30.16f, 83.58f},    {91, 115.48f, 555.49f, -86.68f, 30.16f, 83.58f},
    {95, 132.41f, 598.56f, -121.16f, 30.16f, 83.58f},   {98, 152.98f, 612.49f, -154.58f, 30.16f, 83.58f},   {106, 299.98f, 612.49f, -177.01f, 30.16f, 83.58f},
    {118, 595.48f, 609.49f, -184.88f, 30.16f, 83.58f},  {131, 838.48f, 609.49f, -174.82f, 30.16f, 83.58f},  {137, 850.87f, 588.33f, -296.08f, 30.17f, 83.58f},
    {142, 834.37f, 576.33f, -358.69f, 30.17f, 83.58f},  {222, 834.37f, 576.33f, -358.69f, 30.17f, 83.58f},
};
constexpr Key kSquareBlue[] = {
    {0, 835.49f, 200.00f, 220.45f, 34.50f, 85.50f},     {63, 836.99f, 200.00f, 221.54f, 34.50f, 85.50f},    {77, 838.49f, 200.00f, 220.45f, 34.50f, 85.50f},
    {87, 847.49f, 158.00f, 45.92f, 30.17f, 83.58f},     {93, 820.48f, 138.50f, 43.29f, 30.16f, 83.58f},     {102, 704.98f, 137.00f, -0.13f, 30.16f, 83.58f},
    {117, 508.48f, 138.49f, 3.59f, 30.16f, 83.58f},     {132, 313.48f, 136.99f, -2.51f, 30.16f, 83.58f},    {140, 202.48f, 133.99f, 15.70f, 30.16f, 83.58f},
    {146, 155.98f, 163.99f, -31.44f, 30.16f, 83.58f},   {151, 132.29f, 243.45f, -79.21f, 30.16f, 83.58f},   {154, 115.98f, 286.33f, -84.14f, 30.16f, 83.58f},
    {159, 116.98f, 334.99f, -94.09f, 30.16f, 83.58f},   {171, 113.71f, 566.26f, -86.68f, 30.16f, 83.58f},   {175, 127.91f, 604.56f, -121.16f, 30.16f, 83.58f},
    {178, 149.98f, 619.99f, -154.58f, 30.16f, 83.58f},  {186, 299.98f, 622.99f, -177.01f, 30.16f, 83.58f},  {198, 595.48f, 618.49f, -184.88f, 30.16f, 83.58f},
    {211, 838.48f, 621.49f, -174.82f, 30.16f, 83.58f},  {217, 868.87f, 568.83f, -296.08f, 30.17f, 83.58f},  {222, 834.37f, 576.33f, -358.69f, 30.17f, 83.58f},
};
constexpr Key kTriangle[] = {
    {0, 121.50f, 375.00f, 260.13f, 36.00f, 70.50f},    {66, 121.50f, 375.00f, 260.13f, 36.00f, 70.50f},   {70, 117.00f, 375.00f, 260.13f, 36.00f, 70.50f},
    {79, 199.50f, 375.00f, 260.13f, 36.00f, 70.50f},   {103, 199.50f, 375.00f, 260.13f, 36.00f, 70.50f},  {110, 117.00f, 375.00f, 260.13f, 36.00f, 70.50f},
    {114, 121.50f, 375.00f, 260.13f, 36.00f, 70.50f},  {138, 121.50f, 375.00f, 260.13f, 36.00f, 70.50f},  {143, 117.50f, 375.00f, 260.13f, 36.00f, 70.50f},
    {151, 198.50f, 375.00f, 260.13f, 36.00f, 70.50f},  {170, 198.50f, 375.00f, 260.13f, 36.00f, 70.50f},  {178, 117.50f, 375.00f, 260.13f, 36.00f, 70.50f},
    {182, 121.50f, 375.00f, 260.13f, 36.00f, 70.50f},  {222, 121.50f, 375.00f, 260.13f, 36.00f, 70.50f},
};
// In the visual's order, the first drawn furthest back.
constexpr Track kTracks[] = {
    {"aid_texture_pinata_ui_vp2_pip_circleblue", 66.0f, 106.5f, kCircleBlue},
    {"aid_texture_pinata_ui_vp2_pip_squarepurple", 66.0f, 106.5f, kSquarePurple},
    {"aid_texture_pinata_ui_vp2_pip_squareblue", 66.0f, 106.5f, kSquareBlue},
    {"aid_texture_pinata_ui_vp2_pip_trianglepurple", 82.5f, 79.5f, kTriangle},
};

// A track at a frame: between the keys either side.
Key KeyAt(std::span<const Key> keys, double frame) {
  const auto next = std::upper_bound(keys.begin(), keys.end(), frame, [](double f, const Key& key) { return f < key.frame; });
  if (next == keys.begin()) {
    return keys.front();
  }
  if (next == keys.end()) {
    return keys.back();
  }
  const Key& a = *(next - 1);
  const Key& b = *next;
  const float t = static_cast<float>((frame - a.frame) / (b.frame - a.frame));
  const auto mix = [t](float from, float to) { return from + (to - from) * t; };
  return {a.frame, mix(a.x, b.x), mix(a.y, b.y), mix(a.angle, b.angle), mix(a.pivotX, b.pivotX), mix(a.pivotY, b.pivotY)};
}

// The words of a prompt's buttons ("LB RB").
std::vector<std::string_view> Words(std::string_view text) {
  std::vector<std::string_view> words;
  while (!text.empty()) {
    const size_t space = text.find(' ');
    words.push_back(text.substr(0, space));
    text = space == std::string_view::npos ? std::string_view() : text.substr(space + 1);
  }
  return words;
}

const Button* FindButton(std::string_view name) {
  for (const Button& button : kButtons) {
    if (button.name == name) {
      return &button;
    }
  }
  return nullptr;
}

float PictureWidth(const Picture* picture) {
  return picture != nullptr && picture->size.y > 0.0f ? kPictureHeight * picture->size.x / picture->size.y : kPictureHeight;
}

ImU32 Faded(ImU32 colour, float alpha) {
  const ImU32 a = static_cast<ImU32>(((colour >> IM_COL32_A_SHIFT) & 0xFF) * alpha);
  return (colour & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
}

// An outline `width` pixels wide just inside a box, its corners following the box's rounding.
void Outline(ImDrawList& list, const ImVec2& a, const ImVec2& b, ImU32 colour, float rounding, float width, ImDrawFlags corners = ImDrawFlags_None) {
  const float half = width * 0.5f;
  list.AddRect(ImVec2(a.x + half, a.y + half), ImVec2(b.x - half, b.y - half), colour, std::max(0.0f, rounding - half), corners, width);
}

}  // namespace

const Picture* FindPicture(std::string_view name) {
  static std::map<std::string, Picture, std::less<>> pictures;
  if (const auto found = pictures.find(name); found != pictures.end()) {
    return found->second.texture != ImTextureID_Invalid ? &found->second : nullptr;
  }
  const render::TextureId texture = render::renderFindInstalledTexture(0, name);
  if (!texture) {
    return nullptr;  // asked again later: the device may not run yet
  }
  Picture& picture = pictures[std::string(name)];
  uint32_t width = 0, height = 0;
  render::renderInstalledTextureSize(texture, &width, &height);
  picture.texture = render::overlay::TextureImage(texture);
  picture.size = ImVec2(static_cast<float>(width), static_cast<float>(height));
  return &picture;
}

Canvas::Canvas(ImDrawList& list, ImFont* font, const ImVec2& min, const ImVec2& size) : list_(list), font_(font), min_(min), size_(size) {
  scale_ = std::min(size.x / kScreen.x, size.y / kScreen.y);
  origin_ = ImVec2(min.x + (size.x - kScreen.x * scale_) * 0.5f, min.y + (size.y - kScreen.y * scale_) * 0.5f);
}

ImVec2 Canvas::Pointer() const {
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  return ImVec2((mouse.x - origin_.x) / scale_, (mouse.y - origin_.y) / scale_);
}

bool Canvas::Hovered(const ImVec2& min, const ImVec2& max) const {
  const ImVec2 p = Pointer();
  return p.x >= min.x && p.x < max.x && p.y >= min.y && p.y < max.y;
}

void Canvas::Dim(float amount) {
  list_.AddRectFilled(min_, ImVec2(min_.x + size_.x, min_.y + size_.y), IM_COL32(0, 0, 0, static_cast<int>(amount * 255.0f)));
}

void Canvas::Board(const ImVec2& min, const ImVec2& max) {
  const ImVec2 a = At(min.x, min.y), b = At(max.x, max.y);
  const float rounding = Px(kBoardRounding);
  // A soft shadow, the deeper edge below, the board and its rim.
  for (int layer = 3; layer >= 1; --layer) {
    const float spread = Px(4.0f * float(layer));
    list_.AddRectFilled(ImVec2(a.x - spread, a.y - spread + Px(8.0f)), ImVec2(b.x + spread, b.y + spread + Px(8.0f)), IM_COL32(0, 0, 0, 34), rounding + spread);
  }
  list_.AddRectFilled(ImVec2(a.x, a.y + Px(kBoardEdgeDepth)), ImVec2(b.x, b.y + Px(kBoardEdgeDepth)), colours::kPcbGoldEdge, rounding);
  list_.AddRectFilled(a, b, colours::kPcbGold, rounding);
  Outline(list_, a, b, colours::kPcbTrace, rounding, Px(kBoardRim));

  // Traces round the frame, in the border between the rim and the monitor: down each side to a pad, and along the
  // bottom and the top from a corner.
  const float inset = kBoardBorder * 0.45f;
  const auto pad = [this](float x, float y) {
    list_.AddCircleFilled(At(x, y), Px(kPadRadius), colours::kPcbGold);
    list_.AddCircle(At(x, y), Px(kPadRadius), colours::kPcbTrace, 0, Px(kTraceWidth));
  };
  const auto trace = [this](ImVec2 from, ImVec2 to) {
    const ImVec2 points[2] = {At(from.x, from.y), At(to.x, to.y)};
    list_.AddPolyline(points, 2, colours::kPcbTrace, ImDrawFlags_None, Px(kTraceWidth));
  };
  const float height = max.y - min.y, width = max.x - min.x;
  trace(ImVec2(min.x + inset, min.y + 60.0f), ImVec2(min.x + inset, min.y + height * 0.45f - kPadRadius));
  pad(min.x + inset, min.y + height * 0.45f);
  trace(ImVec2(max.x - inset, max.y - 60.0f), ImVec2(max.x - inset, max.y - height * 0.4f + kPadRadius));
  pad(max.x - inset, max.y - height * 0.4f);
  trace(ImVec2(min.x + 70.0f, max.y - inset), ImVec2(min.x + width * 0.25f - kPadRadius, max.y - inset));
  pad(min.x + width * 0.25f, max.y - inset);
  trace(ImVec2(max.x - 70.0f, min.y + inset), ImVec2(max.x - width * 0.22f + kPadRadius, min.y + inset));
  pad(max.x - width * 0.22f, min.y + inset);

  // The lime monitor frame and the pip's cyan screen inside it.
  const ImVec2 frameMin = At(min.x + kBoardBorder - kMonitorWidth, min.y + kBoardBorder - kMonitorWidth);
  const ImVec2 frameMax = At(max.x - kBoardBorder + kMonitorWidth, max.y - kBoardBorder + kMonitorWidth);
  list_.AddRectFilled(frameMin, frameMax, colours::kMonitorLime, Px(kScreenRounding + kMonitorWidth));
  list_.AddRectFilled(At(min.x + kBoardBorder, min.y + kBoardBorder), At(max.x - kBoardBorder, max.y - kBoardBorder), colours::kPipScreen, Px(kScreenRounding));
}

void Canvas::Pins(const ImVec2& min, const ImVec2& max) {
  const ImVec2 scale((max.x - min.x) / kPinBoardSize.x, (max.y - min.y) / kPinBoardSize.y);
  const float size = std::min(scale.x, scale.y) * kPinScale;
  const double frame = std::fmod(ImGui::GetTime() * kFramesASecond, kLoopFrames);
  for (const Track& track : kTracks) {
    const Picture* picture = FindPicture(track.picture);
    if (picture == nullptr) {
      continue;
    }
    const Key key = KeyAt(track.keys, frame);
    // The base is carried onto the box with the board; the pin is drawn about it at its own size, keeping its shape.
    const ImVec2 base(min.x + (key.x - kPinBoardMin.x) * scale.x, min.y + (key.y - kPinBoardMin.y) * scale.y);
    ImVec2 boxMin(base.x - key.pivotX * size, base.y - key.pivotY * size);
    ImVec2 boxMax(boxMin.x + track.width * size, boxMin.y + track.height * size);
    if (picture->size.x > 0.0f && picture->size.y > 0.0f) {
      const float fit = std::min(track.width / picture->size.x, track.height / picture->size.y);
      const ImVec2 inset((track.width - picture->size.x * fit) * 0.5f * size, (track.height - picture->size.y * fit) * 0.5f * size);
      boxMin = ImVec2(boxMin.x + inset.x, boxMin.y + inset.y);
      boxMax = ImVec2(boxMax.x - inset.x, boxMax.y - inset.y);
    }
    Image(boxMin, boxMax, picture->texture, key.angle * std::numbers::pi_v<float> / 180.0f, base);
  }
}

void Canvas::Header(const ImVec2& min, const ImVec2& max, std::string_view text) {
  const float rounding = Px((max.y - min.y) * 0.3f);
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), colours::kHeaderBlue, rounding);
  Outline(list_, At(min.x, min.y), At(max.x, max.y), colours::kHeaderRim, rounding, Px(kHeaderRimWidth));
  TextIn(min, max, kHeaderSize, colours::kTextWhite, text, Align::kCentre, true);
}

void Canvas::Tab(const ImVec2& min, const ImVec2& max, std::string_view text, bool selected, bool hovered) {
  const float rounding = Px(kCellRounding);
  const ImU32 fill = selected ? colours::kHeaderBlue : hovered ? colours::kPaperLight : colours::kSkyRim;
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), fill, rounding, ImDrawFlags_RoundCornersTop);
  Outline(list_, At(min.x, min.y), At(max.x, max.y), colours::kHeaderRim, rounding, Px(kCellRim), ImDrawFlags_RoundCornersTop);
  TextIn(min, max, kSmallSize, selected ? colours::kTextWhite : colours::kInk, text, Align::kCentre, selected, 6.0f);
}

void Canvas::Cell(const ImVec2& min, const ImVec2& max, bool focused, bool dimmed) {
  const float alpha = dimmed ? 0.55f : 1.0f;
  const float rounding = Px(kCellRounding);
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), Faded(focused ? colours::kOliveFocus : colours::kOlive, alpha), rounding);
  Outline(list_, At(min.x, min.y), At(max.x, max.y), Faded(colours::kOliveRim, alpha), rounding, Px(kCellRim));
  if (focused) {
    SunRing(ImVec2(min.x - 4.0f, (min.y + max.y) * 0.5f), (max.y - min.y) * 0.46f);
  }
}

void Canvas::Lcd(const ImVec2& min, const ImVec2& max, std::string_view text, bool arrows) {
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), colours::kLcdDark, Px(6.0f));
  Outline(list_, At(min.x, min.y), At(max.x, max.y), IM_COL32(0x0A, 0x22, 0x22, 0xFF), Px(6.0f), Px(2.0f));
  TextIn(min, max, kTextSize, colours::kLcdText, text, Align::kCentre, false, 26.0f);
  if (!arrows) {
    return;
  }
  const float mid = (min.y + max.y) * 0.5f, size = (max.y - min.y) * 0.22f;
  list_.AddTriangleFilled(At(min.x + 8.0f, mid), At(min.x + 8.0f + size * 1.4f, mid - size), At(min.x + 8.0f + size * 1.4f, mid + size), colours::kLcdText);
  list_.AddTriangleFilled(At(max.x - 8.0f, mid), At(max.x - 8.0f - size * 1.4f, mid - size), At(max.x - 8.0f - size * 1.4f, mid + size), colours::kLcdText);
}

void Canvas::Paper(const ImVec2& min, const ImVec2& max) {
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), colours::kPaperLight, Px(kCellRounding));
  Outline(list_, At(min.x, min.y), At(max.x, max.y), colours::kSkyRim, Px(kCellRounding), Px(kCellRim));
}

void Canvas::Bar(const ImVec2& min, const ImVec2& max, std::span<const BarSection> sections, int highlighted, float markShare) {
  constexpr float kBarInset = 4.0f;
  constexpr float kMarkDash = 3.0f;
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), colours::kLcdDark, Px(6.0f));
  Outline(list_, At(min.x, min.y), At(max.x, max.y), IM_COL32(0x0A, 0x22, 0x22, 0xFF), Px(6.0f), Px(2.0f));
  const float left = min.x + kBarInset, right = max.x - kBarInset, top = min.y + kBarInset, bottom = max.y - kBarInset;
  const float width = right - left;
  float x = left;
  ImVec2 lit[2];
  bool hasLit = false;
  for (size_t index = 0; index < sections.size(); ++index) {
    const float next = std::min(right, x + sections[index].share * width);
    if (next > x) {
      list_.AddRectFilled(At(x, top), At(next, bottom), sections[index].colour);
      list_.AddLine(At(next, top), At(next, bottom), colours::kLcdDark, Px(1.0f));
    }
    if (static_cast<int>(index) == highlighted) {
      lit[0] = ImVec2(x, top);
      lit[1] = ImVec2(std::max(next, x + 2.0f), bottom);
      hasLit = true;
    }
    x = next;
  }
  if (markShare > 0.0f) {
    const float mark = left + std::min(markShare, 1.0f) * width;
    for (float y = top; y < bottom; y += kMarkDash * 2.0f) {
      list_.AddLine(At(mark, y), At(mark, std::min(bottom, y + kMarkDash)), colours::kLcdText, Px(2.0f));
    }
  }
  if (hasLit) {
    list_.AddRect(At(lit[0].x - 1.0f, lit[0].y - 2.0f), At(lit[1].x + 1.0f, lit[1].y + 2.0f), colours::kCursorRed, 0.0f, 0, Px(3.0f));
    list_.AddRect(At(lit[0].x, lit[0].y - 1.0f), At(lit[1].x, lit[1].y + 1.0f), colours::kCursorYellow, 0.0f, 0, Px(1.5f));
  }
}

void Canvas::Note(const ImVec2& at, std::string_view text) {
  constexpr float kPadX = 10.0f;
  constexpr float kHeight = 28.0f;
  const float width = TextWidth(kSmallSize, text) + kPadX * 2.0f;
  const ImVec2 min(std::clamp(at.x, 0.0f, kScreen.x - width), std::clamp(at.y, 0.0f, kScreen.y - kHeight));
  const ImVec2 max(min.x + width, min.y + kHeight);
  Paper(min, max);
  TextIn(min, max, kSmallSize, colours::kInk, text, Align::kCentre, false, kPadX);
}

void Canvas::Triangle(const ImVec2& a, const ImVec2& b, const ImVec2& c, ImU32 fill, ImU32 edge, float thickness) {
  if (fill != 0) {
    list_.AddTriangleFilled(At(a.x, a.y), At(b.x, b.y), At(c.x, c.y), fill);
  }
  if (edge != 0) {
    list_.AddTriangle(At(a.x, a.y), At(b.x, b.y), At(c.x, c.y), edge, Px(thickness));
  }
}

void Canvas::Monitor(const ImVec2& min, const ImVec2& max, float rounding) {
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), colours::kPipScreenDeep, Px(rounding), ImDrawFlags_RoundCornersBottom);
  // Inside the rim: open at the top, where the tabs stand, and rounded at the bottom. How far in its sides are at a
  // height, where the bottom corners round off.
  const float left = min.x + kMonitorRim, right = max.x - kMonitorRim;
  const float top = min.y, bottom = max.y - kMonitorRim;
  const float corner = std::max(0.0f, rounding - kMonitorRim);
  const auto inset = [&](float y) {
    const float into = y - (bottom - corner);
    return into <= 0.0f ? 0.0f : corner - std::sqrt(std::max(0.0f, corner * corner - into * into));
  };
  for (float y = top + kScanLineGap * 0.5f; y < bottom; y += kScanLineGap) {
    list_.AddLine(At(left + inset(y), y), At(right - inset(y), y), IM_COL32(0x0F, 0x7B, 0xBF, 22), std::max(1.0f, Px(1.0f)));
  }
  // The band comes out from under the tabs and goes under the bottom rim, cut to the inside's shape on its way.
  const double frame = std::fmod(ImGui::GetTime() * kFramesASecond, kLoopFrames);
  if (frame > kBandStart && frame < kBandEnd && bottom > top) {
    const float through = static_cast<float>((frame - kBandStart) / (kBandEnd - kBandStart));
    const float band = (bottom - top) * kBandShare;
    const float bandTop = top - band + (bottom - top + band) * through;
    const float from = std::max(top, bandTop);
    const float to = std::min(bottom, bandTop + band);
    std::vector<float> heights{from};
    const float roundFrom = std::max(from, bottom - corner);
    for (int i = 0; i <= kCornerSteps && roundFrom < to; ++i) {
      heights.push_back(roundFrom + (to - roundFrom) * float(i) / kCornerSteps);
    }
    heights.push_back(to);
    std::vector<ImVec2> points;
    for (const float y : heights) {
      points.push_back(At(left + inset(y), y));
    }
    for (auto y = heights.rbegin(); y != heights.rend(); ++y) {
      points.push_back(At(right - inset(*y), *y));
    }
    if (to > from) {
      list_.AddConvexPolyFilled(points.data(), static_cast<int>(points.size()), IM_COL32(0xFF, 0xFF, 0xFF, kBandAlpha));
    }
  }
  // The rim down the sides and round the bottom; the tabs are its top.
  const ImVec2 a = At(min.x, min.y), b = At(max.x, max.y);
  const float half = Px(kMonitorRim) * 0.5f;
  const float round = std::max(0.0f, Px(rounding) - half);
  const float pi = std::numbers::pi_v<float>;
  list_.PathLineTo(ImVec2(a.x + half, a.y));
  list_.PathArcTo(ImVec2(a.x + half + round, b.y - half - round), round, pi, pi * 0.5f);
  list_.PathArcTo(ImVec2(b.x - half - round, b.y - half - round), round, pi * 0.5f, 0.0f);
  list_.PathLineTo(ImVec2(b.x - half, a.y));
  list_.PathStroke(colours::kHeaderBlue, ImDrawFlags_None, Px(kMonitorRim));
}

float Canvas::Prompt(const ImVec2& at, std::string_view buttons, std::string_view label) {
  float x = at.x;
  ImU32 colour = colours::kPromptShoulder;
  const float top = at.y + (kPromptHeight - kPictureHeight) * 0.5f;
  for (const std::string_view word : Words(buttons)) {
    const Button* button = FindButton(word);
    const Picture* picture = button != nullptr ? FindPicture(button->picture) : nullptr;
    const float width = PictureWidth(picture);
    if (button != nullptr) {
      colour = button->colour;
    }
    if (picture != nullptr) {
      list_.AddImage(picture->texture, At(x, top), At(x + width, top + kPictureHeight));
    } else {
      // Until the picture can be drawn, a disc in the button's colour with its name.
      const ImVec2 centre(x + width * 0.5f, at.y + kPromptHeight * 0.5f);
      list_.AddCircleFilled(At(centre.x, centre.y), Px(kPromptHeight * 0.5f), IM_COL32(0x20, 0x20, 0x20, 0xFF));
      list_.AddCircleFilled(At(centre.x, centre.y), Px(kPromptHeight * 0.5f - 3.0f), colour);
      TextIn(ImVec2(x, at.y), ImVec2(x + width, at.y + kPromptHeight), kSmallSize, colours::kInk, word, Align::kCentre, false, 0.0f);
    }
    x += width + kPictureGap;
  }
  const float labelX = x - kPictureGap + kPromptPictureGap;
  TextIn(ImVec2(labelX, at.y), ImVec2(labelX + TextWidth(kTextSize, label), at.y + kPromptHeight), kTextSize, colour, label, Align::kLeft, true, 0.0f);
  return PromptWidth(buttons, label);
}

float Canvas::PromptWidth(std::string_view buttons, std::string_view label) const {
  float width = 0.0f;
  for (const std::string_view word : Words(buttons)) {
    const Button* button = FindButton(word);
    width += PictureWidth(button != nullptr ? FindPicture(button->picture) : nullptr) + kPictureGap;
  }
  return width - kPictureGap + kPromptPictureGap + TextWidth(kTextSize, label) + kPromptGap;
}

void Canvas::SunRing(const ImVec2& at, float radius) {
  const ImVec2 centre = At(at.x, at.y);
  const float r = Px(radius);
  // Rays of red round a yellow ring, as the game's icon_cursor.
  for (int i = 0; i < kRays; ++i) {
    const float angle = (float(i) / kRays) * 2.0f * std::numbers::pi_v<float> + float(ImGui::GetTime()) * 0.8f;
    const float spread = 0.22f;
    const ImVec2 tip(centre.x + std::cos(angle) * r, centre.y + std::sin(angle) * r);
    const ImVec2 left(centre.x + std::cos(angle - spread) * r * 0.62f, centre.y + std::sin(angle - spread) * r * 0.62f);
    const ImVec2 right(centre.x + std::cos(angle + spread) * r * 0.62f, centre.y + std::sin(angle + spread) * r * 0.62f);
    list_.AddTriangleFilled(left, tip, right, colours::kCursorRed);
  }
  list_.AddCircleFilled(centre, r * 0.62f, colours::kCursorYellow);
  list_.AddCircle(centre, r * 0.62f, colours::kCursorRed, 0, Px(2.5f));
  list_.AddCircleFilled(centre, r * 0.32f, colours::kCursorRed);
}

float Canvas::TextWidth(float size, std::string_view text) const {
  return font_->CalcTextSizeA(Px(size), FLT_MAX, 0.0f, text.data(), text.data() + text.size()).x / scale_;
}

void Canvas::Text(const ImVec2& at, float size, ImU32 colour, std::string_view text, Align align, bool rim) {
  float x = at.x;
  if (align == Align::kCentre) {
    x -= TextWidth(size, text) * 0.5f;
  } else if (align == Align::kRight) {
    x -= TextWidth(size, text);
  }
  const ImVec2 p = At(x, at.y);
  const char* begin = text.data();
  const char* end = text.data() + text.size();
  if (rim) {
    const float o = std::max(1.0f, Px(1.5f));
    const ImU32 shadow = IM_COL32(0x0F, 0x0F, 0x0F, (colour >> IM_COL32_A_SHIFT) & 0xFF);
    for (const ImVec2 d : {ImVec2(-o, 0.0f), ImVec2(o, 0.0f), ImVec2(0.0f, -o), ImVec2(0.0f, o), ImVec2(o, o)}) {
      list_.AddText(font_, Px(size), ImVec2(p.x + d.x, p.y + d.y), shadow, begin, end);
    }
  }
  list_.AddText(font_, Px(size), p, colour, begin, end);
}

void Canvas::TextIn(const ImVec2& min, const ImVec2& max, float size, ImU32 colour, std::string_view text, Align align, bool rim, float pad) {
  const float y = (min.y + max.y) * 0.5f - size * 0.5f;
  float x = min.x + pad;
  if (align == Align::kCentre) {
    x = (min.x + max.x) * 0.5f;
  } else if (align == Align::kRight) {
    x = max.x - pad;
  }
  Text(ImVec2(x, y), size, colour, text, align, rim);
}

void Canvas::WrappedIn(const ImVec2& min, const ImVec2& max, float size, ImU32 colour, std::string_view text, Align align) {
  // The lines as the font breaks them at the box's width, then each placed as a line of its own.
  std::vector<std::string_view> lines;
  const char* at = text.data();
  const char* end = text.data() + text.size();
  while (at < end) {
    const char* newline = std::find(at, end, '\n');
    const char* split = font_->CalcWordWrapPosition(Px(size), at, newline, Px(max.x - min.x));
    if (split == at) {
      split = std::min(newline, at + 1);
    }
    lines.emplace_back(at, static_cast<size_t>(split - at));
    at = split;
    while (at < end && (*at == ' ' || *at == '\n')) {
      ++at;
    }
  }
  float y = (min.y + max.y) * 0.5f - size * float(lines.size()) * 0.5f;
  for (const std::string_view line : lines) {
    TextIn(ImVec2(min.x, y), ImVec2(max.x, y + size), size, colour, line, align, false, 0.0f);
    y += size;
  }
}

void Canvas::Image(const ImVec2& min, const ImVec2& max, ImTextureID texture, float radians, const ImVec2& centre) {
  const float c = std::cos(radians), s = std::sin(radians);
  // Clockwise on the screen, whose y runs down.
  const auto turned = [&](float x, float y) {
    const float dx = x - centre.x, dy = y - centre.y;
    return At(centre.x + dx * c - dy * s, centre.y + dx * s + dy * c);
  };
  list_.AddImageQuad(texture, turned(min.x, min.y), turned(max.x, min.y), turned(max.x, max.y), turned(min.x, max.y));
}

void Canvas::ImageUv(const ImVec2& min, const ImVec2& max, ImTextureID texture, const ImVec2& uvMin, const ImVec2& uvMax) {
  list_.AddImage(texture, At(min.x, min.y), At(max.x, max.y), uvMin, uvMax);
}

void Canvas::Fill(ImTextureID texture) {
  list_.AddImage(texture, min_, ImVec2(min_.x + size_.x, min_.y + size_.y));
}

void Canvas::Rect(const ImVec2& min, const ImVec2& max, ImU32 colour, float rounding) {
  list_.AddRectFilled(At(min.x, min.y), At(max.x, max.y), colour, Px(rounding));
}

void Canvas::Line(const ImVec2& a, const ImVec2& b, ImU32 colour, float thickness) {
  list_.AddLine(At(a.x, a.y), At(b.x, b.y), colour, Px(thickness));
}

}  // namespace detip::native::settings
