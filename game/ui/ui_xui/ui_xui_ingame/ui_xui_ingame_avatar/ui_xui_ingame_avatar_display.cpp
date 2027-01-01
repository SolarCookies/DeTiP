// ui_xui_ingame_avatar_display, native: AvatarDisplay, the base of the displays that follow an avatar on screen (its
// name, meter, icon, hit counter), and the registration of the avatar display classes.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/avatar/avatar.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kMsgAvatarGone = 160;

constexpr float kRiseByHeight = 40.0f;
constexpr float kRiseFixed = 20.0f;
constexpr float kTopMargin = 0.1f;      // 0x3DCCCCCD: a tenth of the screen's height
constexpr float kPixelDistance = 10.0f;

// The x and y offset virtuals of the base display (entityStrategyPinataAnimalIdNever, sub_82473720) return without
// setting f1, so on the guest the offset is whatever the call before left in f1 (retail quirk: a display centred over
// its avatar adds that to its x). A register left over has no native meaning: natively the base display's offset is 0.
float NoOffset(uiAvatarDisplay_s*) {
  return 0.0f;
}

// The base display's update (nullsub_1): nothing.
void NoUpdate(uiAvatarDisplay_s*) {}

const uiAvatarDisplayVtable_s* VtableOf(const uiAvatarDisplay_s* self) {
  return reinterpret_cast<const uiAvatarDisplayVtable_s*>(self->scene.scene.vtable.get());
}

// The thing of the owner's marker the display follows without an avatar (by targetMode): null for an unknown mode.
avatar::avatarInst_s* OwnerTarget(const uiAvatarDisplay_s* self) {
  cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(self->owner);
  switch (self->targetMode) {
    case 1:
      return cursor::cursorMarkerGetWedge(marker, 0);
    case 2:
      return cursor::cursorMarkerGetWedge(marker, 1);
    case 3:
      return cursor::cursorMarkerGetActiveToken(marker);
    default:
      return nullptr;
  }
}

// The reach of what the owner's marker follows: its first wedge's, its second's in mode 2, and in mode 3 the first's
// when it is the marker's active token, else the second's.
float OwnerTargetRadius(const uiAvatarDisplay_s* self) {
  cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(self->owner);
  avatar::avatarInst_s* followed = nullptr;
  if (self->targetMode == 2) {
    followed = cursor::cursorMarkerGetWedge(marker, 1);
  } else if (self->targetMode == 3) {
    avatar::avatarInst_s* token = cursor::cursorMarkerGetActiveToken(marker);
    followed = cursor::cursorMarkerGetWedge(marker, 0) == token ? cursor::cursorMarkerGetWedge(marker, 0) : cursor::cursorMarkerGetWedge(marker, 1);
  } else {
    followed = cursor::cursorMarkerGetWedge(marker, 0);
  }
  return entity::CursorAvatarOf(followed)->size.current;
}

}  // namespace

// AvatarDisplay::CreateInstance(hObj, out): a new avatar display; only its table and handle are set (the pinata
// scene's constructor never runs for it). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarDisplay__CreateInstance(uiXuiHandle object, void** out) {
  uiAvatarDisplay_s* display = AllocInstance<uiAvatarDisplay_s>(out);
  if (display == nullptr) {
    return kXuiOutOfMemory;
  }
  display->scene.scene.handle = 0;
  display->scene.scene.vtable = &AvatarDisplay_GetVtable()->scene;
  display->scene.scene.handle = object;
  *out = display;
  return kXuiOk;
}
DETIP_NATIVE(sub_825D8218, AvatarDisplay__CreateInstance);

// AvatarDisplay::OnInit(this, params): its owner, avatar and options from the params, no height yet, and hidden until
// it ticks. Returns 1.
uint32_t AvatarDisplay__OnInit(uiAvatarDisplay_s* self, const uiAvatarDisplayInit_s* params) {
  const uiXuiHandle handle = self->scene.scene.handle;
  self->owner = params->owner;
  self->height = 0.0f;
  self->avatar = params->avatar;
  self->locator = nullptr;
  self->followAvatar = params->followAvatar;
  self->onlyInScene = params->onlyInScene;
  self->heightMode = 3;
  self->sideMode = 1;
  self->targetMode = 3;
  self->scene.scene.takesFocus = 0;
  XuiElementSetShow(handle, 0);
  return 1;
}
DETIP_NATIVE(sub_825D8288, AvatarDisplay__OnInit);

