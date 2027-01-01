// DeTiP native: a self test of the game controllers through the platform layer (platform::PumpEvents, platform/
// platform_input.h, docs/detip_native.md), with virtual gamepads of SDL's in the place of real ones: a pad added and
// removed in play, its buttons and its stick each reach the game in the pump after they happen, and nothing is lost when
// a frame runs inside another pump, as it does in a live resize.
//
// The platform updates the controllers itself instead of leaving it to SDL's own pump (UpdateControllers in
// platform.cpp), which is what this guards.
//
// It prints every failed check and exits 1 when any failed, 77 (skipped) where SDL has no video or no virtual gamepads.

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_system.h>
#include <SDL3/SDL_video.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "platform/platform.h"
#include "platform/platform_input.h"
#include "platform/platform_input_guide_buttons.h"
#include "platform/platform_log.h"

namespace {

using namespace detip::native::platform;
namespace button = input::pad_button;

constexpr int kSkipped = 77;
constexpr int kPumpsTried = 10;

int failures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

// A gamepad of SDL's own, found again among the game's pads by its name: a real one may be connected as well. SDL tells
// virtual pads apart by the first letters of their names only.
class VirtualPad {
 public:
  explicit VirtualPad(std::string name) : name_(std::move(name)) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = name_.c_str();
    id_ = SDL_AttachVirtualJoystick(&desc);
    joystick_ = SDL_OpenJoystick(id_);
  }
  ~VirtualPad() { Remove(); }
  VirtualPad(const VirtualPad&) = delete;
  VirtualPad& operator=(const VirtualPad&) = delete;

  bool made() const { return joystick_ != nullptr; }
  void Press(SDL_GamepadButton which, bool down) { SDL_SetJoystickVirtualButton(joystick_, which, down); }
  void Move(SDL_GamepadAxis axis, int16_t value) { SDL_SetJoystickVirtualAxis(joystick_, axis, value); }
  void Remove() {
    if (joystick_) {
      SDL_CloseJoystick(joystick_);
      SDL_DetachVirtualJoystick(id_);
      joystick_ = nullptr;
    }
  }

  // As the game sees it.
  bool Connected() const { return Slot() < input::kPadCount; }
  bool Holds(uint16_t buttons) const { return (State().buttons & buttons) != 0; }
  input::PadState State() const {
    input::PadState state;
    if (Connected()) input::GetPadState(Slot(), state);
    return state;
  }

 private:
  uint32_t Slot() const {
    uint32_t user = 0;
    while (user < input::kPadCount && !(input::HasGamepad(user) && input::GamepadName(user) == name_)) ++user;
    return user;
  }

  std::string name_;
  SDL_JoystickID id_ = 0;
  SDL_Joystick* joystick_ = nullptr;
};

// Events of the program's own, counted out and in, and what to run when one with the code kRunInside is taken.
constexpr int kPlain = 0;
constexpr int kRunInside = 1;
int userEventsSent = 0;
int userEventsTaken = 0;
std::function<void()> insideEvent;

bool TakeUserEvent(const void* sdlEvent, void*) {
  const SDL_Event& event = *static_cast<const SDL_Event*>(sdlEvent);
  if (event.type != SDL_EVENT_USER) return false;
  ++userEventsTaken;
  if (event.user.code == kRunInside && insideEvent) insideEvent();
  return false;
}

void SendUserEvent(int code) {
  SDL_Event event{};
  event.type = SDL_EVENT_USER;
  event.user.code = code;
  if (SDL_PushEvent(&event)) ++userEventsSent;
}

// A frame's pump, and whether `there` holds after it: in the first pump after it happened, or it came late or not at all.
void CheckNextPump(const std::function<bool()>& there, const char* what) {
  PumpEvents();
  const bool first = there();
  Check(first, what);
  for (int pump = 2; !first && pump <= kPumpsTried; ++pump) {
    PumpEvents();
    if (there()) {
      std::printf("  it came in pump %d\n", pump);
      return;
    }
  }
}

