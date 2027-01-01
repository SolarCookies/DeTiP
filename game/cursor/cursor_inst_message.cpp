// cursor_inst_message, native: the cursor instance's message handler (stage 1 game/cursor/cursor_inst.cpp, its second
// part): the scene beginning, loading, ending, demoted and promoted, avatars exchanged, removed and unpacking, a new
// target, tools hot swapped, confiscated and downgraded, the turbo and birds eye toggles, whether the cursor may leave
// what it does and the diggable surface modified.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_area.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_cookiecutter.h"
#include "game/cursor/cursor_cookiecutter_types.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_surfacemonitor_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

// The messages the cursor handles.
constexpr uint32_t kMsgAvatarExchanged = 159;       // an avatar and the one that takes its place
constexpr uint32_t kMsgAvatarRemoved = scene::kObjMsgSceneAvatarRemoved;
constexpr uint32_t kMsgSceneBegin = scene::kObjMsgSceneBegin;
constexpr uint32_t kMsgSceneEnd = scene::kObjMsgSceneEnd;
constexpr uint32_t kMsgSceneLoaded = 173;
constexpr uint32_t kMsgSceneDemoted = 181;          // the scene stack's demotion of the cursor's scene
constexpr uint32_t kMsgScenePromoted = 182;         // and its promotion
constexpr uint32_t kMsgActionExecute = 295;         // the action
constexpr uint32_t kMsgCursorHasNewTarget = 301;    // +8 the target
constexpr uint32_t kMsgCursorHotSwapTool = 302;     // the tool kind and its level (60 to cycle the kind's tools)
constexpr uint32_t kMsgCursorToggleTurbo = 303;
constexpr uint32_t kMsgCursorToggleBirdsEye = 304;
constexpr uint32_t kMsgCursorToolConfiscated = 306;  // the tool kind and whether it is taken
constexpr uint32_t kMsgCursorToolDowngraded = 307;   // the tool kind
constexpr uint32_t kMsgAvatarUnpacking = 316;        // the avatar
constexpr uint32_t kMsgCursorMayLeave = 660;         // asks for the hands free (else only tests carrying), busy allowed
constexpr uint32_t kMsgSurfaceModified = 701;        // the rectangle changed
constexpr uint32_t kMsgCursorJoined = 314;           // to the ui: the cursor

// The messages the cursor reads that have no native structure: an avatar exchanged (159), a tool confiscated (306) or
// downgraded (307), and the cursor the ui is told of.
struct cursorMsgAvatarExchanged_s {
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  Ptr<avatarInst_s> replacement;
};

struct cursorMsgTool_s {
  obj::objMsg_s head;
  uint32_t kind;
  uint32_t taken;  // 306 only
};

struct cursorUiMsg_s {
  obj::objMsg_s head;
  Ptr<cursorInst_s> cursor;
};

// The action whose execution the cursor answers 1 (place item).
constexpr uint32_t kActionPlaceItem = 82;

// The locks that keep the tools from cycling (the menu) and the birds eye toggle off.
constexpr uint32_t kLockMenu = 2048;
constexpr uint32_t kLockBirdsEye = 512;

// The level a hot swap asks for to cycle the kind's tools, and the garden regions it may happen in (the shop, and the
// region before it for the camera tool).
constexpr uint32_t kCycleLevel = 60;
constexpr int32_t kRegionShop = 3;
constexpr int32_t kRegionCameraTool = 2;

// The interface group and slot a forgotten borrowed action goes back to (none).
constexpr uint32_t kNoInterfaceGroup = 23;
constexpr uint32_t kNoInterfaceSlot = 16;

// The couch controls type that picks the basic couch scheme.
constexpr uint32_t kCouchBasic = 1;

// The game event a couch cursor joining sends (character 400, line 224).
constexpr uint32_t kEventCouchJoin = 400;
constexpr uint32_t kEventCouchJoinLine = 224;
constexpr uint32_t kEventNoUser = 0xFFFFFFFFu;

