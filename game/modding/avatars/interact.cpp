#include "game/modding/avatars/interact.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fabric/game_api.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/loc/loc_detip.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/cursor_colour.h"
#include "game/modding/avatars/game_objects.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_pending.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using cursor::cursorInst_s;
using fabric::content::AvatarValues;
using support::supportPinataActionExec_s;

// The buttons a prompt can be on, by the button menu's slots; tip.InteractButton's values are the same.
constexpr std::array<std::string_view, 4> kButtons = {"A", "B", "X", "Y"};
constexpr std::string_view kDefaultPrompt = "Use";

// The prompts' actions, the last of the game's spare ids (Spare7 to Spare10), which nothing of the game's sends or handles.
constexpr uint32_t kFirstAction = 216;

// The prompt of each button, none on one it doesn't use.
using Prompts = std::array<std::optional<std::string>, kButtons.size()>;

struct Interactable {
  uint64_t handle = 0;
  bool place = false;
  float radius = 0.0f;
  float ring = 0.0f;
  Prompts prompts;
};

// By the fabric's id of the avatar.
std::map<uint32_t, Interactable>& Interactables() {
  static auto* const interactables = new std::map<uint32_t, Interactable>();
  return *interactables;
}

// What the player's cursor is on. `held` once the stick moved the cursor while on it, which then returns there as it rests.
struct Hover {
  const cursorInst_s* cursor = nullptr;
  uint32_t avatar = 0;
  bool place = false;
  bool held = false;
};
Hover gHover;

struct Happening {
  const char* event;
  uint32_t avatar;
  std::optional<int64_t> button;
};
std::vector<Happening> gHappened;

// Each button's action, the prompt last put on the button with it, and the game's action it took the place of.
struct Slot {
  supportPinataActionExec_s action;
  std::string shown;
  supportPinataActionExec_s* replaced;
};
std::array<Slot, kButtons.size()>& Slots() {
  static auto* const slots = [] {
    auto* const made = new std::array<Slot, kButtons.size()>();
    for (uint32_t button = 0; button < made->size(); ++button) {
      (*made)[button].action = {.action = kFirstAction + button, .unknown_08 = 1};
    }
    return made;
  }();
  return *slots;
}

const Interactable* InteractableOf(uint32_t avatar) {
  const auto found = Interactables().find(avatar);
  return found != Interactables().end() ? &found->second : nullptr;
}

Slot* SlotOf(const supportPinataActionExec_s* action) {
  const auto found = std::ranges::find_if(Slots(), [action](const Slot& slot) { return &slot.action == action; });
  return found != Slots().end() ? &*found : nullptr;
}

// The game's own item the cursor targets, when it's an interactable avatar.
uint32_t TargetedItem(const avatarInst_s& target) {
  const uint64_t handle = HandleOf(target);
  const auto found = std::ranges::find_if(Interactables(), [handle](const auto& entry) { return !entry.second.place && entry.second.handle == handle; });
  return found != Interactables().end() ? found->first : 0;
}

// The nearest interactable place the cursor is on, on the ground.
uint32_t NearestPlace(const cursorInst_s& cursor) {
  uint32_t nearest = 0;
  float least = 0.0f;
  for (const auto& [id, each] : Interactables()) {
    const avatarInst_s* const object = each.place ? ObjectOfHandle(each.handle) : nullptr;
    if (object == nullptr || object->scene.get() != cursor.base.scene.get()) {
      continue;
    }
    const float distance = std::hypot(object->position.x - cursor.position.x, object->position.z - cursor.position.z);
    if (distance <= each.radius && (nearest == 0 || distance < least)) {
      nearest = id;
      least = distance;
    }
  }
  return nearest;
}

uint32_t AvatarUnder(const cursorInst_s& cursor) {
  if (cursor.marker == nullptr || cursor.busyCount != 0) {
    return 0;
  }
  if (const avatarInst_s* const target = cursor.target->info.avatar; target != nullptr) {
    return TargetedItem(*target);
  }
  return cursor::cursorMarkerGetPickedUp(cursor.marker) == nullptr ? NearestPlace(cursor) : 0;
}

void Leave() {
  if (gHover.avatar != 0) {
    gHappened.push_back({.event = "tip.avatar_hover_ended", .avatar = gHover.avatar});
  }
  gHover = {};
}

// Whether the prompts of what the cursor is on belong on the panel: it shows its item, or for a place whatever it shows.
bool PanelIsFor(const ui::uiButtonMenuPanel_s& panel, const Interactable& hovered) {
  return panel.kind == ui::kButtonMenuPanelAvatar && (hovered.place || (panel.avatar != nullptr && HandleOf(*panel.avatar) == hovered.handle));
}

bool GameShows(const ui::uiButtonMenuPanel_s& panel, const supportPinataActionExec_s* action) {
  return action != nullptr && action->action != 0 && panel.avatar != nullptr && ui::ButtonMenu___MeGetAvatarActionEnabled(panel.avatar, action->action, 0) != 0;
}

}  // namespace

void SetInteraction(uint32_t avatar, uint64_t handle, bool place, const AvatarValues& values) {
  if (!ValueOf<bool>(values, "interactable")) {
    Interactables().erase(avatar);
    return;
  }
  Interactable interactable{.handle = handle, .place = place, .radius = FloatOf(values, "interact_radius"), .ring = FloatOf(values, "interact_cursor_size")};
  if (interactable.ring <= 0.0f) {
    interactable.ring = interactable.radius;
  }
  for (size_t button = 0; button < kButtons.size(); ++button) {
    const std::string name = "interact_buttons." + std::string(kButtons[button]);
    if (values.contains(name)) {
      const std::string prompt = ValueOf<std::string>(values, name.c_str());
      interactable.prompts[button] = prompt.empty() ? std::string(kDefaultPrompt) : prompt;
    }
  }
  Interactables()[avatar] = std::move(interactable);
}

