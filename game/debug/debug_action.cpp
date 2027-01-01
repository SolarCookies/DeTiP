// debug action, native only (debug_action.h).

#include "game/debug/debug_action.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/number_text.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_access.h"
#include "game/cursor/cursor_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_net_pending.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/garden/garden.h"
#include "game/modding/variants/variant_traits.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu/ui_xui_ingame_buttonmenu_proxy.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// The tools by the names the option takes, in the order of their kinds (cursor_types.h).
constexpr std::array<std::string_view, cursor::kCursorToolTypes> kToolNames = {"cursor", "can", "spade", "packet", "fertiliser", "bag", "stick", "camera"};

// A tool opened at once, as the hot swap opens it, at its first level unless another is asked for.
constexpr uint32_t kOpenNow = 1;
constexpr int32_t kFirstLevel = 1;

// The first player's user, which a press of the first player's button menu passes as the action's flag.
constexpr uint32_t kFirstUser = 0;

// The class of the avatar that holds the garden's ground (the pinatabg, as game_live_session.cpp's kSurfaceKind).
constexpr int32_t kSurfaceAvatarKind = 23;

// The most action records kept alive at once (see Records).
constexpr size_t kRecordsKept = 64;

// One entry of a list: its second, what it does (a tool's kind or an action) and an optional level or tag (0 when not
// given), or for a place the point on the ground.
struct Entry {
  double second = 0.0;
  int32_t what = 0;
  int32_t extra = 0;
  float x = 0.0f;
  float z = 0.0f;
  bool missingLogged = false;
};

struct Schedule {
  std::vector<Entry> entries;  // still to do, in order of their seconds
  platform::Ticks start = 0;   // the game clock (platform_time.h) as the list was given
};

Schedule& Tools() {
  static Schedule schedule;
  return schedule;
}

Schedule& Actions() {
  static Schedule schedule;
  return schedule;
}

Schedule& Places() {
  static Schedule schedule;
  return schedule;
}

Schedule& Censuses() {
  static Schedule schedule;
  return schedule;
}

// The action records the presses send. A receiver may keep the record's address while its action runs (the button
// menu's records live in the avatar's own table), so each press gets a record of its own that outlives the press.
std::deque<support::supportPinataActionExec_s>& Records() {
  static std::deque<support::supportPinataActionExec_s> records;
  return records;
}

// A tool by its name or its kind's number; -1 when it is neither.
int32_t ReadTool(std::string_view text) {
  for (size_t kind = 0; kind < kToolNames.size(); ++kind) {
    if (text == kToolNames[kind]) {
      return static_cast<int32_t>(kind);
    }
  }
  int32_t kind = -1;
  const std::from_chars_result read = std::from_chars(text.data(), text.data() + text.size(), kind);
  if (read.ec != std::errc() || read.ptr != text.data() + text.size() || kind < 0 || kind >= cursor::kCursorToolTypes) {
    return -1;
  }
  return kind;
}

bool ReadInt(std::string_view text, int32_t& value) {
  const std::from_chars_result read = std::from_chars(text.data(), text.data() + text.size(), value);
  return !text.empty() && read.ec == std::errc() && read.ptr == text.data() + text.size();
}

bool ReadFloat(std::string_view text, float& value) {
  const std::from_chars_result read = NumberFromChars(text.data(), text.data() + text.size(), value);
  return !text.empty() && read.ec == std::errc() && read.ptr == text.data() + text.size();
}

bool ReadSecond(std::string_view text, double& second) {
  const std::from_chars_result read = NumberFromChars(text.data(), text.data() + text.size(), second);
  return !text.empty() && read.ec == std::errc() && read.ptr == text.data() + text.size() && second >= 0.0;
}

