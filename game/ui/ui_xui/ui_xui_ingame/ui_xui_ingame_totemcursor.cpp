// ui_xui_ingame_totemcursor, native: the totem cursor scene (TotemCursor, scene 137) that steps through the garden's
// totem pieces with the camera locked on the selected one, its marker following the piece on screen; and the vision
// scene's construction and message map, placed after it.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_totemcursor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_totemcursor_pending.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::ui {

namespace {

namespace fpu = ml::fpu;

constexpr uint32_t kTotemCursorScene = 137;
constexpr uint32_t kVisionScene = 12;

constexpr uint32_t kAbilityTurnOn = 171;
constexpr uint32_t kAbilityTurnOff = 172;
constexpr uint32_t kActionsTurnOn = 29;
constexpr uint32_t kActionsTurnOff = 28;
constexpr uint32_t kPermissionsFull = 2;

// The ui game's can do counts the scene holds: the main garden's pause and its menus (+136, +244) while it holds the
// cursor, its own and the menus' (+240, +244) while it is open.
constexpr uint32_t kCanDoPause = 136;
constexpr uint32_t kCanDoTotem = 240;
constexpr uint32_t kCanDoMenus = 244;

// The game messages the scene handles.
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgCameraFollow = 236;
constexpr uint32_t kMsgButton = 295;
constexpr uint32_t kMsgParentClosed = 660;
constexpr uint32_t kMsgPieceArrived = 662;
constexpr uint32_t kMsgCursorReturned = 702;
constexpr int32_t kButtonBack = 81;

constexpr uint32_t kXmGetSourceImageId = 2017;

constexpr float kSizeScale = 2.0f;      // 0x820E6F80
constexpr float kMoveFast = 300.0f;     // 0x821614D4
constexpr float kMoveSlow = 18.0f;      // 0x8212B3E0
constexpr float kGrowFast = 200.0f;     // 0x8212D02C
constexpr float kGrowSlow = 50.0f;      // 0x820E74EC

// A game message with a pointer argument (+4 on the guest): the avatar (160, 662) or the player (702). The button (295,
// supportPinataMsgAction_s: its kind through +4, +12 set when taken) and 660 (supportPinataMsgProposeAlertsBarSwitch_s,
// +12 cleared) are read through their senders' layouts: a common "+4 argument, +12 handled" view is not one layout in
// 64 bit mode, and its +12 lies past the end of the 16 byte 660 message.
struct uiTotemMsg_s {
  obj::objMsg_s head;
  Ptr<void> arg;  // +4
};

// Message 236 to the camera: the avatar to follow and whether it snaps there.
struct uiCameraFollowMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;  // +4
  int32_t snap;                      // +8
};

uiXuiScenePinata_s* PinataOf(uiTotemCursor_s* self) {
  return &self->scene;
}

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* GardenWorld() {
  const app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr ? scene->game->garden.get() : nullptr;
}

// The cursor that opened the scene (its owner).
cursor::cursorInst_s* OwnerCursor(uiTotemCursor_s* self) {
  return reinterpret_cast<cursor::cursorInst_s*>(self->scene.scene.owner.get());
}

// The just for fun flag of the player workspace: a second player plays.
bool SecondPlayer() {
  return player::playerGetWorkspace()->justForFunFlag != 0;
}

// The avatar of a totem piece (null while a second player plays).
avatar::avatarInst_s* PieceAvatar(garden::gardenMain_s* world, bool second, uint32_t index) {
  if (second) {
    return nullptr;
  }
  const ds::dsList2_s* heads = entity::entityAvatarPinataTotemPoleGetHeads(world->totemPole);
  const uint8_t* block = heads->base.get() + static_cast<uint32_t>(heads->blockSize) * index;
  return reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(block)->get();
}

// A fx cursor avatar shown or hidden: its projected texture's shown word, and its effect light.
void ShowFxTexture(avatar::avatarInst_s* fxCursor, uint32_t shown) {
  entity::CursorAvatarOf(fxCursor)->texture->shown = static_cast<int32_t>(shown);
}

