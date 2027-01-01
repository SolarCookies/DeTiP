// cursor_inst_tick, native: the cursor instance's life (stage 1 game/cursor/cursor_inst.cpp, its second part): its
// construction from its parameters and its destruction, handing control back to the scene's main cursor, being made
// busy (hijacked) and idle again, which actions a busy cursor blocks, its tick, and its mode changes.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_area.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_cookiecutter.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_surfacemonitor.h"
#include "game/cursor/cursor_surfacemonitor_types.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/avatars/interact.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

// What construction sets: the lock list's blocks (words), the snap angle's scale (pi, 0x8216123C), the acceleration
// (0.8, 0x8204CCD0), the dead reckoning's interval (2, 0x820E6F80), and the tool it reports open before the first
// (none, level 60).
constexpr int32_t kLockListBlock = static_cast<int32_t>(sizeof(uint32_t));
constexpr int32_t kLockListGrow = 10;
constexpr float kSnapScale = std::bit_cast<float>(0x40490FDBu);
constexpr float kAcceleration = std::bit_cast<float>(0x3F4CCCCDu);
constexpr float kStartScale = 2.0f;
constexpr int32_t kInitialOpenSub = 60;

// A levelled tool's load unit as made: in use, no package, no bundle, no net sync player.
constexpr uint8_t kNoNetSyncPlayer = 0xFE;

// A mode no stage 1 code names (it only clears the tool opening time).
constexpr int32_t kCursorModeOther = 4;

// The key a cursor has until it is owned.
constexpr int8_t kNoKey = static_cast<int8_t>(0xFE);

// The ui messages: a cursor handing control back (315, +4 the cursor) and the mode menu shown (661).
constexpr uint32_t kMsgCursorReleased = 315;
constexpr uint32_t kMsgModeMenu = 661;

// The cursor message the ui system is told with (the cursor at +4).
struct cursorUiMsg_s {
  obj::objMsg_s head;
  Ptr<cursorInst_s> cursor;
};

// The handle manager's list of the scene a held screen shows (scene id 114, the manager's +456).
constexpr uint32_t kHeldScreenList = 114;
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The app scene type whose scene the store is looked for in, and the store's open interaction state (closed is -2).
constexpr int32_t kActiveSceneType = 1;
constexpr int8_t kStoreInteracting = 1;
constexpr int32_t kStoreClosed = -2;

// The scene types the destructor looks for couch cursors in (the app's scene ids).
constexpr int32_t kSceneTypes = 49;

// The ui game's can do counts a busy cursor holds (the offsets of a 248 byte set): the cursor's busy hold (+80), the
// marker's held path (+136), the mode menu's hold (+16), and the hold every one of them counts as well (+244); and the
// counts that block actions (+8 any cursor, +60 the main cursor).
constexpr uint32_t kCanDoBusy = 80;
constexpr uint32_t kCanDoHeld = 136;
constexpr uint32_t kCanDoMenu = 16;
constexpr uint32_t kCanDoAny = 244;
constexpr uint32_t kCanDoBlocked = 8;
constexpr uint32_t kCanDoBlockedLocal = 60;
constexpr int32_t kCanDoSetSingle = 1;

// The tutorial's tool for a couch cursor (the spade at level 19) while the tutorial has released the game.
constexpr uint32_t kTutorialTool = kCursorToolSpade;
constexpr uint32_t kTutorialToolSub = 19;

// The ability a fertiliser token's shop key takes (whether the cursor's player is on this box) and the size of the
// players' key table.
constexpr uint32_t kAbilityShopKey = 106;
constexpr int32_t kPlayerKeys = 9;
constexpr int32_t kNoPlayer = 12;

// The flag a mode change sets in the cursor's net sync dirty flags.
constexpr uint32_t kDirtyMode = 0x200000;

// The mind goal the pad's buttons go to an attached avatar as, and the buttons it passes (the low four).
constexpr uint32_t kButtonsPassed = 0xF;

// The marker modes that place or pick up (the first token then shows no hint).
constexpr int32_t kMarkerModePlace = 4;
constexpr int32_t kMarkerModeCarry = 13;
constexpr int32_t kMarkerModeCrate = 14;
constexpr int32_t kMarkerModeDrop = 19;

// The marker modes that carry or place, which block actions (12 to 14 and 16).
constexpr int32_t kMarkerModeBlockFirst = 12;
constexpr int32_t kMarkerModeBlockLast = 14;
constexpr int32_t kMarkerModeBlockOther = 16;

// The action a local cursor's busy locks let through for another display (attend), and what
// supportPinataMsg_Send_GetOwner answers for a carried item that blocks.
constexpr uint32_t kActionAttend = 2;
constexpr int32_t kOwnerBlocks = 15;

// Whether a tool kind lets the marker's tokens show their hint (the spade, the trick stick and none; the original's
// jump table over the kind less 1).
bool ToolShowsHint(uint32_t kind) {
  switch (kind - 1) {
    case 0:
    case 2:
    case 3:
    case kCursorModeOther:
    case 6:
      return false;
    default:
      return true;
  }
}

// The actions a busy cursor blocks (the original's jump table over the action less 1, 0 to 188).
bool BlockableAction(uint32_t action) {
  switch (action - 1) {
    case 0:
    case 1:
    case 8:
    case 18:
    case 20:
    case 25:
    case 93:
    case 151:
    case 172:
    case 187:
    case 188:
      return true;
    default:
      return false;
  }
}