// A list of entries with commas between, each its fields with colons between; `field` reads one entry's second and
// later fields. False (and the schedule left empty) when one does not read.
template <typename ReadFields>
bool Configure(Schedule& schedule, std::string_view list, ReadFields field) {
  schedule = {};
  schedule.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    const std::string_view text = list.substr(at, end - at);
    std::vector<std::string_view> fields;
    for (size_t from = 0; from <= text.size();) {
      const size_t colon = std::min(text.find(':', from), text.size());
      fields.push_back(text.substr(from, colon - from));
      from = colon + 1;
    }
    Entry entry;
    if (!ReadSecond(fields[0], entry.second) || !field(fields, entry)) {
      schedule.entries.clear();
      return false;
    }
    schedule.entries.push_back(entry);
    at = end + 1;
  }
  std::stable_sort(schedule.entries.begin(), schedule.entries.end(), [](const Entry& a, const Entry& b) { return a.second < b.second; });
  return true;
}

// Whether the schedule's first entry is due: in a recorded or replayed run the seconds count from the virtual game
// clock's start, the main loop's first frame, as --cursor-to's do.
bool Due(const Schedule& schedule) {
  if (schedule.entries.empty()) {
    return false;
  }
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : schedule.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  return static_cast<double>(elapsed) >= schedule.entries.front().second * static_cast<double>(platform::kTicksPerSecond);
}

// The tool of an entry taken out by the cursor (logged). False when the scene has no cursor yet.
bool TakeTool(app::appScene_s* scene, const Entry& entry) {
  cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return false;
  }
  const int32_t level = entry.extra != 0 ? entry.extra : kFirstLevel;
  const uint32_t opened = cursor::cursorInstOpenToolEx(cursor, static_cast<uint32_t>(entry.what), static_cast<uint32_t>(level), kOpenNow, nullptr, 0);
  platform::LogInfo("debug: --tool {}: the cursor takes out the {} at level {} ({})", entry.second, kToolNames[static_cast<size_t>(entry.what)], level, opened != 0 ? "opened" : "refused");
  return true;
}

// The cursor put over a point of the ground (logged), its height left to its own tick, and one target tick run as if
// its stick had carried it there, as --cursor-to does (debug_cursor.cpp). False when the scene has no cursor yet.
bool PlaceCursor(app::appScene_s* scene, const Entry& entry) {
  cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return false;
  }
  const ml::mlVec was = cursor->position;
  const ml::mlRot_s rotation = cursor->rotation;
  const ml::mlVec position{entry.x, was.y, entry.z};
  cursor::cursorInstSetPosAndRot(cursor, &position, &rotation, 0u);
  if (cursor::cursorTarget_s* const targets = cursor->target; targets != nullptr && cursor->base.scene != nullptr) {
    const int32_t moved = cursor->moved;
    cursor->moved = 1;
    cursor::cursorTargetTick(targets);
    cursor->moved = moved;
  }
  platform::LogInfo("debug: --cursor-at {}: the cursor is put at ({:.1f}, {:.1f}) from ({:.1f}, {:.1f}, {:.1f})", entry.second, entry.x, entry.z, was.x, was.y, was.z);
  return true;
}

// The avatar an action of an entry goes to: the cursor's tool's, or with a tag the avatar of that tag nearest the
// cursor. Null when there is none yet.
avatar::avatarInst_s* ActionTarget(app::appScene_s* scene, cursor::cursorInst_s* cursor, const Entry& entry) {
  if (entry.extra == 0) {
    return cursor->tool != nullptr ? cursor->tool->avatar.get() : nullptr;
  }
  const int32_t tag = entry.extra;
  const scene::scenePinataSearchFlags_s anywhere{};
  return scene::meFindClose(scene, nullptr, &cursor->position, 0, scene::meMatchPinataTag, &tag, &anywhere, 0, 0.0f, nullptr, 1, nullptr, nullptr, nullptr);
}

