#pragma once

// cheats, native only: what the game's code asks No Pip Popups, Ignore Alerts and Quiet Level Up (cheats_ui.cpp,
// docs/native_cheats.md). Each answers as the game's own rules do while its cheat is off.

#include <cstdint>

namespace detip::native::ui {

struct IngameAlert_s;
struct IngameAlertsBar_s;
struct uiXuiPip_s;

}  // namespace detip::native::ui

namespace detip::native::cheats {

// The places the game opens a pip by itself, the popups No Pip Popups hides: a line of the character table
// (gameEventSendCharacterFromTableEx, which Ignore Alerts hides too) and a pinata script's (pinatascriptCallback_UI_ShowPip).
enum class PipPopupSource : uint8_t {
  kCharacterLine,
  kScript,
};

// While one lives, a pip opened is a popup of its source.
class PipPopup {
 public:
  explicit PipPopup(PipPopupSource source);
  ~PipPopup();
  PipPopup(const PipPopup&) = delete;
  PipPopup& operator=(const PipPopup&) = delete;

 private:
  PipPopupSource source_;
};

// The pip's own points (ui_xui_ingame_pip.cpp). Pip::OnInit, first: a pip opened by a popup source is kept as a popup.
void cheatsPipInit(ui::uiXuiPip_s* pip);

// Pip::OnDestroy, first: the popup is gone.
void cheatsPipDestroy(ui::uiXuiPip_s* pip);

// Pip::_MeDoPostInputQueueLoadedStuff, last: a hidden popup whose items only tell is hidden now and ended at the end
// of the ui's tick (cheatsUiTick), as when the player has read it.
void cheatsPipQueueLoaded(ui::uiXuiPip_s* pip);

// Pip::OnOpenShow, first: whether the pip opens (a popup being ended does not: no alert sound, no garden sounds paused).
bool cheatsPipOpenShow(ui::uiXuiPip_s* pip);

// Pip::OnTick and Pip::OnClosing: whether the pip is a popup being ended, which shows none of its items and closes
// without its sound.
bool cheatsPipEnding(ui::uiXuiPip_s* pip);

// uiSystemTick, last (the scenes ticked, nothing drawn yet; the front end's as well as a garden's): the popups that came
// due ended, their finished callbacks called and the pips destroyed or, once opened, closed.
void cheatsUiTick();

// IngameAlertsBar::AddAlert, once it made the alert and before it opens it: whether Ignore Alerts ends it (an alert that
// only tells), which keeps its subject line off (cheatsAlertSubjectHeld) until cheatsAlertIgnored ends it.
bool cheatsAlertIgnoring(const ui::IngameAlert_s* alert, int32_t sceneId);

// AddAlert, last, for an alert cheatsAlertIgnoring took: the alert ended as when it has been read.
void cheatsAlertIgnored(ui::IngameAlert_s* alert);

// IngameAlertsBar::_MeAddSubjectLineText, first: whether the alert's subject line is kept off.
bool cheatsAlertSubjectHeld(const ui::IngameAlert_s* alert);

// IngameAlertsBar::SwitchToAutomaticAlert, first: whether No Pip Popups ended the alert instead of switching to it.
bool cheatsAlertSwitchEnded(ui::IngameAlertsBar_s* bar, uint32_t id);

// Quiet Level Up, ExperienceBar::_MeUpdatePoints, first: whether the bar is set for new points at once, as a reset
// does. If so the bar is reset for them, then cheatsQuietLevelUpTell tells each level they brought.
bool cheatsQuietLevelUp(uint32_t points, uint32_t reset);

// After that reset: each level the points brought told as the bar's level up tells it (_MeSetSubstate 5).
void cheatsQuietLevelUpTell();

}  // namespace detip::native::cheats