// The handle manager's list of the alerts bar scene (scene id 127, the manager's +508).
constexpr uint32_t kAlertsBarList = 127;
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The shape a new cookie cutter starts with, and its construct shape before one is set.
constexpr uint32_t kFirstShape = 0;
constexpr int32_t kNoShape = -1;

// Whether the game is in its frontend (the tutorial frozen and not released).
bool InFrontend() {
  return ui::uiTutorialGetFrozen() != 0 && ui::uiTutorialGetReleased() == 0;
}

// The kind of the tool in hand, 8 without one.
int32_t ToolKind(const cursorInst_s* cursor) {
  const cursorTool_s* tool = cursor->tool;
  return tool != nullptr ? tool->type : kCursorNoTool;
}

// The first handle of a handle manager's list (the scene it shows), none without a handle in it.
uint32_t FirstHandle(const ui::uiXuiHandleList_s* list) {
  const ds::dsList_s* nodes = list->list;
  if (nodes == nullptr || nodes->listSize == 0) {
    return kNoHandle;
  }
  return reinterpret_cast<const ui::uiXuiHandleNode_s*>(nodes->base.get())->handle;
}

// meClearAvatarInterfaceAction (beta name) inlined: the borrowed avatar forgotten, its group and slot back to none.
void ForgetBorrowedAction(cursorInst_s* cursor, avatarInst_s* avatar) {
  if (avatar != cursor->borrowedAvatar) {
    return;
  }
  cursor->borrowedAvatar = nullptr;
  cursor->borrowedAction = 0;
  cursor->borrowedGroup = kNoInterfaceGroup;
  cursor->borrowedSlot = kNoInterfaceSlot;
}

// The camera's default distance and height applied to it and its avatar's view (cursorInstSetControlType's, inlined).
void ApplyCameraLimits(cursorCamera_s* camera) {
  const float distance = camera->limits.distanceDefault;
  camera->distance = distance;
  *cursorCameraGetViewDistance(camera) = distance;
  const float height = camera->limits.heightDefault;
  camera->height = height;
  *cursorCameraGetViewHeight(camera) = height;
}

// Every pad of the controls' chain cleared.
void ClearPads(cursorControls_s* controls) {
  for (pad::padInfo_s* pad = controls->pad; pad != nullptr; pad = pad::padInfoGetNext(pad)) {
    pad::padInfoClear(pad);
  }
}

// The cursor camera of the main cursor (cursorCameraInit inlined): made from the parameters' camera asset (a raw asset
// record, read through cursorCameraParamsRecord_s), its target camera created, its limits loaded and the default
// camera set.
void CreateCamera(cursorInst_s* cursor) {
  cursorCamera_s* camera = static_cast<cursorCamera_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(cursorCamera_s))));
  cursor->camera = camera;
  gl::glMemClear1(camera, 0, static_cast<uint32_t>(sizeof(cursorCamera_s)));
  cursor->camera->cursor = cursor;
  const auto* params = static_cast<const cursorCameraParamsRecord_s*>(asset::assetManOpen(cursor->params.cameraAid));
  cursor->camera->paramsValue = params->paramsValue;
  cursor->camera->unknown_1C = 0.0f;
  cursor->camera->followingCursor = 0;
  meCreatePinataCameraWithTarget(cursor->camera, params);
  meLoadCameraLimits(cursor->camera, params);
  cursorCameraResetDefaultCamera(cursor->camera, 0, 0);
  cursor->camera->free = 0;
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
}

// The ring spin of both marker tokens.
void SetTokenSpin(cursorMarker_s* marker, float first, float second) {
  avatarInst_s* secondToken = cursorMarkerGetWedge(marker, 1);
  avatarInst_s* firstToken = cursorMarkerGetWedge(marker, 0);
  entity::CursorAvatarOf(firstToken)->rot.multiplier = first;
  entity::CursorAvatarOf(secondToken)->rot.multiplier = second;
}