void Buttons(VirtualPad& pad) {
  pad.Press(SDL_GAMEPAD_BUTTON_SOUTH, true);
  CheckNextPump([&] { return pad.Holds(button::kA); }, "a button pressed is held in the next pump");
  PumpEvents();
  Check(pad.Holds(button::kA), "it stays held");
  pad.Press(SDL_GAMEPAD_BUTTON_SOUTH, false);
  CheckNextPump([&] { return !pad.Holds(button::kA); }, "a button let go is up in the next pump");

  pad.Press(SDL_GAMEPAD_BUTTON_SOUTH, true);
  PumpEvents(PumpKind::kService);
  Check(!pad.Holds(button::kA), "a service pump leaves the frame's input as it is");
  CheckNextPump([&] { return pad.Holds(button::kA); }, "a press a service pump took is the next frame's");
  pad.Press(SDL_GAMEPAD_BUTTON_SOUTH, false);
  PumpEvents();
}

void Stick(VirtualPad& pad) {
  pad.Move(SDL_GAMEPAD_AXIS_LEFTX, 20000);
  CheckNextPump([&] { return pad.State().thumbLX == 20000; }, "the stick moved shows in the next pump");
  pad.Move(SDL_GAMEPAD_AXIS_LEFTX, 0);
  CheckNextPump([&] { return pad.State().thumbLX == 0; }, "the stick let go is back in the next pump");
}

// Start and Back kept for the guide (platform_input_guide_buttons.h): together the game never hears of them, whichever
// comes first; alone each reaches it after the wait, or for a frame when it was let go before that.
void GuideButtonPair() {
  constexpr Ticks kFrame = SecondsToTicks(1.0 / 60.0);
  constexpr uint16_t kStart = button::kStart;
  constexpr uint16_t kBack = button::kBack;
  constexpr uint16_t kA = button::kA;
  Ticks now = kFrame;
  input::GuideButtons pair;
  const auto frame = [&](uint16_t held) { return pair.Take(held, now += kFrame); };

  Check(frame(kStart) == 0 && frame(kStart | kBack) == 0 && frame(kBack) == 0 && frame(0) == 0, "Start then Back is the guide's");
  Check(frame(kBack | kA) == kA && frame(kStart | kBack | kA) == kA && frame(kA) == kA, "Back then Start is the guide's, another button the game's");
  Check(frame(kStart | kBack) == 0 && frame(0) == 0, "both in one frame are the guide's");
  Check(frame(kStart) == 0 && frame(0) == kStart && frame(0) == 0, "a tap of Start reaches the game for a frame");
  uint16_t seen = 0;
  for (int i = 0; i < 6; ++i) seen = frame(kStart);
  Check(seen == kStart, "Start held alone reaches the game");
  Check(frame(kStart | kBack) == 0 && frame(kStart) == 0 && frame(0) == 0 && frame(kStart) == 0, "Back pressed long after it opens the guide too");
  Check(frame(0) == kStart, "and the next press is the game's again");
}

void SecondPad(VirtualPad& first) {
  first.Press(SDL_GAMEPAD_BUTTON_SOUTH, true);
  PumpEvents();
  VirtualPad second("Second check pad");
  CheckNextPump([&] { return second.Connected(); }, "a pad added in play is there in the next pump");
  second.Press(SDL_GAMEPAD_BUTTON_START, true);
  CheckNextPump([&] { return second.Holds(button::kStart); }, "its button is held in the next pump");
  Check(first.Holds(button::kA) && !first.Holds(button::kStart), "the first pad keeps its own button only");
  second.Remove();
  CheckNextPump([&] { return !second.Connected(); }, "a pad removed in play is gone in the next pump");
  Check(first.Holds(button::kA), "the first pad still holds its button");
  first.Press(SDL_GAMEPAD_BUTTON_SOUTH, false);
  PumpEvents();
}

// Three frames run inside another pump, as the live resize's are: a button pressed and events sent meanwhile.
void FramesInside(VirtualPad& pad) {
  pad.Press(SDL_GAMEPAD_BUTTON_EAST, true);
  for (int frame = 0; frame < 3; ++frame) {
    SendUserEvent(kPlain);
    const int taken = userEventsTaken;
    PumpEvents(PumpKind::kService);
    PumpEvents();
    Check(userEventsTaken == taken + 1, "a frame inside a pump takes the events queued");
  }
}

