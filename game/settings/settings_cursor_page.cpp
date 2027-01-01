// settings cursor page, native only: the PC settings' Cursor page (settings_cursor_page.h).

#include "game/settings/settings_cursor_page.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <utility>

#include <imgui.h>

#include "game/cursor/cursor_colours.h"

namespace detip::native::settings {

namespace {

using cursor::CursorBasic;
using cursor::CursorColourMode;
using cursor::CursorLook;
constexpr uint32_t kRings = cursor::kCursorColourRings;
constexpr uint32_t kWedges = cursor::kCursorColourWedges;

// What is being picked: in Basic one of its three colours, in Advanced one of the 32 parts, and how far round the ring
// a change to it spreads.
enum class BasicPart : int { kRing1Top = 0, kRing0Top = 1, kBase = 2 };
enum class Spread : int { kOne = 0, kEveryOther = 1, kRing = 2, kBoth = 3 };

struct Part {
  uint32_t ring = 1;
  uint32_t wedge = 0;
  bool base = false;
};

struct Picking {
  BasicPart basic = BasicPart::kRing1Top;
  Part part;
  Spread spread = Spread::kOne;
};
Picking g_picking;

// The Part row steps through the 32 in this order: the yellow wedges first (ring 1), each wedge's top then its base,
// then the red ones.
constexpr uint32_t kParts = kRings * kWedges * 2;

uint32_t IndexOf(const Part& part) {
  return (part.ring == 1 ? 0u : kWedges * 2) + part.wedge * 2 + (part.base ? 1u : 0u);
}

Part PartAt(uint32_t index) {
  return {.ring = index < kWedges * 2 ? 1u : 0u, .wedge = (index % (kWedges * 2)) / 2, .base = index % 2 == 1};
}

std::string NameOf(const Part& part) {
  return std::string(part.ring == 1 ? "Yellow " : "Red ") + std::to_string(part.wedge + 1) + (part.base ? " Base" : " Top");
}

std::vector<std::string> PartNames() {
  std::vector<std::string> names;
  for (uint32_t index = 0; index < kParts; ++index) {
    names.push_back(NameOf(PartAt(index)));
  }
  return names;
}

// Whether a change to the picked part reaches this one: the same kind (top or base), on the wedges its spread covers.
bool Reaches(const Part& part) {
  const Part& picked = g_picking.part;
  if (part.base != picked.base) {
    return false;
  }
  switch (g_picking.spread) {
    case Spread::kOne:
      return part.ring == picked.ring && part.wedge == picked.wedge;
    case Spread::kEveryOther:
      return part.ring == picked.ring && part.wedge % 2 == picked.wedge % 2;
    case Spread::kRing:
      return part.ring == picked.ring;
    case Spread::kBoth:
      return true;
  }
  return false;
}

// A colour as hue (0 to 360), saturation and brightness (0 to 1), kept for the colour being picked so a hue survives a
// grey (a colour with no saturation has none of its own).
struct Hsv {
  double h = 0.0, s = 0.0, v = 0.0;
};

struct Kept {
  uint32_t colour = 0xFFFFFFFF;  // no colour has these alpha bits, so the first read converts
  Hsv hsv;
};
Kept g_kept;

Hsv ToHsv(uint32_t colour) {
  const double r = ((colour >> 24) & 0xFF) / 255.0, g = ((colour >> 16) & 0xFF) / 255.0, b = ((colour >> 8) & 0xFF) / 255.0;
  const double high = std::max({r, g, b}), low = std::min({r, g, b}), range = high - low;
  Hsv hsv{.h = 0.0, .s = high > 0.0 ? range / high : 0.0, .v = high};
  if (range > 0.0) {
    if (high == r) {
      hsv.h = 60.0 * std::fmod((g - b) / range, 6.0);
    } else if (high == g) {
      hsv.h = 60.0 * ((b - r) / range + 2.0);
    } else {
      hsv.h = 60.0 * ((r - g) / range + 4.0);
    }
    if (hsv.h < 0.0) {
      hsv.h += 360.0;
    }
  }
  return hsv;
}

uint32_t FromHsv(const Hsv& hsv) {
  const double c = hsv.v * hsv.s, x = c * (1.0 - std::abs(std::fmod(hsv.h / 60.0, 2.0) - 1.0)), m = hsv.v - c;
  double r = 0.0, g = 0.0, b = 0.0;
  switch (static_cast<int>(hsv.h / 60.0) % 6) {
    case 0: r = c, g = x; break;
    case 1: r = x, g = c; break;
    case 2: g = c, b = x; break;
    case 3: g = x, b = c; break;
    case 4: r = x, b = c; break;
    default: r = c, b = x; break;
  }
  const auto byte = [m](double value) { return static_cast<uint32_t>(std::lround(std::clamp(value + m, 0.0, 1.0) * 255.0)); };
  return byte(r) << 24 | byte(g) << 16 | byte(b) << 8;
}

uint32_t& ColourOf(CursorLook& look, const Part& part) {
  return (part.base ? look.base : look.top)[part.ring][part.wedge];
}

// The colour being picked, as the settings have it now, or the game's for it.
uint32_t Picked(bool game) {
  if (cursor::cursorColoursMode() == CursorColourMode::kAdvanced) {
    CursorLook look = game ? cursor::cursorColoursGameLook() : cursor::cursorColoursAdvanced();
    return ColourOf(look, g_picking.part);
  }
  const CursorBasic basic = game ? cursor::cursorColoursGameBasic() : cursor::cursorColoursBasic();
  switch (g_picking.basic) {
    case BasicPart::kRing1Top:
      return basic.ring1Top;
    case BasicPart::kRing0Top:
      return basic.ring0Top;
    case BasicPart::kBase:
      return basic.base;
  }
  return basic.base;
}

// The picked colour set, in Advanced on every part its spread reaches.
void SetPicked(uint32_t colour) {
  if (cursor::cursorColoursMode() == CursorColourMode::kAdvanced) {
    CursorLook look = cursor::cursorColoursAdvanced();
    for (uint32_t index = 0; index < kParts; ++index) {
      if (const Part part = PartAt(index); Reaches(part)) {
        ColourOf(look, part) = colour;
      }
    }
    cursor::cursorColoursSetAdvanced(look);
    return;
  }
  CursorBasic basic = cursor::cursorColoursBasic();
  (g_picking.basic == BasicPart::kRing1Top ? basic.ring1Top : g_picking.basic == BasicPart::kRing0Top ? basic.ring0Top : basic.base) = colour;
  cursor::cursorColoursSetBasic(basic);
}

Hsv PickedHsv() {
  const uint32_t colour = Picked(false);
  if (colour != g_kept.colour) {
    g_kept = {colour, ToHsv(colour)};
  }
  return g_kept.hsv;
}

// One of the picked colour's three numbers changed.
void SetPickedHsv(double Hsv::*field, double value) {
  Hsv hsv = PickedHsv();
  hsv.*field = value;
  const uint32_t colour = FromHsv(hsv);
  g_kept = {colour, hsv};
  SetPicked(colour);
}

GameOption Choice(std::string label, std::string help, std::vector<std::string> choices, std::function<double()> get, std::function<void(double)> set) {
  return {.label = std::move(label), .help = std::move(help), .choices = std::move(choices), .min = 0.0, .max = 1.0, .step = 1.0, .shown = 1.0, .percent = false, .defaultValue = 0.0, .get = std::move(get), .set = std::move(set), .available = {}, .recorded = false};
}

GameOption Number(std::string label, std::string help, double max, double step, bool percent, double Hsv::*field) {
  return {.label = std::move(label),
          .help = std::move(help),
          .choices = {},
          .min = 0.0,
          .max = max,
          .step = step,
          .shown = 1.0,
          .percent = percent,
          .defaultValue = ToHsv(Picked(true)).*field,
          .get = [field] { return PickedHsv().*field; },
          .set = [field](double value) { SetPickedHsv(field, value); },
          .available = {},
          .recorded = false};
}

// The ring as drawn beside the board, in the screen's 1280 by 720 units.
constexpr ImVec2 kCardMin{1096.0f, 196.0f};
constexpr ImVec2 kCardMax{1268.0f, 470.0f};
constexpr ImVec2 kRingCentre{1182.0f, 320.0f};
constexpr float kRingRadius = 54.0f;
constexpr float kWedgeReach = 20.0f;  // from the ring to a wedge's point, and to its flat side
constexpr float kWedgeHalfWidth = 18.0f;
// A wedge is drawn as its base with its top inset in it, this much of its size, so both can be seen and clicked.
constexpr float kTopScale = 0.55f;
constexpr float kEdgeLine = 1.5f;
constexpr float kLitLine = 3.0f;

using Corners = std::array<ImVec2, 3>;

// A wedge's three corners: ring 1's point in toward the middle, ring 0's out, half a wedge round from them, wedge 0 at
// the top and the rest clockwise.
Corners WedgeCorners(uint32_t ring, uint32_t wedge) {
  const float turn = std::numbers::pi_v<float> * (-0.5f + float(wedge) / 4.0f + (ring == 0 ? 0.125f : 0.0f));
  const ImVec2 out(std::cos(turn), std::sin(turn)), across(-out.y, out.x);
  const float tip = ring == 0 ? kWedgeReach : -kWedgeReach, flat = -tip;
  const auto at = [&](float along, float side) { return ImVec2(kRingCentre.x + out.x * (kRingRadius + along) + across.x * side, kRingCentre.y + out.y * (kRingRadius + along) + across.y * side); };
  return {at(tip, 0.0f), at(flat, kWedgeHalfWidth), at(flat, -kWedgeHalfWidth)};
}

// The top's corners: the base's drawn smaller about its middle.
Corners TopCorners(const Corners& base) {
  const ImVec2 middle((base[0].x + base[1].x + base[2].x) / 3.0f, (base[0].y + base[1].y + base[2].y) / 3.0f);
  Corners top;
  for (size_t i = 0; i < top.size(); ++i) {
    top[i] = ImVec2(middle.x + (base[i].x - middle.x) * kTopScale, middle.y + (base[i].y - middle.y) * kTopScale);
  }
  return top;
}

bool Inside(const Corners& t, const ImVec2& p) {
  const auto side = [](const ImVec2& a, const ImVec2& b, const ImVec2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
  const float d1 = side(t[0], t[1], p), d2 = side(t[1], t[2], p), d3 = side(t[2], t[0], p);
  return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
}

ImU32 Colour(uint32_t colour) {
  return IM_COL32((colour >> 24) & 0xFF, (colour >> 16) & 0xFF, (colour >> 8) & 0xFF, 0xFF);
}

// Whether a change now reaches this part, which the card lights.
bool Lit(const Part& part) {
  switch (cursor::cursorColoursMode()) {
    case CursorColourMode::kGame:
      return false;
    case CursorColourMode::kBasic:
      if (g_picking.basic == BasicPart::kBase) {
        return part.base;
      }
      return !part.base && part.ring == (g_picking.basic == BasicPart::kRing1Top ? 1u : 0u);
    case CursorColourMode::kAdvanced:
      return Reaches(part);
  }
  return false;
}

// A click on a part picks it: in Advanced that part, in Basic the colour it has.
void Pick(const Part& part) {
  if (cursor::cursorColoursMode() == CursorColourMode::kAdvanced) {
    g_picking.part = part;
  } else {
    g_picking.basic = part.base ? BasicPart::kBase : part.ring == 1 ? BasicPart::kRing1Top : BasicPart::kRing0Top;
  }
}

// What the card says under the ring: what a change reaches.
std::string Caption() {
  switch (cursor::cursorColoursMode()) {
    case CursorColourMode::kGame:
      return "As the game ships it";
    case CursorColourMode::kBasic:
      return g_picking.basic == BasicPart::kBase ? "Every base" : g_picking.basic == BasicPart::kRing1Top ? "The yellow wedges' tops" : "The red wedges' tops";
    case CursorColourMode::kAdvanced:
      break;
  }
  const Part& part = g_picking.part;
  const std::string ring = part.ring == 1 ? "yellow" : "red";
  const std::string kind = part.base ? "base" : "top";
  switch (g_picking.spread) {
    case Spread::kOne:
      return NameOf(part);
    case Spread::kEveryOther:
      return "Every other " + ring + " wedge's " + kind;
    case Spread::kRing:
      return "The " + ring + " wedges' " + kind + "s";
    case Spread::kBoth:
      return "Every wedge's " + kind;
  }
  return {};
}

}  // namespace

std::vector<GameOption> settingsCursorPageRows() {
  std::vector<GameOption> rows;
  rows.push_back(Choice("Cursor Colours", "The cursor's colours: the game's own, three of your own (Basic), or every wedge's top and base (Advanced). Tools and shops keep their own tops.", {"The Game's", "Basic", "Advanced"}, [] { return double(cursor::cursorColoursMode()); }, [](double value) { cursor::cursorColoursSetMode(static_cast<CursorColourMode>(static_cast<int>(value))); }));
  switch (cursor::cursorColoursMode()) {
    case CursorColourMode::kGame:
      return rows;
    case CursorColourMode::kBasic:
      rows.push_back(Choice("Colour", "Which colour the three below change; or click a wedge's top or base beside.", {"Yellow Tops", "Red Tops", "Every Base"}, [] { return double(g_picking.basic); }, [](double value) { g_picking.basic = static_cast<BasicPart>(static_cast<int>(value)); }));
      break;
    case CursorColourMode::kAdvanced:
      rows.push_back(Choice("Part", "Which wedge's top or base the three below change, the yellow wedges pointing in and the red ones out, numbered from the top round to the right; or click one beside.", PartNames(), [] { return double(IndexOf(g_picking.part)); }, [](double value) { g_picking.part = PartAt(static_cast<uint32_t>(value)); }));
      rows.push_back(Choice("Applies To", "How far round the ring a change reaches: the part alone, every other wedge of its ring, its whole ring, or both rings, its kind of part (top or base) only. What it reaches is lit beside.", {"This Part", "Every Other", "Its Ring", "Both Rings"}, [] { return double(g_picking.spread); }, [](double value) { g_picking.spread = static_cast<Spread>(static_cast<int>(value)); }));
      break;
  }
  rows.push_back(Number("Hue", "The colour's hue, round the colour wheel from red.", 355.0, 5.0, false, &Hsv::h));
  rows.push_back(Number("Saturation", "How strong the colour is, from grey to full.", 1.0, 0.05, true, &Hsv::s));
  rows.push_back(Number("Brightness", "How bright the colour is, from black to full.", 1.0, 0.05, true, &Hsv::v));
  return rows;
}

void settingsCursorPageDrawBeside(Canvas& canvas) {
  canvas.Paper(kCardMin, kCardMax);
  canvas.TextIn(ImVec2(kCardMin.x, kCardMin.y + 6.0f), ImVec2(kCardMax.x, kCardMin.y + 40.0f), kTextSize, colours::kInk, "Your Cursor", Align::kCentre);
  const CursorColourMode mode = cursor::cursorColoursMode();
  const CursorLook look = mode == CursorColourMode::kGame ? cursor::cursorColoursGameLook() : mode == CursorColourMode::kBasic ? cursor::cursorColoursFromBasic(cursor::cursorColoursBasic()) : cursor::cursorColoursAdvanced();
  const float pulse = 0.6f + 0.4f * std::sin(static_cast<float>(ImGui::GetTime()) * 6.0f);
  const ImU32 lit = IM_COL32(255, 255, 255, static_cast<int>(255 * pulse));
  const ImU32 edge = IM_COL32(0, 0, 0, 110);
  const ImVec2 pointer = canvas.Pointer();
  const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && mode != CursorColourMode::kGame;
  for (uint32_t ring = 0; ring < kRings; ++ring) {
    for (uint32_t wedge = 0; wedge < kWedges; ++wedge) {
      const Corners base = WedgeCorners(ring, wedge);
      const Corners top = TopCorners(base);
      canvas.Triangle(base[0], base[1], base[2], Colour(look.base[ring][wedge]), edge, kEdgeLine);
      canvas.Triangle(top[0], top[1], top[2], Colour(look.top[ring][wedge]), edge, kEdgeLine);
      if (Lit({ring, wedge, true})) {
        canvas.Triangle(base[0], base[1], base[2], 0, lit, kLitLine);
      }
      if (Lit({ring, wedge, false})) {
        canvas.Triangle(top[0], top[1], top[2], 0, lit, kLitLine);
      }
      if (clicked && Inside(base, pointer)) {
        Pick({ring, wedge, !Inside(top, pointer)});
      }
    }
  }
  canvas.WrappedIn(ImVec2(kCardMin.x + 8.0f, kRingCentre.y + kRingRadius + kWedgeReach + 12.0f), ImVec2(kCardMax.x - 8.0f, kCardMax.y - 40.0f), kSmallSize, colours::kInk, Caption(), Align::kCentre);
  if (mode != CursorColourMode::kGame) {
    canvas.WrappedIn(ImVec2(kCardMin.x + 8.0f, kCardMax.y - 40.0f), ImVec2(kCardMax.x - 8.0f, kCardMax.y - 6.0f), 15.0f, colours::kInk, "Click a top or its base to pick it", Align::kCentre);
  }
}

}  // namespace detip::native::settings