void TickCursor(cursorInst_s* cursor) {
  if (cursor->couch != 0 || !cursor::util::IsLocal(cursor)) {
    return;
  }
  const bool looks_changed = LooksChanged();
  if (Interactables().empty() && gHover.avatar == 0 && !looks_changed) {
    return;
  }
  const uint32_t now = AvatarUnder(*cursor);
  const Interactable* const on = InteractableOf(now);
  const bool changed = gHover.avatar != now || gHover.cursor != cursor;
  const bool was_place = gHover.place;
  if (changed) {
    Leave();
    gHover = {.cursor = cursor, .avatar = now, .place = on != nullptr && on->place};
    if (now != 0) {
      gHappened.push_back({.event = "tip.avatar_hover_started", .avatar = now});
    }
  }
  if (cursor->marker == nullptr) {
    return;
  }
  // The game puts its colours on as its own target changes, which a place isn't.
  if (looks_changed || (changed && (was_place || gHover.place))) {
    cursor::cursor_meSetAppearanceForTarget(cursor, cursor->target->info.avatar);
  }
  if (gHover.place) {
    cursor::cursorMarkerOpenRings(cursor->marker, on->ring, changed);
  } else if (changed && was_place) {
    cursor::cursorMarkerCloseRings(cursor->marker);
  }
}

uint64_t PlaceUnder(const cursorInst_s* cursor) {
  const Interactable* const on = gHover.place && gHover.cursor == cursor ? InteractableOf(gHover.avatar) : nullptr;
  return on != nullptr ? on->handle : 0;
}

void DrawToPlace(const cursorInst_s* cursor, bool moved, float* x, float* z) {
  const uint64_t handle = PlaceUnder(cursor);
  const avatarInst_s* const place = handle != 0 ? ObjectOfHandle(handle) : nullptr;
  if (place == nullptr) {
    return;
  }
  bool drawn = gHover.held;
  if (moved) {
    gHover.held = true;
    const float heading_x = *x - cursor->position.x;
    const float heading_z = *z - cursor->position.z;
    const float to_x = place->position.x - cursor->position.x;
    const float to_z = place->position.z - cursor->position.z;
    const float lengths = std::hypot(heading_x, heading_z) * std::hypot(to_x, to_z);
    drawn = lengths > 0.0f && std::acos(std::clamp((heading_x * to_x + heading_z * to_z) / lengths, -1.0f, 1.0f)) < cursor->snapAngle;
  }
  if (drawn) {
    *x = place->position.x;
    *z = place->position.z;
  }
}

void TickPrompts(ui::uiButtonMenu_s* menu) {
  const Interactable* const on = InteractableOf(gHover.avatar);
  static bool shown = false;  // a prompt is on a button of the menu's
  if (on == nullptr && !shown) {
    return;
  }
  ui::uiButtonMenuPanel_s* const panel = &menu->panels[0];
  const bool wanted = on != nullptr && PanelIsFor(*panel, *on);
  shown = false;
  for (uint32_t button = 0; button < kButtons.size(); ++button) {
    if (panel->slots[button].button == nullptr) {
      continue;
    }
    Slot& slot = Slots()[button];
    supportPinataActionExec_s* const action = ui::uiXuiButtonGetAction(panel->slots[button].button);
    const bool ours = action == &slot.action;
    const std::optional<std::string> prompt = wanted ? on->prompts[button] : std::nullopt;
    if (!prompt) {
      if (ours) {
        ui::ButtonMenu___MeUpdateAction(menu, panel, button, std::exchange(slot.replaced, nullptr));
      }
      continue;
    }
    if (!ours && GameShows(*panel, action)) {
      continue;
    }
    shown = true;
    if (ours && slot.shown == *prompt) {
      continue;
    }
    if (!ours) {
      slot.replaced = action;
    }
    slot.shown = *prompt;
    ui::ButtonMenu___MeUpdateAction(menu, panel, button, &slot.action);
  }
}

bool IsPrompt(const supportPinataActionExec_s* action) {
  return action != nullptr && IsPromptId(action->action);
}

bool IsPromptId(uint32_t action) {
  return action - kFirstAction < kButtons.size();
}

void PromptText(const supportPinataActionExec_s* action, char16_t* text, uint32_t size) {
  const Slot* const slot = SlotOf(action);
  if (size == 0) {
    return;
  }
  const std::u16string wide = slot != nullptr ? loc::locDetipUtf16(slot->shown) : std::u16string();
  const size_t length = std::min<size_t>(wide.size(), size - 1);
  std::copy_n(wide.begin(), length, text);
  text[length] = u'\0';
}

void PressPrompt(const supportPinataActionExec_s* action) {
  if (gHover.avatar != 0) {
    gHappened.push_back({.event = "tip.avatar_interacted", .avatar = gHover.avatar, .button = action->action - kFirstAction});
  }
}

void FireInteractions() {
  // What the cursor was on may be gone, or its world with it, without another tick of the cursor's.
  if (const Interactable* const on = InteractableOf(gHover.avatar); on != nullptr && ObjectOfHandle(on->handle) == nullptr) {
    Leave();
  }
  std::erase_if(Interactables(), [](const auto& entry) { return ObjectOfHandle(entry.second.handle) == nullptr; });
  for (const Happening& each : std::exchange(gHappened, {})) {
    if (each.button) {
      fabric::Event(each.event).Fire(static_cast<int64_t>(each.avatar), *each.button);
    } else {
      fabric::Event(each.event).Fire(static_cast<int64_t>(each.avatar));
    }
  }
}

}  // namespace detip::native::modding::avatars