// The scene beginning or loaded (163, 173): the owner scene kept, the controls set up (a local player's own scheme, its
// couch scheme for a couch cursor, and its look inversion; else the parameters' scheme), the camera of a local main
// cursor outside the frontend, the cookie cutter, the tool curve and offsets from the parameters, the appearance, the
// turbo off, a look at, the controller; a local couch cursor also has the camera follow it, sends its join event and
// tells the ui.
void OnSceneBegin(cursorInst_s* cursor) {
  app::appScene_s* scene = cursor->base.scene;
  const uint32_t key = static_cast<uint8_t>(cursor->playerKey);
  cursor->ownerScene = scene;
  player::playerInst_s* player = player::playerInstGetFromKey(key);
  const player::profileInst_s* options = player != nullptr ? player->profile.get() : nullptr;
  if (player != nullptr && util::IsLocal(cursor)) {
    // The profile's first words are the player's options: the control scheme (+8), the couch scheme (+12, 1 for the
    // basic one), the horizontal look (+16, inverted when 0) and the vertical look inversion (+20).
    const uint32_t type = cursor->couch != 0 ? (options->unknown_0C == kCouchBasic ? 1u : 0u) + kCursorControlsAdvancedCouch : options->unknown_08;
    cursorControlsInit(&cursor->controls, cursor, type);
    cursor->controls->inputs[kCursorInputPitch].inverted = options->unknown_10 == 0 ? 1u : 0u;
    cursor->controls->inputs[kCursorInputYaw].inverted = options->unknown_14;
  } else {
    cursorControlsInit(&cursor->controls, cursor, cursor->params.controlsType);
  }
  const bool local = util::IsLocal(cursor);
  if (local && !InFrontend() && cursor->couch == 0) {
    CreateCamera(cursor);
  }
  auto* cutter = static_cast<cursorCookieCutter_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(cursorCookieCutter_s))));
  cutter->blend = 0.0f;
  cutter->cursor = cursor;
  cutter->yaw = 0.0f;
  cutter->constructShape = kNoShape;
  cursorCookieCutterSetShape(cutter, kFirstShape);
  cursor->cookieCutter = cutter;
  std::memcpy(cursor->toolCurve, cursor->params.toolCurve, sizeof(cursor->toolCurve));
  cursor->toolOpenTime = cursor->params.toolOpenTime;
  cursor->offsetDistance = cursor->params.offsetDistance;
  cursor->offsetMin = cursor->params.offsetMin;
  cursor->offsetHeight = cursor->params.offsetHeight;
  cursor_meSetAppearanceForTarget(cursor, nullptr);
  cursor->boosted = 0;
  SetTokenSpin(cursor->marker, 1.0f, 1.0f);
  scene::sceneLookAt_s* lookAt = scene::sceneLookAtInsertOffset(&cursor->base.scene->lookat, nullptr, -1, nullptr);
  const int32_t couch = cursor->couch;
  cursor->lookAt = lookAt;
  // The couch cursor's pad index sign extended, the default pad as it is, as the original passes them.
  const uint32_t controller = couch != 0 ? static_cast<uint32_t>(static_cast<int32_t>(cursor->params.user)) : ui::uiSystemInstGetUserIndex();
  cursorInstSetController(cursor, controller);
  if (!util::IsLocal(cursor) || cursor->couch == 0) {
    return;
  }
  cursorCameraFollowCursor(util::SceneCursors(scene), 1);
  const uint32_t pads = pad::padInfoGetUser(cursor->controls->pad);
  // The cursor is the line's avatar, as the original passes it.
  game::gameEventSendCharacterFromTableWithArgs(kEventCouchJoin, kEventCouchJoinLine, 0, reinterpret_cast<avatarInst_s*>(cursor), 0, 1, nullptr, nullptr, kEventNoUser, pads);
  cursorUiMsg_s msg;
  obj::objMsgInit(&msg.head, kMsgCursorJoined);
  msg.cursor = cursor;
  ui::uiSystemMessageHandler(&msg);
}