// A lock word set or cleared, counted in the cursor's hold count.
void TakeLock(cursorInst_s* cursor, int32_t* lock) {
  if (*lock == 0) {
    const int32_t count = cursor->holdCount;
    *lock = 1;
    cursor->holdCount = count + 1;
  }
}

void DropLock(cursorInst_s* cursor, int32_t* lock) {
  if (*lock != 0) {
    const int32_t count = cursor->holdCount;
    *lock = 0;
    cursor->holdCount = count - 1;
  }
}

// A can do count counted down while above zero, or up.
void DecrementIfPositive(int32_t* count) {
  if (*count > 0) {
    --*count;
  }
}

void Increment(int32_t* count) {
  ++*count;
}

// The can do counts of the set of a cursor's scene (a sub garden's is the second) counted with `step`, for the main
// garden or when the single player set is in use.
template <typename Step>
void StepSceneCounts(const app::appScene_s* scene, uint32_t first, Step step) {
  const int32_t set = support::supportSceneIsThisASubGardenScene(scene);
  if (set == 0 || ui::uiGameCanDoGetCurrentSet() == kCanDoSetSingle) {
    step(ui::uiGameCanDoGetCount(set, first));
    step(ui::uiGameCanDoGetCount(set, kCanDoAny));
  }
}

// The can do counts of the set in use counted with `step` (the mode menu's hold), when it is the first or second.
template <typename Step>
void StepModeCounts(Step step) {
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    step(ui::uiGameCanDoGetCount(set, kCanDoMenu));
    step(ui::uiGameCanDoGetCount(set, kCanDoAny));
  }
}

// A marker token's effect started again (its projected texture shown, its light on, its effect started when it has a
// target), and stopped (the light off too when asked).
void TokenRestart(avatarInst_s* token) {
  entity::entityAvatarPinataCursorInst_s* ring = entity::CursorAvatarOf(token);
  ring->texture->shown = 1;
  avatarInst_s* target = ring->target.inst;
  ring->lightOn = 1;
  if (target != nullptr) {
    entity::entityAvatarPinataCursor_meStartFx(token);
  }
}

void TokenStop(avatarInst_s* token, bool reset) {
  entity::entityAvatarPinataCursorInst_s* ring = entity::CursorAvatarOf(token);
  ring->texture->shown = 0;
  if (reset) {
    ring->lightOn = 0;
  }
  entity::entityAvatarPinataCursor_meStopFx(token);
}

// Whether the tool of the marker's cursor keeps the tokens as they are (the camera tool; stage 1 calls type 7 the
// cursor tool).
bool ToolKeepsTokens(cursorMarker_s* marker) {
  const cursorTool_s* tool = cursorMarkerGetCursor(marker)->tool;
  return tool != nullptr && tool->type == kCursorToolCamera;
}

// The parts (head, handle and extra) of each spade the cursor's area shows, drawn again or hidden.
template <typename Each>
void ForEachAreaPart(cursorInst_s* cursor, Each each) {
  cursorArea_s* area = &cursor->area;
  for (uint32_t i = 0; i < area->count; ++i) {
    avatarInst_s* spade = area->vertices[i].spade;
    if (spade == nullptr) {
      continue;
    }
    entity::entityAvatarPinataSpadeParts_s* parts = &entity::SpadeOf(spade)->parts;
    for (avatarInst_s* part : {parts->head.avatar.get(), parts->handle.avatar.get(), parts->extra.avatar.get()}) {
      if (part != nullptr && part->scene != nullptr) {
        each(part);
      }
    }
  }
}

// The first handle of a handle manager's list (the scene it shows), none without a list or a handle in it.
uint32_t FirstHandle(const ui::uiXuiHandleList_s* list) {
  const ds::dsList_s* nodes = list->list;
  if (nodes == nullptr || nodes->listSize == 0) {
    return kNoHandle;
  }
  return reinterpret_cast<const ui::uiXuiHandleNode_s*>(nodes->base.get())->handle;
}

// The scene's step this frame: its time scale times DeltaTick, none while it is paused.
float SceneStep(const app::appScene_s* scene) {
  if (scene->timer.pauseTimer > 0.0f) {
    return 0.0f;
  }
  return scene->timer.scale * app::appGetDeltaTick();
}

// A target list of the cursor cleared, freed and forgotten.
void FreeTargetList(Ptr<cursorTargetList_s>* list) {
  cursorTargetListClear(*list);
  gl::glMemFree(*list);
  *list = nullptr;
}

// A camera avatar taken out of its scene with its children, unless it already waits to be deleted.
void RemoveCameraAvatar(avatarInst_s* avatar) {
  if (avatar->deleteListNode.prevPtr != nullptr) {
    return;
  }
  scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
  scene::meRemoveInst(avatar);
}

// An asset the cursor keeps the data of, closed and forgotten.
void CloseAsset(Ptr<void>* data) {
  if (*data == nullptr) {
    return;
  }
  asset::assetManCloseData(*data);
  *data = nullptr;
}

// The ui told something of the cursor.
void TellUi(uint32_t id, cursorInst_s* cursor) {
  cursorUiMsg_s msg;
  obj::objMsgInit(&msg.head, id);
  msg.cursor = cursor;
  ui::uiSystemMessageHandler(&msg);
}

}  // namespace

