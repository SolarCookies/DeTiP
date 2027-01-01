// TiP/CursorColour: the cursor's colours while it targets the component's avatar, Basic's three or Advanced's 32.

#include <array>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/cursor_colour.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/interact.h"

namespace detip::native::modding::avatars {

namespace {

using cursor::CursorColours;
using cursor::CursorLook;
using fabric::content::ComponentContext;

constexpr std::string_view kAdvanced = "Advanced";
constexpr std::string_view kOverrideTools = "OverrideTools";
// Ring 0's wedges are the red topped ones and ring 1's the yellow (cursor_colours.h).
constexpr std::array<std::string_view, cursor::kCursorColourRings> kRings = {"red", "yellow"};

struct Look {
  uint64_t object = 0;
  TargetLook shown;
};

// By the component's id; with two on one object the first shows.
std::map<uint32_t, Look>& Looks() {
  static auto* const looks = new std::map<uint32_t, Look>();
  return *looks;
}

bool gChanged = false;

// "#RRGGBB" as the cursor keeps a colour.
uint32_t CursorColourOf(const ComponentValues& values, const std::string& name) {
  const std::array<float, 3> colour = ColourOf(ValueOf<std::string>(values, name.c_str()));
  uint32_t packed = 0;
  for (const float channel : colour) {
    packed = packed << 8 | static_cast<uint32_t>(channel * 255.0f + 0.5f);
  }
  return packed << 8;
}

CursorLook LookOf(const ComponentValues& values) {
  if (ValueOf<std::string>(values, "style") != kAdvanced) {
    return cursor::cursorColoursFromBasic({.ring1Top = CursorColourOf(values, "yellow_wedge_tops"), .ring0Top = CursorColourOf(values, "red_wedge_tops"), .base = CursorColourOf(values, "every_base")});
  }
  CursorLook look;
  for (uint32_t ring = 0; ring < cursor::kCursorColourRings; ++ring) {
    for (uint32_t wedge = 0; wedge < cursor::kCursorColourWedges; ++wedge) {
      look.top[ring][wedge] = CursorColourOf(values, std::format("{}_wedge_{}_top", kRings[ring], wedge + 1));
      look.base[ring][wedge] = CursorColourOf(values, std::format("{}_wedge_{}_base", kRings[ring], wedge + 1));
    }
  }
  return look;
}

const TargetLook* LookOfObject(uint64_t handle) {
  for (const auto& [id, look] : Looks()) {
    if (look.object == handle) {
      return &look.shown;
    }
  }
  return nullptr;
}

}  // namespace

const TargetLook* LookOfTarget(const cursor::cursorInst_s* cursor, const avatar::avatarInst_s* target) {
  if (Looks().empty()) {
    return nullptr;
  }
  const uint64_t handle = target != nullptr ? HandleOf(*target) : PlaceUnder(cursor);
  return handle != 0 ? LookOfObject(handle) : nullptr;
}

bool LooksChanged() {
  return std::exchange(gChanged, false);
}

void ShowCursorColour(ComponentContext& context) {
  Looks()[context.id] = {.object = context.object.handle, .shown = {.look = LookOf(context.properties), .over_tools = ValueOf<std::string>(context.properties, "applies") == kOverrideTools}};
  gChanged = true;
}

void HideCursorColour(ComponentContext& context) {
  gChanged = Looks().erase(context.id) != 0 || gChanged;
}

}  // namespace detip::native::modding::avatars
