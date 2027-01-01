#pragma once

// replay, native only: every run of the native program records itself so it can be played back exactly, frame for
// frame (docs/native_replay.md). A recording keeps, per frame of the main loop, what the game reads that could differ
// from one run to the next: the input as the game reads it, the frame's length, the window's size, and the events of
// the program's own screens. Everything else the game does follows from those, as long as the run is deterministic:
//
// * The game's clock is virtual (platform_time.h, GameNow): it holds still during the boot and a frame, and moves on
//   by the recorded length at each frame's start, so the performance counter, the tick count, the wall clock and every
//   seed taken from them read the same on every run.
// * Input reaches the game only at a frame's start (platform.h, PumpKind): a loading screen's pump in the middle of a
//   frame keeps the window going but leaves the frame's input as it is.
// * The file and imap threads work in turns the game's thread gives them (replay_lockstep.h).
// * The game's random bytes (XNetRandom) come from a seed the recording keeps.
//
// A fingerprint of the game's state (replay_fingerprint.h) is kept for every frame; a replay checks its own against
// them and reports the first frame that differs. Every few minutes a checkpoint keeps the game's own save of the garden
// and the player and a thumbnail. A crash flushes the recording first (platform_crash.h); the next start offers to go on
// from a checkpoint (replay_screen.h).
//
// The game's thread only, unless a function says otherwise.

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace detip::native::replay {

// What the command line asks of recording and replaying (app/main.cpp).
struct replayOptions_s {
  // --record on|off: whether this run records. By default a normal run records and a run driven by an --input script
  // does not.
  enum class Record : uint8_t { kDefault, kOn, kOff };
  Record record = Record::kDefault;
  bool scripted = false;  // an --input script drives the run
  // --replay <playthrough>[/<segment>][@<checkpoint or frame>]: play a recording back.
  std::string replay;
  int64_t stopFrame = -1;  // --replay-stop <frame>: the last frame played
  std::string trace;       // --replay-trace <file>: every frame's fingerprints written out (the layout comparison's)
  int64_t dumpFrame = -1;  // --replay-dump <frame>: every object's state at the end of that frame, beside the trace
  // --replay-compare <segment>: the segment replayed twice, plainly and with --pointer-debug <layout>, compared.
  std::string compare;
  // --replay-layout <pointer debug options>: by default the blocks laid out high with the stubs' pointers reported
  // rather than trapped, so the known missing functions do not end the run before the layout can show anything.
  std::string compareLayout = "stubs=report,high";
  double checkpointMinutes = 5.0;     // --checkpoint-minutes <minutes>: between two checkpoints of a recording
  // --replay-continue <playthrough>/<segment>/<checkpoint>: given by the continuation screen to the program it starts
  // again on the restored saves; this run records the segment that goes on from the checkpoint.
  std::string continuation;
  // The command line's test options that change what the game does (game/debug/debug_options.h), with their values: a
  // recording keeps them and a replay of it sets them again. app/main.cpp sets them itself only when the run is not a
  // replay; a replay sets the recording's, or for a recording made before 2026-12-20 that kept only --spawn-pinata,
  // these.
  std::vector<std::pair<std::string, std::string>> gameOptions;
  // The command line as given, for the runs a replay of a playthrough or a comparison starts of itself.
  std::vector<std::string> arguments;
};

// After the platform and the PC settings are up and before the game starts: the store found, then a recording begun,
// or a replay set up (its saves unpacked into a folder of its own and the save root moved there, the settings it was
// recorded with put in place). A replay of more than one segment, and a comparison, run copies of the program one
// after another and end here: the exit code to end with then, else -1 to go on into the game.
int32_t replayStart(const replayOptions_s& options);
// The mods this run plays with that can change what the game does, with their identity (game/modding/modding.h): empty for
// none. A recording keeps them. A replay of a recording made with others cannot follow it, so it names what differs and ends
// the program with kExitOtherMods. Once, after replayStart and before the game's main.
struct replayMods_s {
  struct Mod {
    std::string folder;
    std::string version;
    std::string hash;
  };
  std::string identity;
  std::vector<Mod> mods;  // in load order
};
inline constexpr int kExitOtherMods = 8;
void replaySetMods(const replayMods_s& mods);
// The program's end: a recording closed (its last frames and its end written), a replay's outcome logged. The exit code
// a replay ends with (6 when its fingerprints differed from the recording's), else 0.
int32_t replayShutdown();

// Whether this run records or replays, and whether its frames have started (the main loop's first frame). Any thread.
bool replayRecording();
bool replayPlaying();
bool replayFramesStarted();
// The frame being run: 0 for the main loop's first, counted from there.
uint64_t replayFrame();

// The window's size the game's frame follows, in pixels.
struct replayWindowSize_s {
  uint32_t width = 0;
  uint32_t height = 0;
};

// The render device's frame pump, after the platform took the events (game/render/render_device.cpp): the frame's
// input, length and window size recorded, or the recorded ones put in place (`size` then the recorded size, which the
// frame follows).
void replayFramePump(replayWindowSize_s& size);
// The main loop's frame done (game/anim/anim_table_ida.cpp): its fingerprint kept or checked, a checkpoint when one is
// due, and the replay's end.
void replayFrameEnd();

// A change the PC settings screen made (game/settings): a setting of the settings file, or one of the game's own
// options by its label. A recording keeps it among the frame's events and a replay makes it again at the end of the same
// frame, as the screen itself does not run in a replay.
void replayNoteSetting(std::string_view name, std::string_view value);
void replayNoteGameOption(std::string_view label, double value);

// The PC settings screen opening or closing (game/settings/settings_screen.cpp). A recording keeps it among the frame's
// events, and a replay opens or closes the screen at the end of the same frame, so what the game does once it closes
// (the pause ring closing itself) happens at the same frame. The screen of a replay never acts on the input itself: it
// reads the keyboard through ImGui, which a replay does not feed.
void replayNoteSettingsScreen(bool open);
// Whether the recording being played kept the screen's opening and closing (made since 2026-12-20); else the replay's
// screen closes on the recorded keys that closed it.
bool replaySettingsScreenNoted();

// What the photo gallery's threads found in the pictures folder, told to the game at the end of this frame
// (game/photos/photo_gallery.h). A recording keeps it among the frame's events, and a replay tells it from there.
void replayNotePhotos(std::string_view event);
// Whether the recording being played keeps them (made since 2027-01-01).
bool replayPhotosNoted();

// A test option a route's option step set (app/main.cpp, game/debug/debug_options.h). A recording keeps it among the
// records of the frame it was set in, before its clock moves on, and a replay sets it again at the same point of that
// frame, as the route itself does not run in a replay. Main thread, before replayFramePump.
void replayNoteTestOption(std::string_view name, std::string_view value);

// Once a frame inside the ImGui frame, after the PC settings screen's (game/render/render_hud.cpp): the continuation
// screen a run offers when the playthrough's last run crashed (replay_screen.cpp) takes the pads and is drawn while it is
// open; going on from a checkpoint ends this run and starts the program again on the checkpoint's saves.
void replayScreenFrame();

// The program's own Checkpoints leaf on the front end's Garden Select ring (not part of the original game,
// docs/native_load_garden.md): whether the playthrough this run records into has a checkpoint to go on from; the
// continuation screen opened on all of them (every segment's, newest first), false when there are none; and whether
// that screen is open now. Going on from one puts its saves back and starts the program again, as after a crash.
bool replayCheckpointsAvailable();
bool replayCheckpointsOpen();
bool replayCheckpointsScreenOpen();

// The game's random bytes (XNetRandom) from the recording's seed: false when this run neither records nor replays (the
// caller then takes them from the system). Any thread.
bool replayRandomBytes(uint8_t* buffer, uint32_t size);

}  // namespace detip::native::replay