// cursor_meInstConstruct(cursor, params): the cursor set up from its parameters: its target list, lock list and locks,
// no keys, players, attachment, camera or controls, its speeds, suck and snap angle (the parameter times pi), its area
// cleared outside a sub garden, the parameters kept whole, its tool bundle units, its cookie cutter, the start of its
// dead reckoning, and mode 0. Returns 1.
uint32_t cursor_meInstConstruct(cursorInst_s* cursor, const cursorParams_s* params) {
  cursorTargetList_s* list = static_cast<cursorTargetList_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(cursorTargetList_s))));
  cursor->targetList = list;
  list->previous = nullptr;
  list->first = nullptr;
  cursor->targetList->max = -1;
  cursor->lockMask = 0;
  ds::dsList2ConstructX(&cursor->lockList, kLockListBlock, kLockListGrow, 0);
  gl::glMemClear1(&cursor->locks, 0, static_cast<uint32_t>(sizeof(cursorLocks_s)));
  cursor->holdCount = 0;
  cursor->targetAvatar = nullptr;
  cursor->playerKey = kNoKey;
  cursor->sessionKey = kNoKey;
  cursor->players = nullptr;
  cursor->attached = nullptr;
  cursor->camera = nullptr;
  cursor->controls = nullptr;
  cursor->speed = params->speed;
  cursor->speedScale = 1.0f;
  cursor->ease = 0.0f;
  cursor->acceleration = kAcceleration;
  cursor->boostScale = params->boostScale;
  cursor->boosted = 0;
  cursor->turboRingScale = params->turboRingScale;
  cursor->suck = params->suck;
  cursor->suckDistance = params->suckDistance;
  cursor->openKind = kCursorNoTool;
  cursor->openSub = kInitialOpenSub;
  cursor->snapAngle = params->snapAngle * kSnapScale;
  cursor->tool = nullptr;
  cursor->borrowedAvatar = nullptr;
  if (support::supportSceneIsThisASubGardenScene(params->base.__objParameters.scene) == 0) {
    gl::glMemClear1(&cursor->area, 0, static_cast<uint32_t>(sizeof(cursorArea_s)));
  }
  cursor->area.cursor = cursor;
  cursor->cookieCutter = nullptr;
  cursor->busyCount = 0;
  cursor->busyTargetMode = 0;
  cursor->positionDelta = {};
  cursor->crate = nullptr;
  cursor->repeat = 0.0f;
  cursor->patchupTask = nullptr;
  cursor->patchupData = nullptr;
  cursor->lookAt = nullptr;
  cursor->toolsOpened = 0;
  cursor->padPushed = 0;
  cursor->couch = static_cast<int32_t>(params->couch);
  cursor->released = 0;
  cursor->infoScene = -1;
  cursor->targetTicking = 0;
  cursor->removeMe = 0;
  cursor->help = 0;
  // The fields from the deflection to the help (the original clears its 60 bytes).
  uint8_t* clearFrom = reinterpret_cast<uint8_t*>(&cursor->deflect);
  gl::glMemClear1(clearFrom, 0, static_cast<uint32_t>(reinterpret_cast<uint8_t*>(&cursor->help) - clearFrom));
  if (&cursor->params != params) {
    cursor->params = *params;
  }
  for (cursorToolBundle_u& bundle : cursor->toolBundles) {
    gl::glMemClear1(&bundle, 0, static_cast<uint32_t>(sizeof(cursorToolBundle_u)));
    bundle.unit.finishedLoading = 1;
    bundle.unit.loadingBundleId = -1;
    bundle.unit.packageInfoIndex = -1;
    bundle.unit.requiredPackageId = -1;
    bundle.unit.netSyncPlayer = kNoNetSyncPlayer;
  }
  cursorCookieCutterInit(cursor);
  cursor->movementTime = 0.0f;
  cursor->startScale = kStartScale;
  // The original tests the position's address, which is never null: the start and the draw position take the
  // position.
  cursor->start = cursor->position;
  cursor->drawPos = cursor->position;
  cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
  return 1;
}
DETIP_NATIVE(sub_822C59A8, cursor_meInstConstruct);