// After the pump that had frames inside it: `Y` was pressed before it, `B` inside.
void AfterFramesInside(VirtualPad& pad) {
  Check(pad.Holds(button::kY), "a press from before a pump with frames inside it is held after it");
  if (!pad.Holds(button::kB)) PumpEvents();
  Check(pad.Holds(button::kB), "a press made inside it is held in the pump after it at the latest");
  pad.Press(SDL_GAMEPAD_BUTTON_NORTH, false);
  pad.Press(SDL_GAMEPAD_BUTTON_EAST, false);
  CheckNextPump([&] { return !pad.Holds(button::kY | button::kB); }, "both let go are up in the next pump");
}

void InsideAnEvent(VirtualPad& pad) {
  bool ran = false;
  insideEvent = [&] {
    ran = true;
    FramesInside(pad);
  };
  SendUserEvent(kRunInside);
  pad.Press(SDL_GAMEPAD_BUTTON_NORTH, true);
  PumpEvents();
  insideEvent = nullptr;
  Check(ran, "the event with the frames inside it was taken");
  AfterFramesInside(pad);
}

#if defined(_WIN32)

// A message to a window, handled while SDL reads the window's messages: where the system's size loop runs.
constexpr UINT kSizeLoopMessage = WM_APP + 7;
std::function<void()> insideSizeLoop;

bool SDLCALL TakeMessage(void*, MSG* message) {
  if (message->message == kSizeLoopMessage && insideSizeLoop) insideSizeLoop();
  return true;
}

void InsideTheSizeLoop(VirtualPad& pad) {
  SDL_Window* window = SDL_CreateWindow("pad_check", 320, 200, SDL_WINDOW_HIDDEN);
  Check(window != nullptr, "a hidden window opens");
  if (!window) return;
  PumpEvents();
  bool ran = false;
  insideSizeLoop = [&] {
    ran = true;
    FramesInside(pad);
  };
  SDL_SetWindowsMessageHook(TakeMessage, nullptr);
  const auto handle = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  PostMessageW(handle, kSizeLoopMessage, 0, 0);
  pad.Press(SDL_GAMEPAD_BUTTON_NORTH, true);
  PumpEvents();
  SDL_SetWindowsMessageHook(nullptr, nullptr);
  insideSizeLoop = nullptr;
  Check(ran, "the message with the frames inside it was handled");
  AfterFramesInside(pad);
  SDL_DestroyWindow(window);
  PumpEvents();
}

#endif

void RemovedWhileHeld(VirtualPad& pad) {
  pad.Press(SDL_GAMEPAD_BUTTON_SOUTH, true);
  PumpEvents();
  pad.Remove();
  CheckNextPump([&] { return !pad.Connected(); }, "a pad removed with a button held is gone in the next pump");
  Check(!pad.Holds(button::kA), "and holds nothing");
}

}  // namespace

int main() {
  GuideButtonPair();  // needs no controller
  // The check has no focus, and its presses count all the same.
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  PlatformOptions options;
  options.openAudio = false;
  if (!Init(options)) {
    std::printf("pad_check: skipped, the platform layer does not start here\n");
    return kSkipped;
  }
  LogSetLevel(LogLevel::kError);
  SetRawEventHook(TakeUserEvent, nullptr);
  PumpEvents();
  {
    VirtualPad pad("First check pad");
    if (!pad.made()) {
      std::printf("pad_check: skipped, SDL makes no virtual gamepad here (%s)\n", SDL_GetError());
      Shutdown();
      return kSkipped;
    }
    CheckNextPump([&] { return pad.Connected(); }, "a pad added is there in the next pump");
    Buttons(pad);
    Stick(pad);
    SecondPad(pad);
    InsideAnEvent(pad);
#if defined(_WIN32)
    InsideTheSizeLoop(pad);
#endif
    RemovedWhileHeld(pad);
  }
  PumpEvents();
  Check(userEventsSent == userEventsTaken, "every event sent was taken once");
  SetRawEventHook(nullptr, nullptr);
  Shutdown();
  if (failures != 0) {
    std::printf("pad_check: %d failed\n", failures);
    return 1;
  }
  std::printf("pad_check: all passed\n");
  return 0;
}
