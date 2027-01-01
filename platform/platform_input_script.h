#pragma once

// Scripted input: a pad's controls pressed at given seconds of the run, for tests whose window is hidden and which
// nobody sits at (the program's --input option, app/main.cpp). The presses join the keyboard pad's slot, so the game
// sees them as it sees a player's.
//
// A script is text: presses separated by commas, semicolons or new lines, each
//
//   <second>:<control>[+<control>...][/<seconds held>]
//
// for example "20:start, 25:a, 27.5:dpad_down, 30:lstick_up+x/2". The controls are the binding names
// (platform_input_bindings.h), a press lasts 0.1 seconds when it does not say, and what follows a # on a line is a
// comment. The seconds count from InputScriptLoad, which the program calls as it starts, as the log's times do. A press
// is always held for at least one whole frame, however slow the frames are.
//
// The mouse moves too: mouse_x=<counts> and mouse_y=<counts> (right and down positive, the mouse's own counts as a
// captured mouse reports them) and wheel=<notches> (up positive) spread their amount evenly over the press's time, so
// "95:mouse_x=600/2" turns the garden camera by 600 counts' worth over two seconds, the same at any frame rate. They
// take the real mouse's way in (platform_input.h): a captured mouse's motion is the camera's, a free one's moves the
// pointer, which starts in the window's middle. mouse_left and mouse_right hold its buttons, which press the pad controls
// bound to them as the player's do.
//
// And keys: key_<name> holds a key of the keyboard, named as binding text names it (KeyFromName: "key_F11",
// "key_Escape"), for keys the program reads itself (F11 opens the PC settings). It is seen as KeyDown and KeyPressed
// are, and through the bindings as the pad's control a binding gives it; it never reaches ImGui.
//
// A route: a script that waits on what the game shows instead of on the clock, so a test reaches the same screens
// however slow the PC is (docs/native_routes.md). Its steps run one after another in the order written:
//
//   wait <sign>[:<what>][/<seconds at most>]     until the sign shows (by default for at most 180 seconds)
//   wait not <sign>[:<what>][/<seconds at most>] until it no longer shows
//     ... pressing <control>... every <seconds>  either wait giving that press at once and again every so often
//   always <sign>[:<what>] pressing <control>... every <seconds>
//                                                from here on, that press whenever the sign shows, whatever step the
//                                                route is on (A for a pip that pops up at any time); always off ends them
//   if <sign>[:<what>] goto <label>              on to the step after "label <label>" when the sign shows this frame
//                                                (a step the game may have done by itself), else on to the next step
//   label <name>                                 a place an if goes to; it does nothing
//   +<seconds>:<control>...                      a press that many seconds after the step before it was done
//   +<frames>f:<control>...                      a press that many frames after the step before it was done
//   <second>:<control>...                        a press at that second of the run, once the step before it was done
//   shot <name>                                  a screenshot of the next frame, <name>.png in the --screenshots folder
//   list                                         the log lists the signs the last frame showed, for writing routes
//   option --<name> <value>                      a test option given again from here on, its seconds counting from it
//                                                (the value runs to the end of its line or a semicolon, commas and all)
//   quit                                         the program quits, as when the window is closed
//   include <file>                               on a line of its own in a file: that file's steps (a path relative to
//                                                the including file's folder)
//
// The signs are what the UI and the game note while they make a frame (InputScriptNote): scene:<name> a scene whose
// file or id has <name> in it is drawn, text:<text> a text with <text> in it is drawn, focus:<name> the focused
// element's id or text has <name> in it, garden the garden is being played, keyboard the on-screen keyboard is open
// (platform_guide.h), and frames:<count> or seconds:<count> that
// many frames or seconds have passed. Names and texts match ignoring case, and a character beyond ASCII (noted as a
// question mark) matches any. A wait is done when its sign shows; a press when it goes down. A wait not met in its time
// logs what the frame showed instead and quits the run with kRouteFailedExitCode. A script without waits, relative
// presses or shots runs as above, its presses in order of time.

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "platform/platform_input.h"

namespace detip::native::platform::input {

// The exit code of a run whose route stopped because a wait was not met in its time.
inline constexpr int kRouteFailedExitCode = 8;

// What a route can wait on: the kinds of signs the UI and the game note.
enum class RouteSign : uint8_t {
  kScene,  // a scene drawn: its file and its id
  kText,   // a text drawn
  kFocus,  // the focused element: its id and its text
  kState,  // a state of the game or the program ("garden", "keyboard")
};

// Whether the run's script waits on signs: only then are they kept. The UI and the game ask before they note.
bool InputScriptWatching();

// Notes a sign of the frame being made (any thread). A wait looks at the signs of the last whole frame.
void InputScriptNote(RouteSign sign, std::string_view what);

// The screenshot a shot step asks for, by its name: set by the screenshots (game/render/render_screenshots.h) when the
// run takes them. A shot step without it logs that it takes none.
using ShotHook = void (*)(std::string_view name);
void InputScriptSetShotHook(ShotHook hook);

// What an option step gives: the program's test option of that name (app/main.cpp) set again from the value, as on the
// command line, its seconds counting from the step. False for an option it does not take or a value that does not read.
using OptionHook = bool (*)(std::string_view name, std::string_view value);
void InputScriptSetOptionHook(OptionHook hook);

// The run's exit code by its script: 0, or kRouteFailedExitCode once a wait was not met in its time.
int InputScriptExitCode();

// Takes the script a file holds, or the text itself when there is no such file. False (logged) when it does not read as
// above; nothing is pressed then.
bool InputScriptLoad(std::string_view fileOrText);

// Whether a script was read for this run. A scripted run reads no gamepad of the PC's, so a pad left connected (or a
// stick that drifts) cannot steer it: the same script gives the same run on any PC.
bool InputScriptLoaded();

// The mouse a script moves in a frame: its motion in counts, its wheel in notches and the buttons held.
struct ScriptedMouse {
  float deltaX = 0.0f;
  float deltaY = 0.0f;
  float wheelY = 0.0f;
  std::array<bool, kMouseButtonCount> buttons{};
};

// What the script holds down this frame (the pad's controls, and the keys in `keys`) and how far it moves the mouse,
// stepping it: called once a frame by the platform layer as it builds the pads, on the game's thread. A route's steps
// look at the signs noted since the call before.
PadState InputScriptTick(ScriptedMouse& mouse, std::vector<Key>& keys);

}  // namespace detip::native::platform::input