// cursorInstHandBack(cursor, main) (name proposed): once, a cursor that took over hands control back to the scene's
// main cursor: its cookie cutter state, the held screen closed, the main controls' scheme and look inversion from the
// player's options, the marker's tokens shown again (or the main camera reset), the ui told (message 315) and a store
// in the active scene told to refresh its interaction state.
void cursorInstHandBack(cursorInst_s* cursor, cursorInst_s* main) {
  if (cursor->released != 0) {
    return;
  }
  // Stage 1 hands the cookie cutter state over: the cursor's +3848 to the main cursor's +3856, which cursor_types.h
  // names the player slot.
  main->playerSlot = cursor->cutterState;
  if (cursor->locks.screen != 0) {
    ui::uiXuiHandleManager_s* manager = ui::uiSystemInstGetXuiSystem()->handleManager;
    const ui::uiXuiHandleList_s* list = manager->lists[kHeldScreenList];
    if (list != nullptr) {
      const uint32_t handle = FirstHandle(list);
      if (handle != kNoHandle) {
        const uint32_t scene = ui::uiXuiHandleManagerGetObj(manager, handle);
        if (scene != 0) {
          ui::uiXuiSceneInterruptTransitions(scene);
          ui::uiXuiDestroyObject(scene);
        }
      }
    }
  }
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(main->playerKey));
  if (player != nullptr) {
    // The profile's first words are the player's options: the control scheme (+8), the horizontal look (+16, inverted
    // when 0) and the vertical look inversion (+20).
    const player::profileInst_s* options = player->profile;
    cursorControlsSetType(main->controls, options->unknown_08);
    main->controls->inputs[kCursorInputPitch].inverted = options->unknown_10 == 0 ? 1u : 0u;
    main->controls->inputs[kCursorInputYaw].inverted = options->unknown_14;
    player->syncedFlag = 0;
  }
  if (cursor->locks.hijacked == 0) {
    cursorCamera_s* camera = main->couch != 0 ? cursorInstGetPartnerCursor(main)->camera.get() : main->camera.get();
    cursorCameraResetDefaultCamera(camera, 0, cursor->removeMe == 0 ? 1u : 0u);
  } else {
    cursorMarker_s* marker = cursor->marker;
    if (*cursorMarkerGetHolding(marker) != 0) {
      if (!ToolKeepsTokens(marker) && *cursorMarkerGetHolding(marker) != 0) {
        TokenRestart(cursorMarkerGetWedge(marker, 0));
        TokenRestart(cursorMarkerGetWedge(marker, 1));
        ui::uiGameCanDoReleaseForScene88(cursorMarkerGetCursor(marker)->base.scene);
        *cursorMarkerGetHeldNode(marker) = 0;
        *cursorMarkerGetHolding(marker) = 0;
      }
    }
  }
  cursor->released = 1;
  TellUi(kMsgCursorReleased, cursor);
  // Retail quirk: without an active scene (or its game workspace and garden) the original reads the scene's fields at
  // guest address 0 and on; natively that would crash, so there is no store to tell then.
  app::appScene_s* scene = app::appSceneGetSceneInState(kActiveSceneType);
  if (scene == nullptr || scene->game == nullptr || scene->game->garden == nullptr) {
    return;
  }
  auto* store = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataStoreInst_s*>(scene->game->garden->store.get());
  if (store == nullptr || store->interactionState != kStoreInteracting) {
    return;
  }
  entity::scenecontrol::entitySceneControlPinataStoreSetInteractionState(kStoreClosed);
  entity::scenecontrol::entitySceneControlPinataStoreTakeBackAllOnSale();
}
DETIP_NATIVE(sub_822C5CA0, cursorInstHandBack);

// cursor_meInstDestruct(cursor): the cursor taken down: its crate let go, its game id task removed, taken out of the
// scene's slots; a local couch cursor leaves the live session when no scene has a couch cursor any more, and hands
// control back to the main cursor; then its marker, controls, tool, target lists, camera avatars, surface monitor,
// cookie cutter, area and tool bundles are freed.
void cursor_meInstDestruct(cursorInst_s* cursor) {
  cursorMarkerCrateRelease(cursor);
  // The patch up tasks are matched by their context, the cursor itself.
  game::meGameIdPatchupRemoveTaskThorough(reinterpret_cast<avatarInst_s*>(cursor));
  app::appScene_s* scene = cursor->ownerScene;
  cursor->base.scene = scene;
  cursorInstAvatarRemoved(util::SceneCursors(scene), cursor);
  if (cursor->couch != 0 && util::IsLocal(cursor)) {
    uint32_t couches = 0;
    for (int32_t type = 0; type < kSceneTypes; ++type) {
      app::appScene_s* other = app::appSceneGetSceneInState(type);
      if (other == nullptr) {
        continue;
      }
      if (util::SceneCursors(other)->couch != nullptr) {
        ++couches;
      }
    }
    if (couches == 0 && live::liveSessionInstIsActive(0) != 0) {
      live::liveSessionInstRemoveBox(live::liveSessionsGetByKey(0), static_cast<uint8_t>(cursor->sessionKey));
    }
    if (scene != nullptr) {
      cursorInst_s* main = util::SceneCursors(scene)->main;
      if (main != nullptr) {
        cursorInstHandBack(cursor, main);
      }
    }
  }
  if (cursor->marker != nullptr) {
    cursorMarkerKill(&cursor->marker);
  }
  if (cursor->controls != nullptr) {
    cursorControlsKill(&cursor->controls);
  }
  cursor->base.scene = nullptr;
  if (cursor->tool != nullptr) {
    cursorToolKill(&cursor->tool, 0);
  }
  if (cursor->target != nullptr) {
    FreeTargetList(&cursor->target->candidates);
    FreeTargetList(&cursor->target->excluded);
    FreeTargetList(&cursor->target->toolList);
    gl::glMemFree(cursor->target);
    cursor->target = nullptr;
  }
  if (cursor->camera != nullptr) {
    // Retail quirk: the camera's target avatar (+12) is read without a null check; natively a missing one would crash,
    // so it is skipped.
    if (cursor->camera->target != nullptr) {
      RemoveCameraAvatar(cursor->camera->target);
    }
    avatarInst_s* subject = cursor->camera->avatar;
    if (subject != nullptr) {
      RemoveCameraAvatar(subject);
    }
    gl::glMemFree(cursor->camera);
    cursor->camera = nullptr;
  }
  if (cursor->surfaceMonitor != nullptr) {
    gl::glMemFree(cursor->surfaceMonitor->grid);
    cursor->surfaceMonitor->grid = nullptr;
    gl::glMemFree(cursor->surfaceMonitor);
    cursor->surfaceMonitor = nullptr;
  }
  if (cursor->cookieCutter != nullptr) {
    gl::glMemFree(cursor->cookieCutter);
    cursor->cookieCutter = nullptr;
  }
  FreeTargetList(&cursor->targetList);
  void* cells = cursor->cutterCells;
  cursor->cutterState = 0;
  cursor->cutterCellsLeft = 0;
  if (cells != nullptr) {
    gl::glMemFree(cells);
    cursor->cutterCells = nullptr;
  }
  CloseAsset(&cursor->cutterShapeData);
  CloseAsset(&cursor->cutterOutlineData);
  if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
    cursorAreaClear(&cursor->area);
  }
  ds::dsList2Destruct(&cursor->lockList);
  for (cursorToolBundle_u& bundle : cursor->toolBundles) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&bundle.unit);
  }
}
DETIP_NATIVE(sub_822C5EE8, cursor_meInstDestruct);