// The button menu's slot holding an entry's action, as a press of that slot would send it: an avatar panel whose
// avatar is the entry's target (the cursor's tool, or the tag's avatar nearest the cursor) and a slot whose action is
// the entry's. The record is the slot's own (its hold kind and the words after the ability, from the avatar's juice
// action table), which a bare record with only the ability does not stand for. False when the menu shows no such slot.
struct SlotAction {
  support::supportPinataActionExec_s* action = nullptr;
  avatar::avatarInst_s* avatar = nullptr;
  uint32_t couch = 0;
};

// offered gets the actions the menu does show for the target, for the log.
bool FindSlotAction(avatar::avatarInst_s* target, const Entry& entry, SlotAction& out, std::string& offered) {
  const ui::XuiButtonMenuProxy_s* proxy = ui::uiGameGetButtonMenuProxy();
  ui::uiButtonMenu_s* const menu = proxy != nullptr ? ui::XuiButtonMenuProxyGetMenu(proxy) : nullptr;
  if (menu == nullptr) {
    return false;
  }
  for (uint32_t index = 0; index < ui::kButtonMenuPanels; ++index) {
    ui::uiButtonMenuPanel_s& panel = menu->panels[index];
    if (panel.kind != ui::kButtonMenuPanelAvatar || panel.avatar.get() != target) {
      continue;
    }
    for (const ui::uiButtonMenuSlot_s& slot : panel.slots) {
      support::supportPinataActionExec_s* const action = slot.button != nullptr ? ui::uiXuiButtonGetAction(slot.button.get()) : nullptr;
      if (action != nullptr && action->action == static_cast<uint32_t>(entry.what)) {
        out = {action, panel.avatar.get(), index};
        return true;
      }
      if (action != nullptr) {
        offered += std::format("{}{}", offered.empty() ? "" : ", ", action->action);
      }
    }
  }
  return false;
}

// The hold word a press of a slot passes with its execute: none for a plain press, held for an action that waits for
// the button to be held (kind 1), as ButtonMenu___MeHandleInput matches them.
uint32_t HoldOf(const support::supportPinataActionExec_s& action) {
  return action.unknown_04 == 1 ? 1u : 0u;
}

// The action of an entry pressed as a button menu slot is: prepared (294), then done (295), each answered by its
// avatar or else the acting player's cursor (logged). The slot's own record when the button menu shows the action for
// the target (FindSlotAction), else a bare record of the ability (logged as such). False when the scene has no cursor
// or target yet.
bool PressAction(app::appScene_s* scene, const Entry& entry) {
  cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return false;
  }
  avatar::avatarInst_s* const target = ActionTarget(scene, cursor, entry);
  if (target == nullptr) {
    return false;
  }
  SlotAction slot;
  std::string offered;
  const bool fromSlot = FindSlotAction(target, entry, slot, offered);
  if (!fromSlot) {
    std::deque<support::supportPinataActionExec_s>& records = Records();
    if (records.size() == kRecordsKept) {
      records.pop_front();
    }
    slot.action = &records.emplace_back();
    slot.action->action = static_cast<uint32_t>(entry.what);
    slot.avatar = target;
  }
  const uint32_t hold = HoldOf(*slot.action);
  const uint32_t prepared = support::supportPinataMsg_Send_ActionPreExecute(slot.avatar, slot.action, 0u, kFirstUser, slot.couch);
  const uint32_t done = support::meSendActionExecuteMessageWithTrigger(slot.avatar, slot.action, reinterpret_cast<avatar::avatarInst_s*>(static_cast<uintptr_t>(hold)), 0u, kFirstUser, slot.couch);
  const ml::mlVec& at = *cursor::cursorInstGetPos(cursor);
  const std::string record = fromSlot ? "the button menu slot's record" : std::format("a bare record (no slot of the button menu shows it, only: {})", offered.empty() ? "none" : offered);
  platform::LogInfo("debug: --action {}: action {} pressed on tag {} with the cursor at ({:.1f}, {:.1f}, {:.1f}), {} (prepared {}, done {})", entry.second, entry.what, target->_pinata.tag, at.x, at.y, at.z, record, prepared, done);
  return true;
}