// The scene ending (167): talking stopped, the target's display closed, a busy cursor freed, the cursor taken out of
// the scene's slots, a local couch cursor handing control back to the main cursor, the marker and tool told, the look
// at removed and the controls freed.
void OnSceneEnd(cursorInst_s* cursor) {
  app::appScene_s* scene = cursor->base.scene;
  cursorInstStopTalkingToTarget(cursor);
  avatarInst_s* target = cursor->target->info.avatar;
  if (target != nullptr) {
    ui::uiGameAvatarCloseDisplay(cursor, target, 1);
  }
  if (cursor->busyCount != 0) {
    cursorInstEndBusy(cursor, 1);
  }
  cursorInstAvatarRemoved(util::SceneCursors(scene), cursor);
  if (util::IsLocal(cursor) && cursor->couch != 0) {
    cursorMain_s* players = util::SceneCursors(scene);
    cursorInst_s* main = players != nullptr ? players->main.get() : nullptr;
    // Retail quirk: without a main cursor the original hands back to guest address 0 (writing at 3856 and reading on);
    // natively that would crash, so a cursor with nobody to hand back to keeps control.
    if (main != nullptr) {
      cursorInstHandBack(cursor, main);
    }
  }
  if (cursorMarker_s* marker = cursor->marker; marker != nullptr) {
    cursorMarkerEndOfScene(marker);
  }
  if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
    cursorToolRunExplodo(tool);
  }
  if (scene::sceneLookAt_s* lookAt = cursor->lookAt; lookAt != nullptr) {
    scene::sceneLookAtRemove(lookAt, scene);
    cursor->lookAt = nullptr;
  }
  if (cursor->controls != nullptr) {
    cursorControlsKill(&cursor->controls);
  }
}

// The scene demoted (181): a local cursor's pads cleared and its pad popped off the pad manager.
void OnSceneDemoted(cursorInst_s* cursor) {
  if (!util::IsLocal(cursor)) {
    return;
  }
  // Retail quirk: the controls are read without a null check here, unlike on promotion; natively missing controls
  // would crash, so there are no pads to clear then.
  if (cursor->controls != nullptr) {
    ClearPads(cursor->controls);
  }
  if (cursor->padPushed == 0) {
    return;
  }
  cursorMain_s* players = cursor->players;
  if (players->padPushed != 0) {
    pad::padManagerPop(players->pad);
    players->padPushed = 0;
  }
  cursor->padPushed = 0;
}

// The scene promoted (182): a local cursor's pads cleared, its pad pushed on the pad manager, and its controls set to
// the player's scheme again (the couch scheme with a partner cursor; else the camera's free flag and limits follow).
void OnScenePromoted(cursorInst_s* cursor) {
  if (!util::IsLocal(cursor) || cursor->controls == nullptr) {
    return;
  }
  ClearPads(cursor->controls);
  if (cursor->padPushed == 0) {
    cursorMain_s* players = cursor->players;
    if (players->padPushed == 0) {
      pad::padManagerPush(players->pad, players->padName);
      players->padPushed = 1;
    }
    cursor->padPushed = 1;
  }
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (player == nullptr) {
    return;
  }
  const player::profileInst_s* options = player->profile;
  cursorInst_s* partner = cursorInstGetPartnerCursor(cursor);
  cursorControls_s* controls = cursor->controls;
  if (partner != nullptr) {
    cursorControlsSetType(controls, (options->unknown_0C == kCouchBasic ? 1u : 0u) + kCursorControlsAdvancedCouch);
    return;
  }
  const uint32_t type = options->unknown_08;
  cursorControlsSetType(controls, type);
  cursorCamera_s* camera = cursor->camera;
  if (camera == nullptr) {
    return;
  }
  const int32_t free = type == kCursorControlsBasic ? 1 : 0;
  camera->free = free;
  if (free == 1) {
    ApplyCameraLimits(camera);
  }
}