namespace {

// The cursor given back from its last busy count: the hijack's lock is dropped, the tool lets go of the avatar it
// held, the marker's tokens restart (unless the tool keeps them) and its path is let go. Unless forced, the area's
// spade parts are drawn again, the target's mode restored, and in the active scene the bag's targets ticked and the
// target's display shown. A local cursor also counts its can do holds down and its pad's rumble user up.
void GiveBack(cursorInst_s* cursor, uint32_t force) {
  DropLock(cursor, &cursor->locks.hijack);
  cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->held != 0) {
    avatarInst_s* avatar = tool->avatar;
    tool->held = 0;
    if (avatar != nullptr && tool->avatarPlaced != 0) {
      avatar::avatarDrawAddToLists(avatar, tool->cursor->base.scene);
    }
    tool->funcs.setEnabled(tool, static_cast<uint32_t>(tool->held));
  }
  cursorMarker_s* marker = cursor->marker;
  if (!ToolKeepsTokens(marker) && *cursorMarkerGetHolding(marker) != 0) {
    TokenRestart(cursorMarkerGetWedge(marker, 0));
    TokenRestart(cursorMarkerGetWedge(marker, 1));
    ui::uiGameCanDoReleaseForScene88(cursorMarkerGetCursor(marker)->base.scene);
    *cursorMarkerGetHeldNode(marker) = 0;
    *cursorMarkerGetHolding(marker) = 0;
  }
  if (force == 0) {
    ForEachAreaPart(cursor, [](avatarInst_s* part) { avatar::avatarDrawAddToLists(part, part->scene); });
    if (cursor->busyTargetMode != 0) {
      cursorTarget_s* target = cursor->target;
      cursorTargetSetMode(target, static_cast<uint32_t>(target->previousMode));
      cursor->busyTargetMode = 0;
    }
    if (cursor->base.scene == app::appSceneGetActiveScene()) {
      cursorToolBagTickTargets(cursor->target);
      avatarInst_s* display = cursor->target->info.avatar;
      if (display != nullptr) {
        ui::uiGameAvatarShowDisplay(cursor, display);
      }
    }
  }
  if (util::IsLocal(cursor)) {
    StepSceneCounts(cursor->base.scene, kCanDoBusy, DecrementIfPositive);
    const uint32_t controller = pad::padInfoGetUser(cursor->controls->pad);
    if (pad::padHardwareRumbleGetLocked() == 0) {
      uint32_t* users = pad::padHardwareRumbleGetControllerUsers(controller);
      ++*users;
    }
  }
}

}  // namespace

// cursorInstEndBusy(cursor, force): one busy count of the cursor let go; on the last (or any when forced) the cursor is
// given back (GiveBack above). Returns 1, or 0 when it was not its last count.
uint32_t cursorInstEndBusy(cursorInst_s* cursor, uint32_t force) {
  uint32_t result = 0;
  if (cursor->busyCount == 1 || force != 0) {
    GiveBack(cursor, force);
    result = 1;
  }
  --cursor->busyCount;
  return result;
}
DETIP_NATIVE(sub_822CABC8, cursorInstEndBusy);

// cursorInstUnhijackInlined(cursor): the cursor given back on its last hold, as the alerts, the alerts bar and the
// mating scene inline cursorInstEndBusy's work (stage 1 ui_xui_support_cursorhold.h GiveBack); the caller counts the
// hold down itself. Native only.
void cursorInstUnhijackInlined(cursorInst_s* cursor) {
  GiveBack(cursor, 0);
}