// A name the game holds (UTF-16) for the log, its other characters as '?'.
std::string LogName(const char16_t* name) {
  std::string out;
  for (; name != nullptr && *name != 0; ++name) {
    out.push_back(*name < 0x80 ? static_cast<char>(*name) : '?');
  }
  return out;
}

// The garden's ground as shares of its area (diggablesurfaceInstGetCoverageStats, which a session's end of game stats send
// too): what a pour of grass, a dug hole or a pond changes, which no avatar count shows. Nothing when the scene's surface
// avatar is not the garden's ground.
void LogGround(app::appScene_s* scene, const Entry& entry) {
  avatar::avatarInst_s* const background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  if (background == nullptr || static_cast<int32_t>(background->objectInstance.defId) != kSurfaceAvatarKind) {
    return;
  }
  const diggablesurface::diggablesurfaceInst_s* const surface = avatar::avatarInstGetDiggableSurface(background);
  if (surface == nullptr) {
    return;
  }
  float share[8] = {};
  diggablesurface::diggablesurfaceInstGetCoverageStats(surface, &share[0], &share[1], &share[2], &share[3], &share[4], &share[5], &share[6], &share[7]);
  platform::LogInfo("debug: --census {}: ground long grass {:.4f}, grass {:.4f}, water {:.4f}, soil {:.4f}, hard soil {:.4f}, snow {:.4f}, sand {:.4f}, outside {:.4f}", entry.second, share[0], share[1], share[2], share[3], share[4], share[5], share[6], share[7]);
}

// What the player has: what a save has to bring back beside the garden's things.
void LogPlayer(const Entry& entry) {
  if (const player::playerInst_s* const player = player::playerMainGetPlayer(); player != nullptr) {
    platform::LogInfo("debug: --census {}: the player has {} coins, level {} and {} points", entry.second, player->credits, player->level, player->points);
  }
}

// How far a fruit is, in a word for the log: what a hit on its tree does to it depends on it.
std::string_view FruitState(avatar::avatarInst_s* fruit) {
  switch (entity::FruitOf(fruit)->mode) {
    case entity::kFruitModeGrow:
      return "growing";
    case entity::kFruitModeRipe:
      return "ripe";
    case entity::kFruitModeRest:
      return "resting";
    case entity::kFruitModeRot:
      return "rotting";
    case entity::kFruitModeFall:
    case entity::kFruitModeLand:
      return "falling";
    default:
      return "other";
  }
}

// What a census says of an avatar beyond its tag: a fruit's state, the hit points of one that has been hit, whether it is ill, and what a mod's variant is.
std::string CensusState(avatar::avatarInst_s* avatar, std::string_view tagName) {
  constexpr uint32_t kUnhurt = 60;
  constexpr int32_t kAnimalClass = 0;  // supportPinataTagClass_e
  constexpr float kWell = 0.5f;        // a pinata's health from here on
  const uint32_t hitPoints = entity::avatar_support::PinataAvatarOf(avatar)->impact.hitPoints;
  std::string state(tagName.starts_with("Fruit_") ? FruitState(avatar) : std::string_view());
  if (hitPoints < kUnhurt) {
    state += std::format("{}{} of {} hit points", state.empty() ? "" : " with ", hitPoints, kUnhurt);
  }
  if (tags::Info(avatar->_pinata.tag).tagClass == kAnimalClass && avatar::avatarInstGetJuice(avatar)->health < kWell) {
    state += state.empty() ? "ill" : ", ill";
  }
  if (const std::string variant = modding::variants::VariantNote(avatar); !variant.empty()) {
    state += (state.empty() ? "" : ", ") + variant;
  }
  return state;
}

