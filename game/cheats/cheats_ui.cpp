// cheats, native only: No Pip Popups, Ignore Alerts, Quiet Level Up (cheats.h, cheats_ui.h, docs/native_cheats.md;
// docs/re/alerts.md).
//
// No Pip Popups and Ignore Alerts end what they hide the way the game ends it once the player has read it, so whatever
// waits on it goes on: a pip's finished callbacks get its result as when the player pressed on through its text, and
// an alert counts as opened and viewed (uiGameAlertCheckOpened, uiGameAlertCheckViewed) and sends its viewed message.
// Only what merely tells the player something is hidden: a pip with a choice or a money reel in it, and the mail and
// mate alerts (a crate to take, a romance to launch), are left to show.

#include "game/cheats/cheats_ui.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/ds/ds_list_rest.h"
#include "game/game_event/game_event_send.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip.h"
#include "game/ui/ui_xui/ui_xui_system_pending.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

// ---------------------------------------------------------------------------------------------------------------------
// No Pip Popups, and Ignore Alerts' character lines
// ---------------------------------------------------------------------------------------------------------------------
//
// The pip (Pip, scene 114: ui_xui_ingame_pip.cpp) is opened by uiGameShowPipEx and IngameAlert::_MeShowPip. Its OnInit
// takes its finished callbacks and starts loading its item queue; once the queue is in (_MeDoPostInputQueueLoadedStuff,
// inside OnInit when it already was, else in OnTick) its OnTick shows the items one by one: a movie, a text, a choice,
// a cutscene in a remote camera or a money reel, until the end. The player pressing on past the last item closes it,
// and as it hides (or is destroyed) its callbacks get its result: 0 and -1 after only texts, the button or the amount
// after a choice or a reel. OnOpenShow plays the alert sound and pauses the garden's sounds, which only OnClosing gives
// back.
//
// The popups are the pips the game opens by itself: the lines of the character table (a character or the player's
// level speaking at once) and the pinata scripts'. Pips the player asks for (an alert opened from the bar, the player
// log, the star menu, the photo screens) still show. A popup whose queue only tells is due once its queue is in: it is
// hidden, gets no OnOpenShow and no OnTick, and at the end of the ui's tick its callbacks are called and it is
// destroyed, as a pip that ends on a cutscene is (Pip::_MeFinished). One whose queue came in after it had opened closes the normal
// way, out of sight and without its closing sound, so the garden's sounds come back. Ignore Alerts does the same to the
// character lines.

enum class Phase { kShowing, kDue, kClosing };

// A pip a popup source opened, from its OnInit to its OnDestroy.
struct Popup {
  bool characterLine = false;  // a line of the character table, which Ignore Alerts hides too
  bool opened = false;         // its OnOpenShow ran: the garden's sounds wait for its OnClosing
  Phase phase = Phase::kShowing;
};

// While a popup source opens its pip.
int gCharacterLines = 0;
int gScriptPips = 0;

// The popups, by their pip.
std::unordered_map<ui::uiXuiPip_s*, Popup> gPopups;

bool Hidden(const Popup& popup) {
  return cheatsOn(Cheat::kNoPipPopups) || (popup.characterLine && cheatsOn(Cheat::kIgnoreAlerts));
}

Popup* PopupOf(ui::uiXuiPip_s* pip) {
  const auto found = gPopups.find(pip);
  return found != gPopups.end() ? &found->second : nullptr;
}

// Whether every item of the pip's queue still to show only tells (a movie, a text or a cutscene) up to its end; the
// first text's loc text name, for the log.
bool OnlyTells(const ui::uiXuiPip_s* pip, std::string_view* firstText) {
  const ui::uiXuiDsPip_s* queue = pip->queue;
  if (queue == nullptr || queue->data == nullptr) {
    return false;
  }
  const std::vector<ui::uiPipItem_s>& items = queue->data->items;
  for (size_t i = queue->next; i < items.size(); ++i) {
    switch (items[i].type) {
      case ui::kPipItemEnd:
        return true;
      case ui::kPipItemText:
        if (firstText->empty()) {
          *firstText = items[i].text.loc;
        }
        break;
      case ui::kPipItemMovie:
      case ui::kPipItemCutscene:
        break;
      default:
        return false;
    }
  }
  return false;
}