// cursorInstHijack(cursor, resetTokens, unused, keepTarget, quiet): the cursor taken over by something else (a
// cutscene, a menu) and made busy: out of birds eye unless quiet, its tool tasks stopped, its tool's held avatar hidden
// and held, its target's mode cleared (the talking lock let go) unless the target is kept, the display closed, the
// marker's tokens stopped and its path held (counting the can do holds), the area's spade parts hidden and the hijack's
// lock taken. A local cursor also counts its can do holds up and lets go of its pad's rumble.
void cursorInstHijack(cursorInst_s* cursor, uint32_t resetTokens, [[maybe_unused]] uint32_t unused, uint32_t keepTarget, uint32_t quiet) {
  if (quiet == 0) {
    if (cursor->mode == kCursorModeBirdsEye || cursor->mode == kCursorModeBirdsEyeZoomed) {
      cursorInstToggleBirdsEyeMode(cursor, keepTarget);
    }
  }
  const int32_t couch = cursor->couch;
  support::supportPinataMsg_Send_CursorToolStopTasks(couch == 0 ? 1u : 0u, static_cast<uint32_t>(couch));
  cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->held != 1) {
    avatarInst_s* avatar = tool->avatar;
    tool->held = 1;
    if (avatar != nullptr && tool->avatarPlaced != 0) {
      avatar::avatarDrawRemoveFromLists(avatar, 0);
    }
    tool->funcs.setEnabled(tool, static_cast<uint32_t>(tool->held));
  }
  const int32_t clearTarget = keepTarget == 0 ? 1 : 0;
  cursor->busyTargetMode = clearTarget;
  if (clearTarget != 0) {
    // cursorTargetSetMode(target, 0) inlined by the original.
    cursorTargetSetMode(cursor->target, kCursorTargetModeNone);
  }
  avatarInst_s* display = cursor->target->info.avatar;
  if (display != nullptr) {
    ui::uiGameAvatarCloseDisplay(cursor, display, 1);
  }
  cursorMarker_s* marker = cursor->marker;
  if (!ToolKeepsTokens(marker) && *cursorMarkerGetHolding(marker) != 1) {
    const bool reset = resetTokens != 0;
    TokenStop(cursorMarkerGetWedge(marker, 0), reset);
    TokenStop(cursorMarkerGetWedge(marker, 1), reset);
    StepSceneCounts(cursorMarkerGetCursor(marker)->base.scene, kCanDoHeld, Increment);
    *cursorMarkerGetHeldNode(marker) = 1;
    *cursorMarkerGetHolding(marker) = 1;
  }
  ForEachAreaPart(cursor, [](avatarInst_s* part) { avatar::avatarDrawRemoveFromLists(part, 0); });
  TakeLock(cursor, &cursor->locks.hijack);
  if (util::IsLocal(cursor)) {
    StepSceneCounts(cursor->base.scene, kCanDoBusy, Increment);
    const uint32_t controller = pad::padInfoGetUser(cursor->controls->pad);
    if (pad::padHardwareRumbleGetLocked() == 0) {
      uint32_t* users = pad::padHardwareRumbleGetControllerUsers(controller);
      const uint32_t left = *users - 1;
      *users = left;
      if (left == 0) {
        float* power = pad::padHardwareRumbleGetControllerPower(controller);
        power[0] = 0.0f;
        power[1] = 0.0f;
      }
    }
  }
  ++cursor->busyCount;
}
DETIP_NATIVE(sub_822CA860, cursorInstHijack);

// cursorInstIsActionBlocked(cursor, source, action, display): whether the cursor blocks one of the actions a pinata
// offers (1, 2, 9, 19, 21, 26, 94, 152, 173, 188 and 189). A cursor held by a lock does, except a main cursor's attend
// action (2) for a display other than the source's; so does a cursor whose marker is carrying or placing (modes 12 to
// 14 and 16), the can do set's block count, for a main cursor its own block count, and a carried item of owner 15.
uint32_t cursorInstIsActionBlocked(cursorInst_s* cursor, cursorInst_s* source, uint32_t action, avatarInst_s* display) {
  if (!BlockableAction(action)) {
    return 0;
  }
  const cursorLocks_s& locks = cursor->locks;
  const bool locked = locks.talk != 0 || locks.screen != 0 || locks.wateredAnimal != 0 || locks.animal != 0 || locks.busy != 0;
  if (locked && !(action == kActionAttend && cursor->couch == 0 && display != source->target->info.avatar)) {
    return 1;
  }
  cursorMarker_s* marker = cursor->marker;
  const int32_t mode = cursorMarkerGetMode(marker);
  if ((mode >= kMarkerModeBlockFirst && mode <= kMarkerModeBlockLast) || mode == kMarkerModeBlockOther) {
    return 1;
  }
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (*ui::uiGameCanDoGetCount(set, kCanDoBlocked) > 0) {
    return 1;
  }
  if (cursor->couch != 0) {
    return 0;
  }
  if (*ui::uiGameCanDoGetCount(set, kCanDoBlockedLocal) > 0) {
    return 1;
  }
  avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
  if (picked == nullptr) {
    return 0;
  }
  return support::supportPinataMsg_Send_GetOwner(picked) == kOwnerBlocks ? 1u : 0u;
}
DETIP_NATIVE(sub_822CB6D8, cursorInstIsActionBlocked);