// The cursor held by the scene (counted once), its marker's fx cursors stopped and hidden, and the can do counts of the
// marker's scene counted up (the main garden's always, a sub garden's while that set is in use).
void HoldCursor(cursor::cursorInst_s* cursor) {
  if (cursor->locks.unknown_3824 == 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.unknown_3824 = 1;
    cursor->holdCount = holds + 1;
  }
  cursor::cursorMarker_s* marker = cursor->marker;
  cursor::cursorInst_s* markerCursor = cursor::cursorMarkerGetCursor(marker);
  const cursor::cursorTool_s* special = markerCursor->tool;
  if ((special != nullptr && special->type == cursor::kCursorToolCamera) || marker->hidden == 1) {
    return;
  }
  avatar::avatarInst_s* first = cursor::cursorMarkerGetFxCursor(marker, 0);
  ShowFxTexture(first, 0);
  entity::entityAvatarPinataCursor_meStopFx(first);
  avatar::avatarInst_s* second = cursor::cursorMarkerGetFxCursor(marker, 1);
  ShowFxTexture(second, 0);
  entity::entityAvatarPinataCursor_meStopFx(second);
  const int32_t subGarden = support::supportSceneIsThisASubGardenScene(markerCursor->base.scene);
  if (subGarden == 0 || uiGameCanDoGetCurrentSet() == 1) {
    *uiGameCanDoGetCount(subGarden, kCanDoPause) += 1;
    *uiGameCanDoGetCount(subGarden, kCanDoMenus) += 1;
  }
  marker->hideHeld = 1;
  marker->hidden = 1;
}

// The turn on and off abilities given while the player has full permissions.
void SetTurnAbilities(uiTotemCursor_s* self, const player::playerInst_s* player) {
  const uint32_t on = (player != nullptr ? player->permissions : 0u) == kPermissionsFull ? 1u : 0u;
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityTurnOn, on);
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityTurnOff, on);
}

// vtbl_TotemCursor: the pinata scene's table with the totem cursor's init, destroy, draw, press and message handler.
const uiXuiSceneFuncs_s* TotemCursorVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return TotemCursor__OnInit(SceneAs<uiTotemCursor_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { TotemCursor__OnDestroy(SceneAs<uiTotemCursor_s>(scene)); };
    table.onRender = +[](uiXuiScene_s* scene) { TotemCursor__OnDraw(SceneAs<uiTotemCursor_s>(scene)); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return TotemCursor__OnPressing(SceneAs<uiTotemCursor_s>(scene), object, key); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { TotemCursor__GameMessageHandler(SceneAs<uiTotemCursor_s>(scene), msg); };
  });
}

// The vision table (0x8215A448): the pinata scene's with the vision's message map, init, destroy and tick.
const uiXuiSceneFuncs_s* VisionVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = Vision__DispatchMessageMap;
    table.onInit = +[](uiXuiScene_s* scene, void*) { return Vision__OnInit(SceneAs<uiVision_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { Vision__OnDestroy(SceneAs<uiVision_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float) { Vision__OnTick(SceneAs<uiVision_s>(scene)); };
  });
}

}  // namespace

// TotemCursor::CreateInstance(handle, out): a new totem cursor scene (scene 137) without its elements yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t TotemCursor__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiTotemCursor_s>(object, out, kTotemCursorScene, TotemCursorVtable(), [](uiTotemCursor_s* cursor) {
    cursor->upButton = 0;
    cursor->downButton = 0;
    cursor->pieceName = 0;
  });
}
DETIP_NATIVE(sub_82643F48, TotemCursor__CreateInstance);

// TotemCursor::OnInit(this): the buttons and name found, the name cleared, the first piece selected (none for a second
// player) and the camera locked on it, the scene hidden until drawn, the cursor held, the can do counts of the current
// set counted up and the turn abilities set from the cursor's player. Returns 1.
uint32_t TotemCursor__OnInit(uiTotemCursor_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"upButton", &self->upButton);
  uiXuiElementGetChildById(handle, u"downButton", &self->downButton);
  uiXuiElementGetChildById(handle, u"pieceName", &self->pieceName);
  uiXuiTextElementSetText(self->pieceName, u"");
  self->index = 0;
  self->snap = 1;
  self->hasPiece = 0;
  XuiElementSetShow(handle, 0);
  garden::gardenMain_s* world = GardenWorld();
  avatar::avatarInst_s* selected = nullptr;
  if (!SecondPlayer()) {
    // Retail quirk: without a garden the original reads the totem pole through guest address 236.
    selected = world != nullptr ? PieceAvatar(world, false, 0) : nullptr;
  }
  self->selected = selected;
  TotemCursor__meLockCameraToSelected(self);
  cursor::cursorInst_s* cursor = OwnerCursor(self);
  HoldCursor(cursor);
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, kCanDoTotem) += 1;
    *uiGameCanDoGetCount(set, kCanDoMenus) += 1;
  }
  const player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint32_t>(static_cast<uint8_t>(cursor->playerKey)));
  if (player != nullptr) {
    SetTurnAbilities(self, player);
  }
  return 1;
}
DETIP_NATIVE(sub_82643FC8, TotemCursor__OnInit);