// AvatarDisplay::OnTick(this, step): a display without its avatar hides; otherwise it may show (only while the avatar
// is in the current scene, when it must be), updates (its table's +164) and follows the avatar.
void AvatarDisplay__OnTick(uiAvatarDisplay_s* self, float step) {
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr) {
    XuiElementSetShow(self->scene.scene.handle, 0);
    return;
  }
  if (self->onlyInScene != 0) {
    self->visible = app::appSceneGetCurrentScene() == avatar->scene.get() ? 1 : 0;
  } else {
    self->visible = static_cast<int32_t>(uiGameCanShowAvatarDisplay());
  }
  VtableOf(self)->updateDisplay(self);
  AvatarDisplay___MeUpdatePosition(self, step);
}
DETIP_NATIVE(sub_825D8308, AvatarDisplay__OnTick);

// AvatarDisplay::OnClosing(this): the avatar forgotten.
void AvatarDisplay__OnClosing(uiAvatarDisplay_s* self) {
  self->avatar = nullptr;
}
DETIP_NATIVE(sub_825D83D8, AvatarDisplay__OnClosing);

// AvatarDisplay::_MeUpdatePosition(this, step): the display placed on screen over what it follows (its avatar, or what
// its owner's marker follows): risen over it by heightMode's rule and kept below the top tenth of the screen, set
// sideways by sideMode's rule, and shown while that is on screen and the display may show.
//
// The original scales the 3D view's pixels by 1280 over the back buffer's width and 720 over its height into the UI's
// canvas, the same 1280 by 720 on the console. Natively the frame is the window's size and the canvas is fitted into it,
// so the pixels go through supportCamPixelToCanvas and the display is anchored to match (uiXuiElementSetPlacedOverWorld).
void AvatarDisplay___MeUpdatePosition(uiAvatarDisplay_s* self, float step) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementSetPlacedOverWorld(handle);
  float pixel[2] = {0.0f, 0.0f};
  float canvas[2] = {0.0f, 0.0f};
  ml::mlVec placed;
  gl::glMemClear1(&placed, 0, sizeof(placed));
  uint32_t onScreen = 0;
  float width = 0.0f;
  float height = 0.0f;
  uiXuiElementGetBounds(handle, &width, &height);

  avatar::avatarInst_s* target = nullptr;
  if (self->followAvatar != 0) {
    if (self->avatar == nullptr) {
      XuiElementSetShow(self->scene.scene.handle, 0);
      return;
    }
    target = self->avatar;
  } else {
    target = OwnerTarget(self);
  }
  ml::mlVec position;
  avatar::avatarPosGet(target, &position);
  pixel[0] = 0.0f;
  pixel[1] = 0.0f;

  // How high: the y offset virtual added to the screen y of the point risen over.
  ml::mlVec locatorPosition;
  switch (self->heightMode) {
    case 1:
      AvatarDisplay___MeUpdateWantedHeight(self, step);
      position.y += self->height;
      support::supportCamMapPosToPixel(&position, pixel, &onScreen, 1);
      support::supportCamPixelToCanvas(pixel, canvas);
      placed.y = VtableOf(self)->getYOffset(self) + (canvas[1] - kRiseByHeight);
      break;
    case 2:
      AvatarDisplay___MeUpdateWantedHeight(self, step);
      position.y += self->height * 0.5f;
      support::supportCamMapPosToPixel(&position, pixel, &onScreen, 1);
      support::supportCamPixelToCanvas(pixel, canvas);
      placed.y = canvas[1] + VtableOf(self)->getYOffset(self);
      break;
    case 3:
      support::supportCamMapPosToPixel(&position, pixel, &onScreen, 1);
      support::supportCamPixelToCanvas(pixel, canvas);
      placed.y = (canvas[1] + VtableOf(self)->getYOffset(self)) + kRiseFixed;
      break;
    case 4:
      avatar::avatarModelLocatorGetPosition(self->avatar, self->locator, &locatorPosition);
      support::supportCamMapPosToPixel(&locatorPosition, pixel, &onScreen, 1);
      support::supportCamPixelToCanvas(pixel, canvas);
      placed.y = canvas[1] + VtableOf(self)->getYOffset(self);
      break;
    default:
      break;
  }

  // Never above the top tenth of the screen: clamped there, and the point there found again from its pixel (only
  // whether it is on screen is kept of that). The limit is the frame's top tenth, placed in canvas units.
  const float limit = static_cast<float>(render::renderGetBackBufferHeight()) * kTopMargin;
  float limitCanvas[2] = {0.0f, 0.0f};
  const float limitPixel[2] = {pixel[0], limit};
  support::supportCamPixelToCanvas(limitPixel, limitCanvas);
  if (placed.y < limitCanvas[1]) {
    const float pixelX = pixel[0];
    placed.y = limitCanvas[1];
    float clamped[2] = {pixelX, limit};
    ml::mlVec through;
    support::meGetVecThroughPixel(clamped, kPixelDistance, &through);
    support::supportCamMapPosToPixel(&through, clamped, &onScreen, 1);
  }

  // Sideways: centred by the x offset virtual, or beside the avatar's interaction radius or the followed thing's.
  const int32_t sideMode = self->sideMode;
  float distance = 0.0f;
  bool beside = false;
  uint32_t flip = 0;
  switch (sideMode) {
    case 1:
      placed.x = VtableOf(self)->getXOffset(self) + (canvas[0] - width * 0.5f);
      break;
    case 2:
    case 3: {
      ml::mlVec interactPosition;
      float radius = 0.0f;
      support::supportPinataAvatarGetInteractPosAndRadius(self->avatar, &interactPosition, &radius, 1);
      distance = radius;
      flip = self->sideMode == 3 ? 1u : 0u;
      beside = true;
      break;
    }
    case 4:
    case 5:
      distance = OwnerTargetRadius(self);
      flip = sideMode == 5 ? 1u : 0u;
      beside = true;
      break;
    default:
      break;
  }
  if (beside) {
    placed.x = AvatarDisplay___MeGetSideOnX(self, &onScreen, &position, flip, distance, width, 1.0f);
  }

  uiXuiElementSetPosition(self->scene.scene.handle, &placed);
  const int32_t show = onScreen != 0 && self->visible != 0 ? 1 : 0;
  if (show != uiXuiElementIsShown(self->scene.scene.handle)) {
    XuiElementSetShow(self->scene.scene.handle, static_cast<uint32_t>(show));
  }
}
DETIP_NATIVE(sub_825D83E8, AvatarDisplay___MeUpdatePosition);