// The avatar removed (160): forgotten as the target, the attached avatar, the crate being unpacked, by the target
// lists, as the borrowed avatar and by the area.
void OnAvatarRemoved(cursorInst_s* cursor, const scene::sceneObjMsgAvatarRemoved_s* msg) {
  if (msg->avatar == cursor->targetAvatar) {
    cursor->targetAvatar = nullptr;
  }
  if (msg->avatar == cursor->attached) {
    cursorInstAttachToAvatar(cursor, nullptr);
  }
  if (msg->avatar == cursor->crate) {
    cursor->crate = nullptr;
  }
  cursorTargetHandleSystemAvatarRemove(cursor->target, msg->avatar);
  ForgetBorrowedAction(cursor, msg->avatar);
  cursorAreaAvatarRemoved(&cursor->area, msg->avatar);
}

// cursorInstCycleCurrentTool (beta name) inlined: unless the menu lock is on, the tool in hand cycled by its type
// (stage 1 names types 1 and 5 the spade and trick stick tools, 2 and 6 the spade's types, 3 the sub types; 4 stays).
void CycleTool(cursorInst_s* cursor) {
  if (cursorInstLocksIsLockSet(cursor, kLockMenu) != 0) {
    return;
  }
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr) {
    return;
  }
  switch (tool->type) {
    case kCursorToolWateringCan:
    case kCursorToolBag:
      cursorTool_meCycleSpadeAndTrickStickTools(tool);
      break;
    case kCursorToolSpade:
    case kCursorToolTrickStick:
      cursorToolSwapSpadeType(tool);
      break;
    case kCursorToolPacket:
      cursorToolCycleSubType(tool);
      break;
    default:
      break;
  }
}

// The hot swap request (302), answered: 0 outside the shop region (for the camera tool the region before it too);
// asked to cycle (level 60) a kind in hand (or kind 2 with type 6 in hand, or kind 1 with type 5) the tool is cycled
// and 0; else whether cursor_meHotSwapTool opened the tool.
void OnHotSwapTool(cursorInst_s* cursor, support::supportPinataMsgCursorHotSwapTool_s* msg) {
  const int32_t region = garden::gardenRegionGetClosestRegionId(cursor->base.scene->game->garden, &cursor->position);
  const uint32_t kind = msg->tool;
  const bool allowed = region == kRegionShop || (static_cast<int32_t>(kind) == kCursorToolCamera && region == kRegionCameraTool);
  if (!allowed) {
    msg->answer = 0;
    return;
  }
  const uint32_t level = msg->level;
  if (level == kCycleLevel) {
    const cursorTool_s* tool = cursor->tool;
    bool cycle = ToolKind(cursor) == static_cast<int32_t>(kind);
    if (!cycle && tool != nullptr) {
      cycle = (tool->type == kCursorToolTrickStick && static_cast<int32_t>(kind) == kCursorToolSpade) || (tool->type == kCursorToolBag && static_cast<int32_t>(kind) == kCursorToolWateringCan);
    }
    if (cycle) {
      CycleTool(cursor);
      msg->answer = 0;
      return;
    }
  }
  msg->answer = cursor_meHotSwapTool(cursor, kind, level);
}

// The turbo toggled (303), outside the frontend: the rings spin by the turbo's scale while it is on, else by 1.
void OnToggleTurbo(cursorInst_s* cursor) {
  if (InFrontend()) {
    return;
  }
  cursor->boosted = cursor->boosted == 0 ? 1 : 0;
  const float second = cursor->boosted != 0 ? cursor->turboRingScale : 1.0f;
  const float first = cursor->boosted != 0 ? cursor->turboRingScale : 1.0f;
  SetTokenSpin(cursor->marker, first, second);
}