// TotemCursor::OnDestroy(this): the cursor let go (counted once), its camera reset, its marker's fx cursors started and
// shown again (the marker's scene's can do released), and the can do counts of the current set counted down (not below
// 0).
void TotemCursor__OnDestroy(uiTotemCursor_s* self) {
  cursor::cursorInst_s* cursor = OwnerCursor(self);
  cursor::cursorCamera_s* camera = nullptr;
  if (cursor->couch != 0) {
    camera = cursor::cursorInstGetPartnerCursor(cursor)->camera;
  } else {
    camera = cursor->camera;
  }
  if (cursor->locks.unknown_3824 != 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.unknown_3824 = 0;
    cursor->holdCount = holds - 1;
  }
  cursor::cursorCameraResetDefaultCamera(camera, 0, 0);
  cursor::cursorMarker_s* marker = cursor->marker;
  cursor::cursorInst_s* markerCursor = cursor::cursorMarkerGetCursor(marker);
  const cursor::cursorTool_s* special = markerCursor->tool;
  if (!((special != nullptr && special->type == cursor::kCursorToolCamera) || marker->hidden == 0)) {
    for (uint32_t which = 0; which < 2; ++which) {
      avatar::avatarInst_s* fxCursor = cursor::cursorMarkerGetFxCursor(marker, which);
      ShowFxTexture(fxCursor, 1);
      entity::entityAvatarPinataCursorInst_s* fx = entity::CursorAvatarOf(fxCursor);
      const avatar::avatarInst_s* target = fx->target.inst;
      fx->lightOn = 1;
      if (target != nullptr) {
        entity::entityAvatarPinataCursor_meStartFx(fxCursor);
      }
    }
    uiGameCanDoReleaseForScene88(markerCursor->base.scene);
    marker->hideHeld = 0;
    marker->hidden = 0;
  }
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* totem = uiGameCanDoGetCount(set, kCanDoTotem);
    if (*totem > 0) {
      *totem -= 1;
    }
    int32_t* menus = uiGameCanDoGetCount(set, kCanDoMenus);
    if (*menus > 0) {
      *menus -= 1;
    }
  }
}
DETIP_NATIVE(sub_826441E0, TotemCursor__OnDestroy);

// TotemCursor::OnDraw(this): the marker placed above the selected piece on screen (left of the piece's top by its
// height on screen), moving there (300 or 18 a second) unless it snaps, and sized to twice the piece's height on screen
// (growing at 200 or 50 a second); then shown.
void TotemCursor__OnDraw(uiTotemCursor_s* self) {
  if (self->snap != 0 && self->hasPiece == 0) {
    return;
  }
  uint32_t visible = 0;
  ml::mlVec centre;
  ml::mlVec position;
  avatar::avatarExtentGetApproxCentre(self->selected, &centre);
  // Native: both points in canvas units, the scene anchored to match (support_core.h, supportCamMapPosToCanvas).
  uiXuiElementSetPlacedOverWorld(self->scene.scene.handle);
  support::supportCamMapPosToCanvas(&centre, &position.x, &visible, 1);
  if (visible == 0) {
    return;
  }
  const avatar::avatarInst_s* avatar = self->selected;
  const db::dbModel_s* model = avatar->_model.model;
  float height = 0.0f;
  if (model != nullptr) {
    // Retail quirk: a model without its runtime reads the volume through guest address 16; natively there is none.
    const db::dbModelRuntime_s* runtime = model->runtime;
    const db::dbExtent_s* volume = runtime != nullptr ? runtime->unit5.get() : nullptr;
    if (volume != nullptr) {
      const float scaled = avatar->_model.scale.z * avatar->scale.z;
      height = std::fabs(scaled * volume->boundingCylinderHeight);
    }
  }
  ml::mlVec top{centre.x, height * 0.5f + centre.y, centre.z};
  support::supportCamMapPosToCanvas(&top, &centre.x, &visible, 1);
  if (visible == 0) {
    return;
  }
  const float topY = centre.y;
  float pixelHeight = position.y - topY;
  const float seconds = app::appGetDeltaTick();
  const float targetX = centre.x - pixelHeight;
  top.x = targetX;
  top.y = topY;
  top.z = 0.0f;
  const uiXuiHandle handle = self->scene.scene.handle;
  const bool snap = self->snap != 0;
  if (snap) {
    position = {targetX, topY, 0.0f};
  } else {
    uiXuiElementGetPosition(handle, &position);
    const float speed = self->hasPiece != 0 ? kMoveFast : kMoveSlow;
    ml::mlVecMoveTowards(&position, &top, speed, seconds);
  }
  uiXuiElementSetPosition(handle, &position);
  pixelHeight *= kSizeScale;
  float size = pixelHeight;
  if (self->snap == 0) {
    // The original asks for the bounds with both outputs in one slot, so it holds the height.
    float current = 0.0f;
    uiXuiElementGetBounds(handle, &current, &current);
    const float rate = self->hasPiece != 0 ? kGrowFast : kGrowSlow;
    const float step = rate * seconds;
    const float difference = pixelHeight - current;
    const float overshoot = std::fabs(difference) - step;
    const float clampedStep = overshoot >= 0.0f ? step : 0.0f;
    const float signedStep = difference >= 0.0f ? clampedStep : -clampedStep;
    const float stepped = signedStep + current;
    size = overshoot >= 0.0f ? stepped : pixelHeight;
  }
  support::CXuiElement_SetBounds(reinterpret_cast<uiXuiObject_s*>(&self->scene.scene.handle), size, size);
  self->snap = 0;
  if (uiXuiElementIsShown(handle) == 0) {
    XuiElementSetShow(handle, 1);
  }
}
DETIP_NATIVE(sub_82644320, TotemCursor__OnDraw);