// AvatarDisplay::_MeGetSideOnX(this, onScreen, position, flip, distance, width, scale): the screen x of the point
// `distance` to the side of `position` across the view of the avatar's player (to the other side when flipped), less
// half the display's width, plus the x offset virtual. (The original's fourth argument goes unread.) `scale` was the
// back buffer's pixels to the canvas's; natively the pixel is turned into canvas units by supportCamMapPosToCanvas and
// the scale goes unread.
float AvatarDisplay___MeGetSideOnX(uiAvatarDisplay_s* self, uint32_t* onScreen, const ml::mlVec* position, uint32_t flip, float distance, float width, [[maybe_unused]] float scale) {
  // The avatar's player, and the one whose camera it looks through. Retail quirk: without a player the original reads
  // +1280 of address 0; natively that reads as a local player.
  app::appScene_s* scene = self->avatar->scene;
  cursor::cursorInst_s* player = nullptr;
  if (scene != nullptr) {
    player = cursor::cursorMainGetFirstCursor(cursor::appSceneGetCursorMain(scene));
  }
  cursor::cursorInst_s* viewer = player;
  if (player != nullptr && cursor::cursorInstGetRemote(player) != 0) {
    viewer = cursor::cursorInstGetPartnerCursor(player);
  }
  ml::mlVec point;
  avatar::avatarPosGet(cursor::cursorInstGetCameraAvatar(viewer), &point);

  // The offset across the line of sight, set to the distance.
  const float sign = flip != 0 ? -1.0f : 1.0f;
  const ml::mlVec sight = *position - point;
  ml::mlVec offset{-sign * sight.z, 0.0f, sign * sight.x};
  ml::mlVecSetLength(&offset, &offset, distance);
  point = *position + offset;
  float canvas[2];
  support::supportCamMapPosToCanvas(&point, canvas, onScreen, 1);
  const float xOffset = VtableOf(self)->getXOffset(self);
  const float halfWidth = width * 0.5f;
  const float screenX = canvas[0] - halfWidth;
  return xOffset + screenX;
}
DETIP_NATIVE(sub_825D8880, AvatarDisplay___MeGetSideOnX);

