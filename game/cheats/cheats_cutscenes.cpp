// cheats, native only: No Cutscenes, No Title Screen Movie (cheats.h, cheats_cutscenes.h, docs/native_cheats.md).
//
// No Cutscenes ends the game's cutscenes as they start, through the end each one's owner runs when it plays out, so
// whatever waits on that end goes on as if it had been watched (docs/re/cutscenes.md 6.6). A cutscene instance
// (cutsceneInstCreate) never ends by itself: its owner ticks it (cutsceneInstTick, which says when its time reached
// its length) and ends it. With its time put at its length, the next tick places the camera and the actors where the
// cutscene leaves them, runs none of its events and tells the owner it is over. Two owners play the story's cutscenes:
//
//   * A pinata script (the story's scenes). pinatascriptCallback_Cutscene_Play makes the cutscene on the script's
//     camera; pinatascriptInstTick ticks it before the script's next task and, at its end, calls meCleanUpCutscene
//     (the camera given back, set up for the garden when the script asked), after which Cutscene_CheckIsComplete lets
//     the script go on. The cheat runs that end inside Play itself, before anything is drawn, and Play leaves out its
//     one shot cue.
//   * The cutscene remote camera (IngameRemoteCameraCutscene, the views uiGameShowCutsceneRemoteCamera opens from a
//     script, a pip, an alert). Its OnInit takes its sound cue; each update ticks the cutscene and, at its end, closes
//     the view, which calls the opener back. The cheat ends it on its first update and the view takes no cue. A
//     cutscene the journal plays again for the player (its species page, the player log) is the player's choice and
//     plays.
//
// A cutscene already playing when the cheat is turned on ends on its next tick the same way. The cutscenes of the house
// interiors, the romance dance, the competitions, a pinata's trick and the new game's intro are the game's own to play.
//
// No Title Screen Movie: the title screen counts its idle time down each tick and, at zero, opens the attract sequence
// (Xui scene 140, which plays one of the attract movies); an idle time of -1 is not counted (TitleScreen::OnTick,
// docs/re/cutscenes.md 3.3). The cheat holds the idle time at -1 before each tick. Turned off, the next key press or
// the title screen's next showing starts the count again from the game's own time (TitleScreen::SetMode).

#include "game/cheats/cheats_cutscenes.h"

#include <unordered_set>

#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_types.h"
#include "game/pinatascript/pinatascript_inst.h"
#include "game/pinatascript/pinatascript_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_types.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

// While a replay opens its view.
int gReplaying = 0;

// The cutscene remote cameras a replay opened. A view's OnInit adds it or takes it out, so an address a replay's view
// once had is told apart again when another view comes there.
std::unordered_set<const ui::uiIngameRemoteCameraCutscene_s*> gReplayViews;

bool gAttractLogged = false;

// The cutscene at its end: its next tick is its last. Whether it was still playing.
bool ToEnd(cutscene::cutsceneStackNode_s* cutscene) {
  const bool playing = cutscene->localTimer < cutscene->duration;
  cutscene->localTimer = cutscene->duration;
  return playing;
}

}  // namespace

CutsceneReplay::CutsceneReplay() {
  ++gReplaying;
}

CutsceneReplay::~CutsceneReplay() {
  --gReplaying;
}

bool cheatsNoAttractMovie() {
  if (!cheatsOn(Cheat::kNoAttractMovie)) {
    return false;
  }
  if (!gAttractLogged) {
    gAttractLogged = true;
    platform::LogInfo("cheats: No Title Screen Movie holds the title screen's idle time, so the attract movie never starts");
  }
  return true;
}

bool cheatsScriptCutscenePlayed(pinatascript::pinatascriptInst_s* inst) {
  if (!cheatsOn(Cheat::kNoCutscenes)) {
    return false;
  }
  cutscene::cutsceneStackNode_s* cutscene = inst->cutscene;
  if (cutscene == nullptr) {
    return true;
  }
  // pinatascriptInstTick's own end of the cutscene, at once: a tick of no time at its end, then the clean up.
  ToEnd(cutscene);
  if (cutscene::cutsceneInstTick(cutscene, &inst->camera, 0.0f) != 0) {
    pinatascript::meCleanUpCutscene(inst, inst->cutsceneSetupCam);
  }
  platform::LogInfo("cheats: No Cutscenes ended a script's cutscene as it started");
  return true;
}

void cheatsScriptCutsceneTick(pinatascript::pinatascriptInst_s* inst) {
  if (!cheatsOn(Cheat::kNoCutscenes) || inst->cutscene == nullptr) {
    return;
  }
  if (ToEnd(inst->cutscene)) {
    platform::LogInfo("cheats: No Cutscenes ended a script's cutscene that was playing");
  }
}

bool cheatsCutsceneViewInit(const ui::uiIngameRemoteCameraCutscene_s* view) {
  if (gReplaying != 0) {
    gReplayViews.insert(view);
    return false;
  }
  gReplayViews.erase(view);
  return cheatsOn(Cheat::kNoCutscenes);
}

void cheatsCutsceneViewTick(ui::uiIngameRemoteCameraCutscene_s* view) {
  if (!cheatsOn(Cheat::kNoCutscenes) || view->inst == nullptr || gReplayViews.contains(view)) {
    return;
  }
  if (ToEnd(view->inst)) {
    platform::LogInfo("cheats: No Cutscenes ended a cutscene remote camera on its first update");
  }
}

void cheatsCutscenesGardenTick(garden::gardenMain_s*) {}

}  // namespace detip::native::cheats
