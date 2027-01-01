#pragma once

// cheats, native only: what the game's code asks No Cutscenes and No Title Screen Movie (cheats_cutscenes.cpp,
// docs/native_cheats.md). Each answers as the game's own rules do while its cheat is off.

namespace detip::native::pinatascript {

struct pinatascriptInst_s;

}  // namespace detip::native::pinatascript

namespace detip::native::ui {

struct uiIngameRemoteCameraCutscene_s;

}  // namespace detip::native::ui

namespace detip::native::cheats {

// No Title Screen Movie, from TitleScreen::OnTick before it counts: whether the title screen's idle time is held at -1,
// which the scene does not count down, so it never opens the attract sequence.
bool cheatsNoAttractMovie();

// No Cutscenes, a pinata script's cutscene. From pinatascriptCallback_Cutscene_Play once it made the cutscene: whether
// the cheat ended it there and then (the script's own end of it run, as pinatascriptInstTick runs it), in which case
// Play leaves out its one shot cue.
bool cheatsScriptCutscenePlayed(pinatascript::pinatascriptInst_s* inst);

// From pinatascriptInstTick before it ticks the script's cutscene: one still playing (it began before the cheat was
// turned on) put at its end, so this tick is its last.
void cheatsScriptCutsceneTick(pinatascript::pinatascriptInst_s* inst);

// No Cutscenes, the cutscene remote camera. From IngameRemoteCameraCutscene::OnInit: whether the view leaves out its
// sound cue (the cheat on, and the view not a replay the player asked for).
bool cheatsCutsceneViewInit(const ui::uiIngameRemoteCameraCutscene_s* view);

// From IngameRemoteCameraCutscene::UpdateAutoCameraView before it ticks the cutscene: the cutscene put at its end, so
// this tick closes the view (a replay's plays).
void cheatsCutsceneViewTick(ui::uiIngameRemoteCameraCutscene_s* view);

// While one lives, a cutscene remote camera opened is a cutscene the player asked to see again (a species page of the
// journal, an entry of the player log), which No Cutscenes leaves to play.
class CutsceneReplay {
 public:
  CutsceneReplay();
  ~CutsceneReplay();
  CutsceneReplay(const CutsceneReplay&) = delete;
  CutsceneReplay& operator=(const CutsceneReplay&) = delete;
};

}  // namespace detip::native::cheats
