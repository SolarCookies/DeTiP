// cursor camera mouse, native only: see cursor_camera_mouse.h.

#include "game/cursor/cursor_camera_mouse.h"

#include <algorithm>
#include <cstdint>

#include "game/cursor/cursor_support.h"
#include "game/modding/ui/ui_window.h"
#include "game/pad/pad.h"
#include "game/pad/pad_types.h"
#include "game/settings/settings.h"
#include "game/settings/settings_screen.h"
#include "platform/platform_guide.h"
#include "platform/platform_input.h"

namespace detip::native::cursor {

namespace {

namespace input = platform::input;

// The pitch's most in a frame either way. The rest of the mouse look (degrees a count turns the yaw and the pitch,
// whether each is inverted, the height a wheel notch moves) is the PC settings' (settings::settingsMouseLook), their
// defaults stage 1's (tip.input in CursorHooks.cpp) as tuned here since.
constexpr float kMostPitchInAFrame = 30.0f;

// The frames the camera may go without the player's pad before the mouse is let go: a frame or two without it (the
// pad handed between two menus, a tick the game skips) leaves the capture alone rather than freeing and catching the
// cursor again.
constexpr uint32_t kLetGoFrames = 2;

struct MouseLook {
  bool hadPad = false;                    // this frame's tick: the camera had the player's pad
  uint32_t framesWithout = kLetGoFrames;  // frames since it last had it, the capture off from the start
  bool yawTaken = false;                  // this frame's motion and wheel given to the camera already
  bool pitchTaken = false;
  bool zoomTaken = false;
};

MouseLook& Look() {
  static MouseLook look;
  return look;
}

// Whether the controls' pad reads the player's input: on top of its stack, nothing pushed over it, and the stack not
// held, as the XUI focus manager holds the game's pads while a modal scene has the focus (a star menu, the pause ring,
// a shop, the pip's questions).
bool HasPlayersPad(pad::padInfo_s* pad) {
  return pad::padManagerIsActive(pad) != 0 && pad::padManagerGetWorkspace()[pad->padType].lock == 0;
}

// The mouse's motion along an axis this frame, once: nothing after the first take or while the mouse is a pointer's.
float TakeOnce(bool& taken, float value) {
  if (taken || !input::MouseCaptured()) {
    return 0.0f;
  }
  taken = true;
  return value;
}

}  // namespace

void cursorCameraMouseNoteTick(const cursorControls_s* controls) {
  if (controls == nullptr || controls->pad == nullptr || !util::IsLocal(controls->cursor.get())) {
    return;
  }
  if (HasPlayersPad(controls->pad)) {
    Look().hadPad = true;
  }
}

float cursorCameraMouseTakeYaw() {
  const settings::MouseLook& mouse = settings::settingsMouseLook();
  const float counts = TakeOnce(Look().yawTaken, input::Mouse().deltaX);
  return counts * mouse.yawDegreesPerCount * (mouse.invertYaw ? 1.0f : -1.0f);
}

// The native camera's yaw and pitch turn the other way to stage 1's hooks, so both are negated here: moving the mouse right
// turns the view right and moving it up tilts the view up.
float cursorCameraMouseTakePitch() {
  const settings::MouseLook& mouse = settings::settingsMouseLook();
  const float counts = TakeOnce(Look().pitchTaken, input::Mouse().deltaY);
  const float degrees = counts * mouse.pitchDegreesPerCount * (mouse.invertPitch ? -1.0f : 1.0f);
  return std::clamp(degrees, -kMostPitchInAFrame, kMostPitchInAFrame);
}

float cursorCameraMouseTakeZoom() {
  const float notches = TakeOnce(Look().zoomTaken, input::Mouse().wheelY);
  return -notches * settings::settingsMouseLook().heightPerNotch;
}

void cursorCameraMouseFrame() {
  MouseLook& look = Look();
  look.framesWithout = look.hadPad ? 0 : std::min(look.framesWithout + 1, kLetGoFrames);
  look.hadPad = false;
  look.yawTaken = look.pitchTaken = look.zoomTaken = false;
  // An open PC settings screen, guide keyboard or mods' window counts as a menu: the pointer is its.
  input::SetMouseCaptureWanted(look.framesWithout < kLetGoFrames && !settings::settingsScreenIsOpen() && !platform::guide::IsOpen() && !modding::ui::IsOpen());
}

}  // namespace detip::native::cursor