// TotemCursor::OnPressing(this, handle, key): the up and down buttons select the next and previous piece and lock the
// camera on it (1, handled either way); keys 22528 to 22531 and 22549 are let through (0), the rest handled (1).
uint32_t TotemCursor__OnPressing(uiTotemCursor_s* self, uiXuiHandle handle, uint32_t key) {
  if (handle == self->upButton) {
    const garden::gardenMain_s* world = GardenWorld();
    const bool second = SecondPlayer();
    const uint32_t count = second ? 0u : static_cast<uint32_t>(entity::entityAvatarPinataTotemPoleGetHeads(world->totemPole)->listSize);
    if (!(count - 1u > self->index)) {
      return 1;
    }
    const uint32_t index = self->index + 1u;
    self->index = index;
    self->selected = PieceAvatar(GardenWorld(), second, index);
    TotemCursor__meLockCameraToSelected(self);
    return 1;
  }
  if (handle == self->downButton) {
    if (self->index == 0) {
      return 1;
    }
    const uint32_t index = self->index - 1u;
    self->index = index;
    garden::gardenMain_s* world = GardenWorld();
    const bool second = SecondPlayer();
    self->selected = PieceAvatar(world, second, index);
    TotemCursor__meLockCameraToSelected(self);
    return 1;
  }
  if (key < 22528) {
    return 1;
  }
  if (key <= 22531 || key == 22549) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82644560, TotemCursor__OnPressing);

