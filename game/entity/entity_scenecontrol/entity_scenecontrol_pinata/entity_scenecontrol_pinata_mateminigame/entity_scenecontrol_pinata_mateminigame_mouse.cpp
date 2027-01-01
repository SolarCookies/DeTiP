// entity_scenecontrol_pinata_mateminigame_mouse, native only: see entity_scenecontrol_pinata_mateminigame_mouse.h.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_mouse.h"

#include <cmath>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_pending.h"
#include "game/render/render_device.h"
#include "game/support/support_core.h"
#include "ml/ml_types.h"
#include "platform/platform_input.h"

namespace detip::native::entity::scenecontrol::mateminigame {

namespace {

namespace input = platform::input;
using Play = entitySceneControlPinataMateMiniGamePlay_s;

constexpr uint32_t kButtonA = 0x1000;

// How far the pointer is from the pinata, in the world's units (the maze is about 200 across): nearer than the first it
// stands, up to the second it walks, and past it it runs.
constexpr float kStandReach = 8.0f;
constexpr float kWalkReach = 40.0f;

// The stick's push for each. A push past the settings' chargePush (0.6) charges the Loathers, so a walk stays under it.
constexpr float kWalkPush = 0.5f;
constexpr float kRunPush = 1.0f;

// A pointer above the horizon (the follow camera) is as far as this.
constexpr float kHorizon = 1000.0f;

// Whether the mouse plays this maze: its player is the one the keyboard and mouse are, and there is a pointer.
bool MousePlays(const Play* game) {
  const input::MouseState& mouse = input::Mouse();
  return pad::padInfoGetPadIndex(game->pad) == static_cast<int32_t>(input::KeyboardPadUser()) && !input::MouseCaptured() && !input::PadsHeld() && mouse.hasPosition && mouse.spaceWidth > 0.0f && mouse.spaceHeight > 0.0f;
}

bool ButtonHeld(const Play* game, input::MouseButton button) {
  return input::MouseButtonClaimed(button) && MousePlays(game);
}

// The frame's pixel under the pointer, on the picture where the window shows it (inside Aspect Letterbox's bars).
void PointerPixel(float (&pixel)[2]) {
  const input::MouseState& mouse = input::Mouse();
  const render::RenderPictureRect picture = render::renderDevicePictureRect();
  pixel[0] = (mouse.x / mouse.spaceWidth - picture.left) / picture.width * static_cast<float>(render::renderDevicePixelWidth());
  pixel[1] = (mouse.y / mouse.spaceHeight - picture.top) / picture.height * static_cast<float>(render::renderDevicePixelHeight());
}

// The way over the ground from a position to where the pointer points, at that position's height.
ml::mlVec2 WayToPointer(const ml::mlVec& from) {
  float pixel[2];
  PointerPixel(pixel);
  ml::mlVec eye;
  ml::mlVec through;
  support::meGetVecThroughPixel(pixel, 0.0f, &eye);
  support::meGetVecThroughPixel(pixel, 1.0f, &through);
  const float rayX = through.x - eye.x, rayY = through.y - eye.y, rayZ = through.z - eye.z;
  const float drop = from.y - eye.y;
  if (rayY * drop <= 0.0f) {
    return {rayX * kHorizon, rayZ * kHorizon};
  }
  const float along = drop / rayY;
  return {eye.x + rayX * along - from.x, eye.z + rayZ * along - from.z};
}

// The stick that walks the player's pinata to the pointer, turned from the world into the camera's view as PlayerMove
// turns it back.
void StickToPointer(const Play* game, float (&stick)[2]) {
  stick[0] = stick[1] = 0.0f;
  ml::mlVec player;
  avatar::avatarPosGet(game->player, &player);
  const ml::mlVec2 way = WayToPointer(player);
  const float distance = std::hypot(way.x, way.y);
  ml::mlVec view;
  cam::camVirtGetDirVec(cam::camMainGetWorkspace()->virtCam, &view);
  const float viewLength = std::hypot(view.x, view.z);
  if (distance < kStandReach || viewLength <= 0.0f) {
    return;
  }
  const float scale = (distance < kWalkReach ? kWalkPush : kRunPush) / (distance * viewLength);
  stick[0] = (way.y * view.x - way.x * view.z) * scale;
  stick[1] = (way.x * view.x + way.y * view.z) * scale;
}

}  // namespace

void mateMiniGameMouseClaim(const Play* game) {
  if (MousePlays(game)) {
    input::ClaimMouseButton(input::MouseButton::kLeft);
    input::ClaimMouseButton(input::MouseButton::kRight);
  }
}

void mateMiniGameStick(const Play* game, float (&stick)[2]) {
  if (ButtonHeld(game, input::MouseButton::kLeft)) {
    StickToPointer(game, stick);
    return;
  }
  const pad::padFrame_s* const frame = pad::padInfoGetCurrentFrame(game->pad);
  stick[0] = frame->leftX;
  stick[1] = frame->leftY;
}

bool mateMiniGameLookPressed(const Play* game) {
  return (pad::padInfoGetCurrentFrame(game->pad)->buttons04 & kButtonA) != 0 || (ButtonHeld(game, input::MouseButton::kRight) && input::MouseButtonPressed(input::MouseButton::kRight));
}

bool mateMiniGameLookHeld(const Play* game) {
  return (pad::padInfoGetCurrentFrame(game->pad)->buttons0C & kButtonA) != 0 || ButtonHeld(game, input::MouseButton::kRight);
}

}  // namespace detip::native::entity::scenecontrol::mateminigame
