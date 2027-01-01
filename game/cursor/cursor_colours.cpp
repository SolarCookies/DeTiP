// cursor colours, native only: the player's cursor colours (cursor_colours.h).

#include "game/cursor/cursor_colours.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <format>
#include <mutex>
#include <vector>

#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/garden/garden_types.h"
#include "game/modding/avatars/cursor_colour.h"
#include "game/settings/settings.h"
#include "platform/platform_log.h"

namespace detip::native::cursor {

namespace {

// The game's colours for player 1: the `cursor` appearance's tops and the first player colour (the marker's parameters
// +284), as read in the game by stage 1.
constexpr uint32_t kGameRing0Top = 0xFF000000;
constexpr uint32_t kGameRing1Top = 0xFFFF0000;
constexpr uint32_t kGameBase = 0xFF000600;

// The plain cursor's appearance (meCursorToolSelectLiveBasedActiveColour's kAppearanceCursor).
constexpr std::string_view kPlainAppearance = "aid_misc_pinata_cursor_marker_appearance_cursor";

constexpr std::string_view kModeTexts[] = {"game", "basic", "advanced"};

// The look the player's settings give, worked out on the game thread as they change and read by the draw, which may
// run on the render thread.
std::mutex g_lookMutex;
std::optional<CursorLook> g_look;
// The look of what the box's own cursor targets, while it shows.
std::optional<CursorLook> g_targetLook;
// A change waits to be shown on the cursors.
bool g_refresh = false;
// The appearance the tool picked while cursor_meSetAppearanceForTarget runs.
char g_picked[128] = {};

std::string FormatColour(uint32_t colour) {
  char text[8];
  std::snprintf(text, sizeof(text), "%06X", colour >> 8);
  return text;
}

std::optional<uint32_t> ParseColour(std::string_view text) {
  if (text.starts_with('#')) {
    text.remove_prefix(1);
  }
  if (text.size() != 6) {
    return std::nullopt;
  }
  uint32_t value = 0;
  for (const char c : text) {
    const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    if (digit < 0) {
      return std::nullopt;
    }
    value = value << 4 | static_cast<uint32_t>(digit);
  }
  return value << 8;
}

// A list of exactly `count` colours, comma separated.
std::optional<std::vector<uint32_t>> ParseList(std::string_view text, size_t count) {
  std::vector<uint32_t> colours;
  while (colours.size() < count) {
    const size_t comma = text.find(',');
    const std::optional<uint32_t> colour = ParseColour(text.substr(0, comma));
    if (!colour) {
      return std::nullopt;
    }
    colours.push_back(*colour);
    if (comma == std::string_view::npos) {
      break;
    }
    text.remove_prefix(comma + 1);
  }
  if (colours.size() != count) {
    return std::nullopt;
  }
  return colours;
}

// The player's look as the settings have it; none in the game's own mode.
std::optional<CursorLook> SettingsLook() {
  switch (cursorColoursMode()) {
    case CursorColourMode::kBasic:
      if (const std::optional<CursorBasic> basic = cursorColoursParseBasic(settings::settingsText(settings::kCursorColoursBasic))) {
        return cursorColoursFromBasic(*basic);
      }
      return std::nullopt;
    case CursorColourMode::kAdvanced:
      return cursorColoursParseAdvanced(settings::settingsText(settings::kCursorColoursAdvanced));
    case CursorColourMode::kGame:
      return std::nullopt;
  }
  return std::nullopt;
}

std::optional<CursorLook> CurrentLook() {
  std::lock_guard lock(g_lookMutex);
  return g_look;
}

void SetTargetLook(const std::optional<CursorLook>& look) {
  std::lock_guard lock(g_lookMutex);
  g_targetLook = look;
}

// The cursors the player's look shows on: the box's own, not a couch partner's.
bool ShowsLook(const cursorInst_s* cursor) {
  return cursor != nullptr && cursor->couch == 0;
}

}  // namespace

CursorBasic cursorColoursGameBasic() {
  return {.ring1Top = kGameRing1Top, .ring0Top = kGameRing0Top, .base = kGameBase};
}

CursorLook cursorColoursGameLook() {
  return cursorColoursFromBasic(cursorColoursGameBasic());
}

CursorLook cursorColoursFromBasic(const CursorBasic& basic) {
  CursorLook look;
  for (uint32_t wedge = 0; wedge < kCursorColourWedges; ++wedge) {
    look.top[0][wedge] = basic.ring0Top;
    look.top[1][wedge] = basic.ring1Top;
    look.base[0][wedge] = basic.base;
    look.base[1][wedge] = basic.base;
  }
  return look;
}

std::optional<CursorBasic> cursorColoursParseBasic(std::string_view text) {
  const std::optional<std::vector<uint32_t>> colours = ParseList(text, 3);
  if (!colours) {
    return std::nullopt;
  }
  return CursorBasic{.ring1Top = (*colours)[0], .ring0Top = (*colours)[1], .base = (*colours)[2]};
}

std::string cursorColoursFormatBasic(const CursorBasic& basic) {
  return FormatColour(basic.ring1Top) + "," + FormatColour(basic.ring0Top) + "," + FormatColour(basic.base);
}

std::optional<CursorLook> cursorColoursParseAdvanced(std::string_view text) {
  const std::optional<std::vector<uint32_t>> colours = ParseList(text, kCursorColourRings * kCursorColourWedges * 2);
  if (!colours) {
    return std::nullopt;
  }
  CursorLook look;
  size_t at = 0;
  for (uint32_t ring = 0; ring < kCursorColourRings; ++ring) {
    for (uint32_t wedge = 0; wedge < kCursorColourWedges; ++wedge) {
      look.top[ring][wedge] = (*colours)[at++];
    }
    for (uint32_t wedge = 0; wedge < kCursorColourWedges; ++wedge) {
      look.base[ring][wedge] = (*colours)[at++];
    }
  }
  return look;
}

std::string cursorColoursFormatAdvanced(const CursorLook& look) {
  std::string text;
  for (uint32_t ring = 0; ring < kCursorColourRings; ++ring) {
    for (const CursorColours* part : {&look.top, &look.base}) {
      for (uint32_t wedge = 0; wedge < kCursorColourWedges; ++wedge) {
        text += (text.empty() ? "" : ",") + FormatColour((*part)[ring][wedge]);
      }
    }
  }
  return text;
}

std::string_view cursorColoursModeText(CursorColourMode mode) {
  return kModeTexts[static_cast<size_t>(mode)];
}

bool cursorColoursAcceptsBasic(std::string_view text) {
  return text.empty() || cursorColoursParseBasic(text).has_value();
}

bool cursorColoursAcceptsAdvanced(std::string_view text) {
  return text.empty() || cursorColoursParseAdvanced(text).has_value();
}

CursorColourMode cursorColoursMode() {
  const std::string& text = settings::settingsText(settings::kCursorColourMode);
  for (size_t mode = 0; mode < std::size(kModeTexts); ++mode) {
    if (text == kModeTexts[mode]) {
      return static_cast<CursorColourMode>(mode);
    }
  }
  return CursorColourMode::kGame;
}

CursorBasic cursorColoursBasic() {
  return cursorColoursParseBasic(settings::settingsText(settings::kCursorColoursBasic)).value_or(cursorColoursGameBasic());
}

CursorLook cursorColoursAdvanced() {
  if (const std::optional<CursorLook> look = cursorColoursParseAdvanced(settings::settingsText(settings::kCursorColoursAdvanced))) {
    return *look;
  }
  return cursorColoursFromBasic(cursorColoursBasic());
}

void cursorColoursSetMode(CursorColourMode mode) {
  if (mode == CursorColourMode::kBasic && !cursorColoursParseBasic(settings::settingsText(settings::kCursorColoursBasic))) {
    cursorColoursSetBasic(cursorColoursBasic());
  }
  if (mode == CursorColourMode::kAdvanced && !cursorColoursParseAdvanced(settings::settingsText(settings::kCursorColoursAdvanced))) {
    cursorColoursSetAdvanced(cursorColoursAdvanced());
  }
  settings::settingsSet(settings::kCursorColourMode, cursorColoursModeText(mode));
}

void cursorColoursSetBasic(const CursorBasic& basic) {
  settings::settingsSet(settings::kCursorColoursBasic, cursorColoursFormatBasic(basic));
}

void cursorColoursSetAdvanced(const CursorLook& look) {
  settings::settingsSet(settings::kCursorColoursAdvanced, cursorColoursFormatAdvanced(look));
}

void cursorColoursSettingsChanged() {
  const std::optional<CursorLook> look = SettingsLook();
  {
    std::lock_guard lock(g_lookMutex);
    if (g_look == look) {
      return;
    }
    g_look = look;
  }
  g_refresh = true;
  // Logged as the mode changes, not for every colour stepped on the page.
  static std::optional<CursorColourMode> logged;
  const CursorColourMode mode = look ? cursorColoursMode() : CursorColourMode::kGame;
  if (logged != mode) {
    logged = mode;
    platform::LogInfo("cursor colours: the cursor shows {}", look ? std::format("the {} colours of the settings", cursorColoursModeText(mode)) : std::string("the game's own colours"));
  }
}

void cursorColoursGardenTick(garden::gardenMain_s* gardenMain) {
  if (!g_refresh || gardenMain == nullptr) {
    return;
  }
  g_refresh = false;
  cursorMain_s* cursors = cursorMainGetWorkspace(gardenMain->scene.get());
  cursorInst_s* cursor = cursors != nullptr ? cursorMainGetDefaultCursor(cursors) : nullptr;
  if (ShowsLook(cursor) && cursor->marker != nullptr) {
    cursor_meSetAppearanceForTarget(cursor, nullptr);
  }
}

void cursorColoursAppearanceBegin() {
  g_picked[0] = '\0';
}

void cursorColoursAppearancePicked(const char* name) {
  std::snprintf(g_picked, sizeof(g_picked), "%s", name);
}

void cursorColoursAppearanceSet(cursorInst_s* cursor, const avatar::avatarInst_s* target, bool shown) {
  if (!shown || !ShowsLook(cursor) || cursor->marker == nullptr) {
    return;
  }
  const bool plain = cursor->tool == nullptr || kPlainAppearance == g_picked;
  const modding::avatars::TargetLook* const own = modding::avatars::LookOfTarget(cursor, target);
  const bool showsOwn = own != nullptr && (plain || own->over_tools);
  const std::optional<CursorLook> look = showsOwn ? own->look : plain ? CurrentLook() : std::nullopt;
  SetTargetLook(showsOwn ? look : std::nullopt);
  if (!look) {
    return;
  }
  for (uint32_t ring = 0; ring < kCursorColourRings; ++ring) {
    avatar::avatarInst_s* token = cursorMarkerGetWedge(cursor->marker, ring);
    if (token == nullptr) {
      continue;
    }
    entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(token);
    for (uint32_t wedge = 0; wedge < kCursorColourWedges; ++wedge) {
      ml::mlColour_s& colour = part->wedges[wedge].target.colour;
      const uint32_t top = look->top[ring][wedge];
      colour.r = static_cast<uint8_t>(top >> 24);
      colour.g = static_cast<uint8_t>(top >> 16);
      colour.b = static_cast<uint8_t>(top >> 8);
    }
  }
}

std::optional<std::array<uint32_t, kCursorColourWedges>> cursorColoursTokenBases(const avatar::avatarInst_s* token) {
  const entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(token);
  const cursorInst_s* cursor = part->player;
  if (!ShowsLook(cursor) || cursor->marker == nullptr) {
    return std::nullopt;
  }
  std::optional<CursorLook> look;
  {
    std::lock_guard lock(g_lookMutex);
    look = g_targetLook ? g_targetLook : g_look;
  }
  if (!look) {
    return std::nullopt;
  }
  const uint32_t ring = cursorMarkerGetWedge(cursor->marker, 1) == token ? 1u : 0u;
  return look->base[ring];
}

}  // namespace detip::native::cursor