// Whether the cursor may leave what it does (660), answered: asking for the hands free, not while busy (unless
// allowed), carrying, attached to an avatar or with the fertiliser; else only not while carrying, which warns on the
// alerts bar to place the item first. Then not while the partner cursor is held by a talking animal or a held screen.
void OnMayLeave(cursorInst_s* cursor, support::supportPinataMsgProposeAlertsBarSwitch_s* msg) {
  if (msg->a != 0) {
    if (msg->b == 0 && cursorInstIsBusy(cursor) != 0) {
      msg->accepted = 0;
    }
    cursorMarker_s* marker = cursor->marker;
    if (cursorMarkerIsCarrying(marker) != 0 || cursorMarkerGetAttachedToAvatar(marker) != 0) {
      msg->accepted = 0;
    } else {
      const cursorTool_s* tool = cursor->tool;
      if (tool != nullptr && tool->type == kCursorToolFertiliser) {
        msg->accepted = 0;
      }
    }
  } else if (cursorMarkerIsCarrying(cursor->marker) != 0) {
    msg->accepted = 0;
    ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
    if (system != nullptr) {
      ui::uiXuiHandleManager_s* handles = system->handleManager;
      const ui::uiXuiHandleList_s* list = handles->lists[kAlertsBarList];
      const uint32_t handle = list != nullptr ? FirstHandle(list) : kNoHandle;
      const uint32_t object = ui::uiXuiHandleManagerGetObj(handles, handle);
      ui::IngameAlertsBar_s* bar = ui::IngameAlertsBar__GetObjectFromHandle(object);
      // The original also passes the alert's name ("placeBeforeAlert") in r4, which the warning does not read.
      // Retail quirk: without an alerts bar the original warns on guest address 0; natively that would crash, so
      // there is no warning then.
      if (bar != nullptr) {
        ui::IngameAlertsBar__AddSubjectLineWarning(bar);
      }
    }
  }
  if (msg->accepted == 0) {
    return;
  }
  const cursorInst_s* partner = cursorInstGetPartnerCursor(cursor);
  if (partner != nullptr && (partner->locks.talk != 0 || partner->locks.screen != 0)) {
    msg->accepted = 0;
  }
}

// The diggable surface modified (701): the surface monitor marked changed when the rectangle overlaps the one it
// watches.
void OnSurfaceModified(cursorInst_s* cursor, const support::supportPinataMsgDiggableSurfaceModified_s* msg) {
  cursorSurfaceMonitor_s* monitor = cursor->surfaceMonitor;
  if (monitor == nullptr) {
    return;
  }
  if (msg->x0 < monitor->highX && msg->z0 < monitor->highZ && msg->x1 > monitor->lowX && msg->z1 > monitor->lowZ) {
    monitor->changed = 1;
  }
}

// What every message the handler does not keep to itself goes on to: the camera forgets a removed avatar, the marker
// and the tool take the message, an executed place item action is answered 1, then the scene control's handler.
void PassOn(cursorInst_s* cursor, obj::objMsg_s* msg) {
  cursorCamera_s* camera = cursor->camera;
  if (camera != nullptr && msg->id == kMsgAvatarRemoved && reinterpret_cast<scene::sceneObjMsgAvatarRemoved_s*>(msg)->avatar == camera->avatar) {
    camera->avatar = nullptr;
  }
  if (cursorMarker_s* marker = cursor->marker; marker != nullptr) {
    cursorMarkerMessage(marker, msg);
  }
  if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
    tool->funcs.message(tool, msg);
  }
  if (msg->id == kMsgActionExecute) {
    auto* execute = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    const support::supportPinataActionExec_s* action = execute->action;
    if (action != nullptr && action->action == kActionPlaceItem) {
      execute->answer = 1;
    }
  }
  scene::_sceneControlObjMessageHandler(&cursor->base, msg);
}

}  // namespace