// AvatarDisplay::_MeUpdateWantedHeight(this, step): the height the display wants over its avatar (the avatar's
// extent scaled, over its position), taken at once from 0, else approached by half the step a frame.
void AvatarDisplay___MeUpdateWantedHeight(uiAvatarDisplay_s* self, float step) {
  avatar::avatarInst_s* avatar = self->avatar;
  const float extent = avatar->_extent.animatedCylinder.above - avatar->_extent.animatedCylinder.below;
  const float scale = avatar->scale.y;
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  const float height = self->height;
  const float wanted = position.y + scale * extent;
  if (height == 0.0f) {
    self->height = wanted;
  } else {
    const float change = step * 0.5f;
    if (height > wanted) {
      const float lowered = height - change;
      self->height = std::max(wanted, lowered);
    } else if (height < wanted) {
      const float raised = height + change;
      self->height = std::min(raised, wanted);
    }
  }
}
DETIP_NATIVE(sub_825D89E8, AvatarDisplay___MeUpdateWantedHeight);

// AvatarDisplay::GameMessageHandler(this, msg): the avatar gone (160) is forgotten; then the pinata scene's handling.
void AvatarDisplay__GameMessageHandler(uiAvatarDisplay_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarGone && reinterpret_cast<const uiObjMsgAvatar_s*>(msg)->avatar.get() == self->avatar.get()) {
    self->avatar = nullptr;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825D8D58, AvatarDisplay__GameMessageHandler);

// vtbl_AvatarDisplay: the pinata scene's table with the display's init, tick, closing and message handler, the
// offsets of no offset and no update of its own.
const uiAvatarDisplayVtable_s* AvatarDisplay_GetVtable() {
  return ClassTable<uiAvatarDisplayVtable_s>([](uiAvatarDisplayVtable_s& table) {
    table.scene = *XuiClass_Scene_PinataGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* params) { return AvatarDisplay__OnInit(SceneAs<uiAvatarDisplay_s>(scene), static_cast<const uiAvatarDisplayInit_s*>(params)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float step) { AvatarDisplay__OnTick(SceneAs<uiAvatarDisplay_s>(scene), step); };
    table.scene.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { AvatarDisplay__OnClosing(SceneAs<uiAvatarDisplay_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { AvatarDisplay__GameMessageHandler(SceneAs<uiAvatarDisplay_s>(scene), msg); };
    table.getXOffset = NoOffset;
    table.getYOffset = NoOffset;
    table.updateDisplay = NoUpdate;
  });
}

namespace {

uiXuiClassStatics_s g_avatarDisplayClass;     // 0x83D1F974, 0x83D1F970
uiXuiClassStatics_s g_avatarIconClass;        // 0x83D1F98C, 0x83D1F988
uiXuiClassStatics_s g_avatarMeterClass;       // 0x83D1FA24, 0x83D1FA20
uiXuiClassStatics_s g_avatarNameClass;        // 0x83D1FA2C, 0x83D1FA28
uiXuiClassStatics_s g_avatarHitCounterClass;  // 0x83D1F984, 0x83D1F980

}  // namespace

// uiXuiIngameAvatarDisplayRegisterClasses(): AvatarDisplay and AvatarIcon registered with XUI, then the avatar list's
// classes, then AvatarMeter, AvatarName and AvatarHitCounter, all over XuiScene, all destroyed by XuiShared's
// DestroyInstance.
void uiXuiIngameAvatarDisplayRegisterClasses() {
  const uiXuiClassRegistration_s displayClasses[] = {
      {u"AvatarDisplay", u"XuiScene", AvatarDisplay__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_avatarDisplayClass},
      {u"AvatarIcon", u"XuiScene", AvatarIcon__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_avatarIconClass},
  };
  const uiXuiClassRegistration_s displayClassesAfterList[] = {
      {u"AvatarMeter", u"XuiScene", AvatarMeter__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_avatarMeterClass},
      {u"AvatarName", u"XuiScene", AvatarName__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_avatarNameClass},
      {u"AvatarHitCounter", u"XuiScene", AvatarHitCounter__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_avatarHitCounterClass},
  };
  RegisterClasses(displayClasses);
  uiXuiIngameAvatarListRegisterClasses();
  RegisterClasses(displayClassesAfterList);
}
DETIP_NATIVE(sub_825D8AA0, uiXuiIngameAvatarDisplayRegisterClasses);

}  // namespace detip::native::ui