// The popups that came due, ended as the game ends a pip the player has read.
void EndDuePopups() {
  std::vector<ui::uiXuiPip_s*> due;
  for (const auto& [pip, popup] : gPopups) {
    if (popup.phase == Phase::kDue) {
      due.push_back(pip);
    }
  }
  // A pip's callbacks may open or close pips, so each is looked up again.
  for (ui::uiXuiPip_s* pip : due) {
    Popup* popup = PopupOf(pip);
    if (popup == nullptr || popup->phase != Phase::kDue) {
      continue;
    }
    popup->phase = Phase::kClosing;
    if (popup->opened) {
      ui::XuiClass_Scene__Close(&pip->scene.scene);
      continue;
    }
    ui::Pip___MeCallFinishedCallbacks(pip);
    popup = PopupOf(pip);
    if (popup != nullptr && popup->phase == Phase::kClosing) {
      pip->scene.scene.vtable->closeImmediately(&pip->scene.scene, 0);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Ignore Alerts, and No Pip Popups' automatic alerts
// ---------------------------------------------------------------------------------------------------------------------
//
// An alert (IngameAlert, scenes 129 to 135: ui_xui_ingame_alert.cpp) comes to the alerts bar through
// IngameAlertsBar::AddAlert, which makes it, keeps its saveable part for the player log and, with room on the bar,
// opens it there: its subject line runs along the bar (_MeAddSubjectLineText). An automatic one (a species seen for
// the first time, some character lines) waits hidden until the bar's tick switches to it (SwitchToAutomaticAlert),
// which brings the bar up and runs its action: the first sighting's intro in a remote camera, a character's pip or its
// target. Opened, an alert shows its pip or remote camera; once that has had its say it counts as viewed, sends
// message 658 (supportPinataMsg_Send_AlertViewed) and leaves the bar.
//
// Ignore Alerts ends every alert that only tells as AddAlert makes it, before its subject line runs: the first sighting
// (129), the fight (130), the award (131), the character (134) and the new resident (135). No Pip Popups ends those of
// them that would switch to themselves, as the switch comes, so the rest still wait on the bar. The mail (132, a letter
// or a crate to take) and the mate alert (133, a romance to launch) are left alone. An alert already on the bar when
// the cheat is turned on stays until it is opened or goes.

constexpr int32_t kSceneFirstSighting = 129;
constexpr int32_t kSceneFight = 130;
constexpr int32_t kSceneAward = 131;
constexpr int32_t kSceneCharacter = 134;
constexpr int32_t kSceneNewResident = 135;

// The alerts AddAlert is making that Ignore Alerts ends.
std::vector<const ui::IngameAlert_s*> gIgnoring;

// Whether the alerts of a scene only tell.
bool OnlyTellsScene(int32_t scene) {
  return scene == kSceneFirstSighting || scene == kSceneFight || scene == kSceneAward || scene == kSceneCharacter || scene == kSceneNewResident;
}

// The alert read and gone: opened and viewed, its viewed message sent as when its pip or camera has had its say, and
// off the bar unseen.
void EndAlert(ui::IngameAlert_s* alert) {
  ui::uiXuiSystem_s* system = alert->base.scene.system;
  const uint32_t id = alert->base.scene.id;
  ui::XuiElementSetShow(alert->base.scene.handle, 0);
  alert->leftBar = 1;
  if (alert->viewed == 0) {
    alert->viewed = 1;
    support::supportPinataMsg_Send_AlertViewed(id);
  }
  // Something told it was viewed may have taken it off the bar already.
  if (ui::uiXuiHandleManagerGetObj(system->handleManager, id) != 0) {
    ui::IngameAlert___MeRemoveFromAlertsBar(alert);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Quiet Level Up
// ---------------------------------------------------------------------------------------------------------------------
//
// The experience bar (ExperienceBar: ui_xui_ingame_experiencebar.cpp) is the one that levels the player up. New points
// (_MeUpdatePoints with reset 0, from the points event) only queue wedges to fill; its tick fills them one by one,
// flashes them, and when all twelve are full flashes the bar with a sound and levels up (_MeSetSubstate 5): the level
// set, the level change event and the player's level line sent (gameEventSendPlayerLevelChange) and the level stat
// (9343) set. With reset 1 (a garden loading) the bar is set at once: the level from the points, the beads and wedges
// at their end frames, no event.
//
// With the cheat on, new points set the bar as a reset does, and each level they brought is told as _MeSetSubstate 5
// tells it. The level's line still comes: it is a character line, which the other two cheats hide.

constexpr uint32_t kStatLevel = 9343;
constexpr uint32_t kCoupleLevel = 9999;   // the just for fun player's level, as the bar counts it
constexpr uint32_t kCoupleCategory = 9;   // the top category, past the points table

// The level of a player as the bar counts it.
uint32_t BarLevel(const player::playerInst_s* player) {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  const bool couple = players->justForFunFlag != 0 && players->tutorialPlayer.get() == player;
  return couple ? kCoupleLevel : player->level;
}

// The category of a level from the points table.
uint32_t LevelCategory(uint32_t level) {
  return static_cast<int32_t>(level) < player::kPlayerTableLevels ? (*player::playerLevelGetPointsTable())->levels[level].category : kCoupleCategory;
}

// The player's level before the points the cheat sets the bar for.
std::optional<uint32_t> gLevelBefore;
bool gQuietLogged = false;

}  // namespace

PipPopup::PipPopup(PipPopupSource source) : source_(source) {
  ++(source_ == PipPopupSource::kCharacterLine ? gCharacterLines : gScriptPips);
}

PipPopup::~PipPopup() {
  --(source_ == PipPopupSource::kCharacterLine ? gCharacterLines : gScriptPips);
}

void cheatsPipInit(ui::uiXuiPip_s* pip) {
  if (gCharacterLines > 0 || gScriptPips > 0) {
    gPopups[pip] = Popup{.characterLine = gCharacterLines > 0};
  }
}

void cheatsPipDestroy(ui::uiXuiPip_s* pip) {
  gPopups.erase(pip);
}

void cheatsPipQueueLoaded(ui::uiXuiPip_s* pip) {
  Popup* popup = PopupOf(pip);
  if (popup == nullptr || popup->phase != Phase::kShowing || !Hidden(*popup)) {
    return;
  }
  std::string_view text;
  if (!OnlyTells(pip, &text)) {
    return;
  }
  popup->phase = Phase::kDue;
  ui::XuiElementSetShow(pip->scene.scene.handle, 0);
  const bool byAlerts = !cheatsOn(Cheat::kNoPipPopups);
  platform::LogInfo("cheats: {} hid a pip popup ({}, first text {})", byAlerts ? "Ignore Alerts" : "No Pip Popups", popup->characterLine ? "a character line" : "a script's", text.empty() ? "none" : text);
}

bool cheatsPipOpenShow(ui::uiXuiPip_s* pip) {
  Popup* popup = PopupOf(pip);
  if (popup == nullptr) {
    return true;
  }
  if (popup->phase != Phase::kShowing) {
    return false;
  }
  popup->opened = true;
  return true;
}

bool cheatsPipEnding(ui::uiXuiPip_s* pip) {
  const Popup* popup = PopupOf(pip);
  return popup != nullptr && popup->phase != Phase::kShowing;
}

bool cheatsAlertIgnoring(const ui::IngameAlert_s* alert, int32_t sceneId) {
  if (alert == nullptr || !cheatsOn(Cheat::kIgnoreAlerts) || !OnlyTellsScene(sceneId)) {
    return false;
  }
  gIgnoring.push_back(alert);
  return true;
}

void cheatsAlertIgnored(ui::IngameAlert_s* alert) {
  std::erase(gIgnoring, alert);
  platform::LogInfo("cheats: Ignore Alerts ended an alert of scene {} as it came", alert->base.scene.sceneId);
  EndAlert(alert);
}

bool cheatsAlertSubjectHeld(const ui::IngameAlert_s* alert) {
  return std::find(gIgnoring.begin(), gIgnoring.end(), alert) != gIgnoring.end();
}

bool cheatsAlertSwitchEnded(ui::IngameAlertsBar_s* bar, uint32_t id) {
  if (!cheatsOn(Cheat::kNoPipPopups)) {
    return false;
  }
  ui::IngameAlert_s* alert = ui::IngameAlertsBar___MeGetAlert(bar, id);
  if (alert == nullptr || !OnlyTellsScene(alert->base.scene.sceneId)) {
    return false;
  }
  platform::LogInfo("cheats: No Pip Popups ended an automatic alert of scene {} instead of switching to it", alert->base.scene.sceneId);
  EndAlert(alert);
  return true;
}

bool cheatsQuietLevelUp(uint32_t points, uint32_t reset) {
  if (!cheatsOn(Cheat::kQuietLevelUp) || reset != 0 || points == 0) {
    return false;
  }
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return false;
  }
  const uint32_t before = BarLevel(player);
  // A reset sets the level from the points; one that would take a level away is left to the game.
  if (before >= kCoupleLevel || player::playerLevelGetFromPoints(points) < before) {
    return false;
  }
  gLevelBefore = before;
  if (!gQuietLogged) {
    gQuietLogged = true;
    platform::LogInfo("cheats: Quiet Level Up sets the experience bar at once for {} points (level {})", points, before);
  }
  return true;
}

void cheatsQuietLevelUpTell() {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const std::optional<uint32_t> before = std::exchange(gLevelBefore, std::nullopt);
  if (player == nullptr || !before) {
    return;
  }
  const uint32_t after = BarLevel(player);
  for (uint32_t level = *before + 1; level <= after; ++level) {
    game::gameEventSendPlayerLevelChange(level, player, LevelCategory(level) != LevelCategory(level - 1) ? 1u : 0u, 1);
    support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatLevel, level);
    platform::LogInfo("cheats: Quiet Level Up set the experience bar at once: level {}", level);
  }
}

void cheatsUiTick() {
  EndDuePopups();
}

void cheatsUiGardenTick(garden::gardenMain_s*) {}

}  // namespace detip::native::cheats