// TotemCursor::GameMessageHandler(this, msg): 660 marks the message unhandled; 662 for the selected piece shows its name
// and its turn on or off actions; 702 holds the cursor again and sets the turn abilities when the message's player is
// the cursor's; 160 for the selected piece closes the scene; 295 (a button) closes the scene (81), turns the piece on
// (171) or off (172). Then the pinata scene's handling.
void TotemCursor__GameMessageHandler(uiTotemCursor_s* self, obj::objMsg_s* msg) {
  auto* message = reinterpret_cast<uiTotemMsg_s*>(msg);
  const uint32_t id = msg->id;
  if (id == kMsgParentClosed) {
    reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg)->accepted = 0;
  } else if (id == kMsgPieceArrived) {
    if (self->selected.get() == message->arg.get()) {
      self->hasPiece = 1;
      const uint32_t on = support::supportPinataMsg_Send_GetTurnedOn(self->selected);
      XuiClass_Scene_Pinata___MeSetActions(PinataOf(self), on != 0 ? kActionsTurnOn : kActionsTurnOff);
      stats::statsManagerUnit_s* unit = stats::meLoadStats(self->selected->_pinata.tag);
      const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
      // Retail quirk: a piece without a name of its own names the tag an uncleared frame slot held; natively 0. Without
      // stats the original reads guest address 840.
      const int32_t name = stats != nullptr && stats::statsGetHasLocName(stats) != 0 ? stats::statsGetLocNameTag(stats) : 0;
      if (unit != nullptr) {
        unit->refCount -= 1;
      }
      uiXuiTextElementSetText(self->pieceName, pinataobj::pinataobjGetLocName(name));
    }
  } else if (id == kMsgCursorReturned) {
    cursor::cursorInst_s* cursor = OwnerCursor(self);
    HoldCursor(cursor);
    const auto* player = static_cast<const player::playerInst_s*>(message->arg.get());
    if (player::playerInstGetFromKey(static_cast<uint32_t>(static_cast<uint8_t>(cursor->playerKey))) == player) {
      SetTurnAbilities(self, player);
    }
  } else if (id == kMsgAvatarGone) {
    if (self->selected.get() == message->arg.get()) {
      self->selected = nullptr;
      XuiClass_Scene__Close(&self->scene.scene);
    }
  } else if (id == kMsgButton) {
    auto* button = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    if (button->action != nullptr) {
      const int32_t action = static_cast<int32_t>(button->action->action);
      if (action == kButtonBack) {
        XuiClass_Scene__Close(&self->scene.scene);
        button->answer = 1;
      } else if (action == static_cast<int32_t>(kAbilityTurnOn)) {
        support::supportPinataMsg_Send_TurnOn(self->selected);
        XuiClass_Scene_Pinata___MeSetActions(PinataOf(self), kActionsTurnOn);
        button->answer = 1;
      } else if (action == static_cast<int32_t>(kAbilityTurnOff)) {
        support::supportPinataMsg_Send_TurnOff(self->selected);
        XuiClass_Scene_Pinata___MeSetActions(PinataOf(self), kActionsTurnOff);
        button->answer = 1;
      }
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(PinataOf(self), msg);
}
DETIP_NATIVE(sub_826446C8, TotemCursor__GameMessageHandler);

// TotemCursor::meLockCameraToSelected(this): the garden's cursor camera told to follow the selected piece (message 236
// with the piece and the snap flag, sent to the camera's avatar); the piece's name and actions cleared until the camera
// arrives.
void TotemCursor__meLockCameraToSelected(uiTotemCursor_s* self) {
  const garden::gardenMain_s* world = GardenWorld();
  const app::appScene_s* garden = world->scene;
  cursor::cursorInst_s* cursor = nullptr;
  if (garden != nullptr) {
    cursor = garden->game->cursorTargets.cursorShown;
  }
  if (cursor->couch != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  const cursor::cursorCamera_s* camera = cursor->camera;
  const int32_t snap = self->snap;
  avatar::avatarInst_s* selected = self->selected;
  obj::objInst_s* cameraObject = &camera->avatar->objectInstance;
  uiCameraFollowMsg_s msg;
  obj::objMsgInit(&msg.head, kMsgCameraFollow);
  msg.target = selected;
  msg.snap = snap;
  cameraObject->func->message(cameraObject, &msg.head);
  self->hasPiece = 0;
  XuiClass_Scene_Pinata___MeSetActions(PinataOf(self), 0);
  uiXuiTextElementSetText(self->pieceName, u"");
}
DETIP_NATIVE(sub_826449F0, TotemCursor__meLockCameraToSelected);

// Vision::CreateInstance(handle, out): a new vision scene (scene 12) without its elements yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t Vision__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiVision_s>(object, out, kVisionScene, VisionVtable(), [](uiVision_s* vision) {
    vision->camera = 0;
    vision->lightRed = 0;
    vision->lightAmber = 0;
    vision->lightGreen = 0;
  });
}
DETIP_NATIVE(sub_82644AC8, Vision__CreateInstance);

// Vision::DispatchMessageMap(this, msg): XM_GET_SOURCE_IMAGE (2017) answered with the scene's brush (handled), the rest
// the scene's.
int32_t Vision__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id != kXmGetSourceImageId) {
    return XuiClass_Scene__DispatchMessageMap(self, msg);
  }
  const uiVision_s* vision = static_cast<const uiVision_s*>(self);
  static_cast<uiXuiSourceData_s*>(msg->data.get())->brush = vision->brush;
  msg->handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_82644B50, Vision__DispatchMessageMap);

}  // namespace detip::native::ui