// cursor_meInstTick(cursor): the cursor's tick. A cursor marked for removal is removed. The default tool is opened on
// the first tick (the tutorial's spade for a couch cursor once the tutorial has released the game). The tool, controls,
// menus and movement are ticked and the cursor placed; then the targets (when not busy), the surface under it, the
// marker, the tool, the look at (a local cursor) and the mode's own tick: opening or closing the tool, or passing the
// pad on to the avatar the cursor is attached to. The marker's tokens show their hint while the cursor moves freely
// with a hinting tool and nothing is being picked up. Then the cookie cutter, the net sync and the cursor's clock, and
// the position's change this tick.
void cursor_meInstTick(cursorInst_s* cursor) {
  if (cursor->controls == nullptr) {
    return;
  }
  if (cursor->removeMe != 0) {
    scene::sceneControlRemoveInst(&cursor->base);
    return;
  }
  const ml::mlVec old = cursor->position;
  if (cursor->toolsOpened == 0) {
    uint32_t kind = cursor->params.defaultTool;
    uint32_t sub = cursor->params.defaultToolSub;
    if (ui::uiTutorialGetReleased() != 0 && cursor->couch != 0) {
      kind = kTutorialTool;
      sub = kTutorialToolSub;
    }
    cursorInstOpenToolEx(cursor, kind, sub, 1, nullptr, 0);
    cursor->toolsOpened = 1;
  }
  if (cursor->mode > kCursorModeIdle && cursor->mode <= kCursorModeOpeningTool) {
    cursorTool_s* tool = cursor->tool;
    tool->funcs.preCursorTick(tool);
  }
  if (cursorControls_s* controls = cursor->controls; controls != nullptr) {
    cursorControlsTick(controls);
    cursorInstTickMenus(cursor);
    meTickMovement(cursor);
  }
  cursorInstSetPosAndRot(cursor, &cursor->position, &cursor->rotation, 0);
  if (cursor->busyCount == 0) {
    cursorTargetTick(cursor->target);
  }
  modding::avatars::TickCursor(cursor);  // native only: a mod's avatar it's on
  if (cursorSurfaceMonitor_s* monitor = cursor->surfaceMonitor; monitor != nullptr) {
    if (cursor->moved != 0 || monitor->changed != 0) {
      cursorSurfaceMonitorNotifyPosChange(monitor, &cursor->position, monitor->changed);
    }
  }
  if (cursorMarker_s* marker = cursor->marker; marker != nullptr) {
    cursorMarkerTick(marker);
  }
  if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
    cursorToolTick(tool);
  }
  if (util::IsLocal(cursor)) {
    meLookAtTick(cursor);
  }
  const int32_t mode = cursor->mode;
  if (mode > kCursorModeIdle) {
    if (mode <= kCursorModeOpeningTool) {
      cursorTool_s* tool = cursor->tool;
      tool->funcs.tick(tool);
      cursor_meTickToolOpeningClosing(cursor);
    } else if (mode == kCursorModeHeadCam && cursor->attached != nullptr) {
      // The pad passed on to the attached avatar's mind: its two sticks turned to the main camera's view and its
      // buttons.
      actor::actorMindInst_s* mind = actor::ActorOf(cursor->attached)->mind;
      pad::padInfo_s* pad = cursor->controls->pad;
      const float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
      float first[2] = {sticks[0], sticks[1]};
      const uint32_t buttons = pad::padInfoGetCurrentFrameButtonsDown(pad) & kButtonsPassed;
      float second[2] = {sticks[2], sticks[3]};
      const ml::mlVec* view = &cam::camMainGetWorkspace()->dirVec;
      support::supportPadTranslateStickInputToBeCameraRelative(first, view);
      support::supportPadTranslateStickInputToBeCameraRelative(second, view);
      if (buttons != 0) {
        actor::actorMindGoal_s* goal = actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_SimulateButtonPressWithAbort);
        reinterpret_cast<actor::actorMindGoal_SimulateButtonPressWithAbort_s*>(goal)->extra.buttons = static_cast<int32_t>(buttons);
      }
      // Stage 1 passes a 1 in r6 too, which the goal does not read.
      support::supportActorMindGoalAdd_SetActorPadSticksX(mind, first, second);
    }
  }
  const cursorTool_s* tool = cursor->tool;
  const bool hintingTool = ToolShowsHint(tool != nullptr ? static_cast<uint32_t>(tool->type) : static_cast<uint32_t>(kCursorNoTool));
  if (cursor->marker != nullptr) {
    bool free = false;
    if (cursor->moved != 0 && hintingTool) {
      free = cursorInstIsBusy(cursor) == 0;
    }
    cursorMarker_s* marker = cursor->marker;
    bool picking = false;
    if (marker != nullptr) {
      auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(cursorMarkerGetActiveToken(marker)->_teamData.get());
      picking = juice != nullptr && pinatajuice::pinatajuiceGetPickingUp(juice) != nullptr;
    }
    const uint32_t show = !picking && free ? 1u : 0u;
    const int32_t markerMode = cursorMarkerGetMode(marker);
    const bool placing = markerMode == kMarkerModePlace || markerMode == kMarkerModeCarry || markerMode == kMarkerModeCrate || markerMode == kMarkerModeDrop;
    entity::CursorAvatarOf(cursorMarkerGetWedge(marker, 0))->sizeToDefault = placing ? 0u : show;
    entity::CursorAvatarOf(cursorMarkerGetWedge(marker, 1))->sizeToDefault = show;
  }
  // The original passes the camera as the cutter's turn flag: the areas turn with the view while there is a camera.
  cursorCookieCutterTick(cursor->cookieCutter, cursor->camera != nullptr ? 1u : 0u);
  cursorCookieCutterTickCells(cursor, SceneStep(cursor->base.scene));
  cursorNetSyncInstTick(cursor);
  app::appScene_s* scene = cursor->base.scene;
  cursor->base.clock += SceneStep(scene);
  obj::objNetSyncTick(&cursor->base.objInstance, scene);
  cursor->positionDelta = cursor->position - old;
}
DETIP_NATIVE(sub_822C8688, cursor_meInstTick);