// cursor_meInstMessage(cursor, msg): the cursor's messages: the scene beginning, loading, ending, demoted and promoted,
// avatars exchanged, removed and unpacking, a new target, tools hot swapped, confiscated and downgraded, the turbo and
// birds eye toggles, whether it may leave and the surface modified. The hot swap, turbo and birds eye messages stop
// here; the others go on to the marker, the tool and the scene control's handler.
void cursor_meInstMessage(cursorInst_s* cursor, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgAvatarExchanged: {
      const auto* exchanged = reinterpret_cast<const cursorMsgAvatarExchanged_s*>(msg);
      cursorTargetHandleSystemAvatarExchange(cursor->target, exchanged->avatar, exchanged->replacement);
      break;
    }
    case kMsgAvatarRemoved:
      OnAvatarRemoved(cursor, reinterpret_cast<const scene::sceneObjMsgAvatarRemoved_s*>(msg));
      break;
    case kMsgSceneBegin:
    case kMsgSceneLoaded:
      OnSceneBegin(cursor);
      break;
    case kMsgSceneEnd:
      OnSceneEnd(cursor);
      break;
    case kMsgSceneDemoted:
      OnSceneDemoted(cursor);
      break;
    case kMsgScenePromoted:
      OnScenePromoted(cursor);
      break;
    case kMsgCursorHasNewTarget:
      cursor_meSetAppearanceForTarget(cursor, reinterpret_cast<const support::supportPinataMsgCursorHasNewTarget_s*>(msg)->target);
      break;
    case kMsgCursorHotSwapTool:
      OnHotSwapTool(cursor, reinterpret_cast<support::supportPinataMsgCursorHotSwapTool_s*>(msg));
      return;
    case kMsgCursorToggleTurbo:
      OnToggleTurbo(cursor);
      return;
    case kMsgCursorToggleBirdsEye: {
      if (cursorInstLocksIsLockSet(cursor, kLockBirdsEye) != 0) {
        return;
      }
      cursorInstToggleBirdsEyeMode(cursor, 0);
      if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
        tool->funcs.message(tool, msg);
      }
      return;
    }
    case kMsgCursorToolConfiscated: {
      const auto* confiscated = reinterpret_cast<const cursorMsgTool_s*>(msg);
      // Stage 1 passes a 1 in r5 to cursorOpenTool too, which it does not read.
      if (confiscated->taken != 0 && static_cast<int32_t>(confiscated->kind) == ToolKind(cursor) && cursor->busyCount == 0) {
        cursorOpenTool(cursor, static_cast<uint32_t>(kCursorToolCursor));
      }
      break;
    }
    case kMsgCursorToolDowngraded: {
      const auto* downgraded = reinterpret_cast<const cursorMsgTool_s*>(msg);
      if (static_cast<int32_t>(downgraded->kind) == ToolKind(cursor) && cursor->busyCount == 0) {
        cursorOpenTool(cursor, static_cast<uint32_t>(kCursorToolCursor));
        cursorOpenTool(cursor, downgraded->kind);
      }
      break;
    }
    case kMsgAvatarUnpacking: {
      avatarInst_s* avatar = reinterpret_cast<const support::supportPinataMsgSceneAvatar_s*>(msg)->avatar;
      cursorTargetHandleSystemAvatarRemove(cursor->target, avatar);
      ForgetBorrowedAction(cursor, avatar);
      break;
    }
    case kMsgCursorMayLeave:
      OnMayLeave(cursor, reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg));
      break;
    case kMsgSurfaceModified:
      OnSurfaceModified(cursor, reinterpret_cast<const support::supportPinataMsgDiggableSurfaceModified_s*>(msg));
      break;
    default:
      break;
  }
  PassOn(cursor, msg);
}
DETIP_NATIVE(sub_822C8DA8, cursor_meInstMessage);

}  // namespace detip::native::cursor
