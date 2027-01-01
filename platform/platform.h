#pragma once

// The platform layer: the native program's only door to the operating system, built on SDL3. Game modules call these
// interfaces of our own, never SDL or the Windows SDK.
//
// | Part          | Headers                                       | Namespace        |
// |---------------|-----------------------------------------------|------------------|
// | Start, frame  | platform.h                                    | platform         |
// | Window        | platform_window.h                             | platform         |
// | Input         | platform_input.h, platform_input_bindings.h,  | platform::input  |
// |               | platform_input_script.h                       |                  |
// | Sound output  | platform_audio.h                              | platform::audio  |
// | Files, saves  | platform_files.h                              | platform         |
// | Threads       | platform_thread.h                             | platform         |
// | Time          | platform_time.h                               | platform         |
// | Logging       | platform_log.h                                | platform         |
// | Crash reports | platform_crash.h                              | platform         |
// | Online        | platform_online.h                             | platform::online |
// | Processes     | platform_process.h                            | platform         |
// | File dialogs  | platform_dialog.h                             | platform         |
//
// A frame of the main loop:
//
//   platform::Init({});
//   platform::Window window;
//   window.Create({.title = "DeTiP"});
//   while (platform::PumpEvents()) {
//     ... read input, step the game, draw, platform::audio::Update() ...
//   }
//   window.Destroy();
//   platform::Shutdown();

#include <cstdint>
#include <filesystem>

#include "platform/platform_audio.h"
#include "platform/platform_crash.h"
#include "platform/platform_dialog.h"
#include "platform/platform_files.h"
#include "platform/platform_input.h"
#include "platform/platform_input_bindings.h"
#include "platform/platform_input_script.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"
#include "platform/platform_process.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"
#include "platform/platform_window.h"

namespace detip::native::platform {

struct PlatformOptions {
  FileRootOptions files;
  audio::AudioOptions audio;
  bool openAudio = true;
  // The log file; empty for none. A relative path is in the player's folder (PlayerFolder).
  std::filesystem::path logFile = "detip_native.log";
  // The crash reports (platform_crash.h); with no report base given they go beside the log file.
  CrashOptions crash;
};

// Starts SDL's video, gamepad and audio parts, settles the file roots, opens the log file, installs the crash reports
// and opens the audio device. False (logged) when SDL itself cannot start; a missing audio device is only logged.
bool Init(const PlatformOptions& options);
void Shutdown();

// What a pump does with the input. A frame's pump (the main loop's, between two frames) takes the events and makes them
// the frame's input, which the game reads until the next frame's pump. A service pump (one in the middle of a frame,
// such as a loading screen's swap, in a recorded or replayed run) takes the events and keeps the window going but
// leaves the frame's input as it is: what came in waits for the next frame's pump, so the game sees input change only
// between frames (game/replay/replay.h).
enum class PumpKind : uint8_t { kFrame, kService };

// Once a frame, before anything reads input: takes every waiting event, brings the window and input state up to date
// and builds the pad states (a frame's pump; a service pump leaves the input for the next frame's). False once quitting
// has been asked for. Called from inside the window's live resize callback (a frame run while the system's size loop
// holds the pump, platform_window.h) it takes the events already queued and leaves the system's messages to that loop.
bool PumpEvents(PumpKind kind = PumpKind::kFrame);

// Ask the main loop to end (PumpEvents returns false from then on).
void RequestQuit();
bool QuitRequested();

// Whether this is a phone, a tablet or a console, which has no desktop: no windows, no other programs beside this one, and a copy
// of the game's disc comes into the player's folder from a computer. A build is for one or the other (DETIP_WITHOUT_DESKTOP).
constexpr bool IsWithoutDesktop() {
  return DETIP_WITHOUT_DESKTOP != 0;
}

// Runs the program's own main, which the program's `main` hands over at once: on iOS inside the app the system starts, elsewhere as
// it is. Gives its exit code.
int RunProgram(int argc, char** argv, int (*program)(int argc, char** argv));

// A function that sees every SDL_Event before the platform layer does (an ImGui backend). Returning true keeps the
// event from the game's input. Takes the event as a pointer to an SDL_Event.
using RawEventHook = bool (*)(const void* sdlEvent, void* user);
void SetRawEventHook(RawEventHook hook, void* user);

}  // namespace detip::native::platform