// cursor_meSetCursorMode(cursor, mode, a): the cursor's mode changed. Leaving the old one: the tool told it is open
// (mode 2), the menu lock dropped and the camera reset (modes 5 and 7, a boundary mode left unless going between them)
// with the target's mode restored, or the boundary mode left (mode 6, which goes to mode 1 unless going to 7).
// Entering the new one: the tool opening time cleared (0, 3, 4), the mode menu shown (1), the tool asked for opened (2,
// a fertiliser token's shop key ability set by whether the player is on this box), the menu lock taken with the camera
// watching the scene's background and the target's mode cleared (5, 7 after its boundary mode), or the targets ticked
// in boundary mode (6).
void cursor_meSetCursorMode(cursorInst_s* cursor, uint32_t mode, uint32_t a) {
  cursor->wantedMode = static_cast<int32_t>(mode);
  cursor->base.objInstance._netsync.actualDirtyFlags |= kDirtyMode;
  switch (cursor->mode) {
    case kCursorModeOpeningTool: {
      if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
        tool->funcs.setOpenClose(tool, 1.0f, 1.0f);
      }
      cursorInstSetToolAbility(cursor, 1);
      break;
    }
    case kCursorModeBirdsEye:
    case kCursorModeBirdsEyeZoomed:
      if (cursor->mode == kCursorModeBirdsEyeZoomed && static_cast<int32_t>(mode) != kCursorModeBoundary) {
        meSetBoundaryMode(cursor, 1);
      }
      DropLock(cursor, &cursor->locks.menu);
      if (cursorInst_s* partner = cursorInstGetPartnerCursor(cursor); partner != nullptr) {
        DropLock(partner, &partner->locks.menu);
      }
      if (cursorCamera_s* camera = cursor->camera; camera != nullptr) {
        cursorCameraResetDefaultCamera(camera, 0, a);
        pad::padHardwareRumbleCameraHeld() = 0;
      }
      if (util::IsLocal(cursor)) {
        StepModeCounts(DecrementIfPositive);
        cursorTarget_s* target = cursor->target;
        cursorTargetSetMode(target, static_cast<uint32_t>(target->previousMode));
        cursorInstSetToolAbility(cursor, 1);
      }
      break;
    case kCursorModeBoundary:
      if (static_cast<int32_t>(mode) != kCursorModeBirdsEyeZoomed) {
        cursor->wantedMode = kCursorModeTool;
        meSetBoundaryMode(cursor, 1);
        cursorToolBagTickTargets(cursor->target);
      }
      break;
    default:
      break;
  }
  const int32_t next = cursor->wantedMode;
  cursor->mode = next;
  switch (next) {
    case kCursorModeIdle:
    case kCursorModeHeadCam:
    case kCursorModeOther:
      cursor->toolTime = 0.0f;
      return;
    case kCursorModeTool: {
      cursor->toolTime = 0.0f;
      cursorToolBagTickTargets(cursor->target);
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgModeMenu);
      ui::uiSystemMessageHandler(&msg);
      return;
    }
    case kCursorModeOpeningTool: {
      cursorMarker_s* marker = cursor->marker;
      const int32_t kind = cursor->nextKind;
      const int32_t sub = cursor->nextSub;
      if (marker != nullptr) {
        cursorMarkerRecoil(marker, 1, 0);
      }
      if (cursor->tool != nullptr) {
        cursorToolKill(&cursor->tool, 0);
        cursor->tool = nullptr;
      }
      cursorToolInit(&cursor->tool, static_cast<uint32_t>(kind), static_cast<uint32_t>(sub), cursor, cursor->toolData);
      if (void* data = cursor->toolData; data != nullptr) {
        gl::glMemFree(data);
        cursor->toolData = nullptr;
      }
      cursor->openKind = kind;
      cursor->openSub = sub;
      // Stage 1 names kind 4 the shop: the fertiliser, whose token's shop key ability says whether the player is on
      // this box.
      if (kind == kCursorToolFertiliser && marker != nullptr && cursorMarkerGetActiveToken(marker) != nullptr) {
        const int8_t key = cursor->sessionKey;
        const int8_t* keys = player::playerMainGetKeys();
        int32_t player = 0;
        while (keys[player] != key) {
          if (++player >= kPlayerKeys) {
            player = kNoPlayer;
            break;
          }
        }
        const uint32_t local = player != kNoPlayer ? 1u : 0u;
        support::supportPinataMsg_Send_AbilityModify(cursorMarkerGetActiveToken(marker), kAbilityShopKey, local);
      }
      if (cursor->params.inGarden != 0) {
        cursor->params.inGarden = 0;
        cursor->toolTime = 0.0f;
      } else {
        cursor->toolTime = cursor->toolOpenTime;
      }
      cursorInstSetToolAbility(cursor, 0);
      return;
    }
    case kCursorModeBirdsEyeZoomed:
    case kCursorModeBirdsEye: {
      if (next == kCursorModeBirdsEyeZoomed) {
        meSetBoundaryMode(cursor, 0);
      }
      support::supportPinataMsg_Send_CursorToolStopTasks(1, 1);
      TakeLock(cursor, &cursor->locks.menu);
      if (cursorInst_s* partner = cursorInstGetPartnerCursor(cursor); partner != nullptr) {
        TakeLock(partner, &partner->locks.menu);
      }
      if (cursorCamera_s* camera = cursor->camera; camera != nullptr) {
        // The camera avatar watches the scene's background (its +1644 less 2400, which the original takes as it is).
        avatarInst_s* subject = camera->avatar;
        obj::objInst_s* cameron = subject != nullptr ? &subject->objectInstance : nullptr;
        support::supportCameronWatchAvatar(cameron, app::appSceneGetFirstBackground(cursor->base.scene), 0, -1.0f);
        pad::padHardwareRumbleCameraHeld() = 1;
      }
      if (!util::IsLocal(cursor)) {
        return;
      }
      StepModeCounts(Increment);
      // cursorTargetSetMode(target, 0) inlined by the original.
      cursorTargetSetMode(cursor->target, kCursorTargetModeNone);
      meFillTargetInfoStructureEx(cursor->target, nullptr, nullptr, 1, 0);
      cursorInstSetToolAbility(cursor, 0);
      return;
    }
    case kCursorModeBoundary:
      meSetBoundaryMode(cursor, 0);
      cursor->targetTicking = 1;
      cursorToolBagTickTargets(cursor->target);
      cursor->targetTicking = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822CA210, cursor_meSetCursorMode);

}  // namespace detip::native::cursor