// Every avatar in the scene's avatar list that is not removed, counted by tag, with the names the player gave them and
// how many are in which state.
void LogCensus(app::appScene_s* scene, const Entry& entry) {
  struct Count {
    uint32_t count = 0;
    std::string names;
    std::map<std::string, uint32_t> states;
  };
  std::map<int32_t, Count> counts;
  uint32_t total = 0;
  for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromAvatarListNode(node);
    if (avatar::avatarInstGetIsRemoved(avatar) != 0) {
      continue;
    }
    Count& count = counts[avatar->_pinata.tag];
    ++count.count;
    ++total;
    const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
    std::string state = juice != nullptr ? CensusState(avatar, support::supportPinataTagName(avatar->_pinata.tag)) : std::string();
    if (!state.empty()) {
      ++count.states[std::move(state)];
    }
    const char16_t* const given = juice != nullptr ? juice->userDefinedName.get() : nullptr;
    if (given != nullptr && given[0] != 0) {
      count.names += count.names.empty() ? "" : ", ";
      count.names += LogName(given);
    }
  }
  platform::LogInfo("debug: --census {}: {} avatars of {} tags", entry.second, total, counts.size());
  for (const auto& [tag, count] : counts) {
    std::string states;
    for (const auto& [state, number] : count.states) {
      states += std::format("{}{} {}", states.empty() ? " (" : ", ", number, state);
    }
    states += states.empty() ? "" : ")";
    platform::LogInfo("debug: --census {}: tag {} {} x {}{}{}{}", entry.second, tag, support::supportPinataTagName(tag), count.count, states, count.names.empty() ? "" : ": ", count.names);
  }
  LogGround(scene, entry);
  LogPlayer(entry);
}

}  // namespace

bool debugToolConfigure(std::string_view list) {
  return Configure(Tools(), list, [](const std::vector<std::string_view>& fields, Entry& entry) {
    if (fields.size() < 2 || fields.size() > 3) {
      return false;
    }
    entry.what = ReadTool(fields[1]);
    return entry.what >= 0 && (fields.size() == 2 || (ReadInt(fields[2], entry.extra) && entry.extra > 0));
  });
}

bool debugActionConfigure(std::string_view list) {
  return Configure(Actions(), list, [](const std::vector<std::string_view>& fields, Entry& entry) {
    if (fields.size() < 2 || fields.size() > 3) {
      return false;
    }
    return ReadInt(fields[1], entry.what) && entry.what >= 0 && (fields.size() == 2 || (ReadInt(fields[2], entry.extra) && entry.extra > 0));
  });
}

bool debugCursorAtConfigure(std::string_view list) {
  return Configure(Places(), list, [](const std::vector<std::string_view>& fields, Entry& entry) { return fields.size() == 3 && ReadFloat(fields[1], entry.x) && ReadFloat(fields[2], entry.z); });
}

bool debugCensusConfigure(std::string_view list) {
  return Configure(Censuses(), list, [](const std::vector<std::string_view>& fields, Entry&) { return fields.size() == 1; });
}

void debugActionTick(garden::gardenMain_s* gardenMain) {
  if (garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || scene->game == nullptr) {
    return;
  }
  for (Schedule& places = Places(); Due(places) && PlaceCursor(scene, places.entries.front());) {
    places.entries.erase(places.entries.begin());
  }
  for (Schedule& tools = Tools(); Due(tools) && TakeTool(scene, tools.entries.front());) {
    tools.entries.erase(tools.entries.begin());
  }
  for (Schedule& actions = Actions(); Due(actions);) {
    Entry& entry = actions.entries.front();
    if (!PressAction(scene, entry)) {
      if (!entry.missingLogged) {
        platform::LogInfo("debug: --action {}: no cursor, no tool or no avatar of tag {} yet; trying again each frame", entry.second, entry.extra);
        entry.missingLogged = true;
      }
      break;
    }
    actions.entries.erase(actions.entries.begin());
  }
  for (Schedule& censuses = Censuses(); Due(censuses);) {
    LogCensus(scene, censuses.entries.front());
    censuses.entries.erase(censuses.entries.begin());
  }
}

}  // namespace detip::native::debug
