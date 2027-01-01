// cursor_inst, native: the cursor instance (cursorInst_s), its first part: its size and class table, its parts set up,
// whether the default cursor is open, the boundary and control modes, the head cam, talking, attaching to an avatar,
// closing the tool, the help, the tool ability, the avatar interface action it borrows and the callouts it runs, an
// avatar removed, the idle test, the birds eye toggle and the bait actions; keeping it in the garden and its offset,
// the busy test, the target change, the tools it opens, hot swaps and ticks open, its owner, the stick's movement, its
// partner, its level tools, look at and controller, its appearance and draw (stage 1 game/cursor/cursor_inst.cpp, up
// to cursor_meInstDraw). The rest of stage 1's file is in cursor_inst_tick.cpp, cursor_inst_move.cpp and
// cursor_inst_message.cpp.
//
// Stage 1 calls tool type 7 "the cursor tool"; the guest's tool tables name type 0 Cursor and 7 Camera, so the tests
// here use kCursorToolCamera where stage 1 tests 7 and keep its meaning in the comments.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_movement.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_colours.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_inst_pending.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_surfacemonitor.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_packet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/hit/hit_types.h"
#include "game/modding/packets/packet_choice.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_region.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_spline.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
// The cursor class's def id in the object factory's table (objDef "cursor").
constexpr int32_t kDefIdCursor = 113;

// The ability the cursor tool's state is sent as (supportPinataMsg_Send_AbilityModify), and the boundary abilities.
constexpr uint32_t kAbilityCursorTool = 194;
constexpr uint32_t kAbilityBoundaryA = 207;
constexpr uint32_t kAbilityBoundaryB = 208;
constexpr uint32_t kAbilityBoundaryC = 209;
constexpr uint32_t kAbilityBoundaryD = 211;

// The pinata tag classes the cursor tests (avatarInst_s._pinata.tagClass): an animal, a player's avatar, a trap and a
// crate.
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassPlayer = 2;
constexpr int32_t kTagClassTrap = 43;
constexpr int32_t kTagClassCrate = 46;

// The class type the star menu keeps the cursor on (util::TagClassType).
constexpr int32_t kTagClassTypeStarMenu = 3;

// The bag tool's bait level (its sub type) and the interface actions it puts on the button menu.
constexpr int32_t kBagLevelBait = 41;
constexpr uint32_t kActionBaitTrap = 175;
constexpr uint32_t kActionBaitGroupTwo = 174;
constexpr uint32_t kActionCarryDrop = 100;
constexpr uint32_t kActionCarryBait = 102;
constexpr uint32_t kGroupCarry = 10;

// The garden region of the shop, and the callouts a cursor's token runs on leaving and entering birds eye.
constexpr int32_t kRegionShop = 3;
constexpr int32_t kCalloutBirdsEyeOut = 15;
constexpr int32_t kCalloutBirdsEyeIn = 16;

// The marker's modes the cursor tests (cursorMarkerGetMode).
constexpr int32_t kMarkerModeIdle = 1;
constexpr int32_t kMarkerModeFree = 4;
constexpr int32_t kMarkerModeHeadCam = 6;
constexpr int32_t kMarkerModeHelp = 7;
constexpr int32_t kMarkerModeAccessory = 8;
constexpr int32_t kMarkerModeAccessoryShown = 14;
constexpr int32_t kMarkerModeCrate = 19;

// The marker's help mode while it uses the cursor's interact radius.
constexpr int32_t kMarkerHelpTalking = 3;

// The head cam marker mode's second argument.
constexpr uint32_t kHeadCamMarkerArg = 9;

// The menu lock bit (cursorInstLocksIsLockSet), the tool sub type from which the player's level of the tool is asked,
// and the two spade modes in which a couch cursor's wedges keep the spade's own colours.
constexpr uint32_t kLockMenu = 2048;
constexpr int32_t kSubFromPlayerLevel = 60;
constexpr int32_t kSpadeModeOwnLookA = 16;
constexpr int32_t kSpadeModeOwnLookB = 29;

// The can do set's hold count the idle test reads (stage 1: the tutorial step's count).
constexpr uint32_t kCanDoIdleCount = 88;

// The interface action an action query fills (16 bytes): the action (+0) and whether it is set (+12).
constexpr int kInterfaceActionWords = 4;
constexpr int kInterfaceActionValue = 0;
constexpr int kInterfaceActionSet = 3;

// The floats the original loads from its constant pool.
constexpr float kHitFromHeight = 41.0f;            // 0x8216173C
constexpr float kHitToHeight = -31.0f;             // 0x82161740
constexpr float kSurfaceFloor = -3.0f;             // 0x821611BC
constexpr float kToolCurveFloor = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4, 0.01
constexpr float kPathRadius = 20.0f;               // 0x8215C718
constexpr float kPathHeight = 100.0f;              // 0x8215C72C

// The no tool appearance's asset name (0x8212B48C) and the room the original copies it into.
constexpr const char* kNoToolAppearance = "aid_misc_pinata_cursor_marker_appearance_notool";
constexpr uint32_t kAppearanceNameSize = 128;

// The cursor class's table (0x83EE3880) and whether cursorClassFuncInit has filled it (the byte at 0x83EE3940).
struct CursorClassTable {
  scene::sceneControlObjFunc_s* funcs;
  bool ready;
};

CursorClassTable& CursorFuncs() {
  static CursorClassTable table{New<scene::sceneControlObjFunc_s>(), false};
  return table;
}

// The cursor's functions in the class table's slot types. The constructor takes no load flag; the message handler
// returns nothing, so its slot answers 0.
cursorInst_s* AsCursor(obj::objInst_s* inst) {
  return reinterpret_cast<cursorInst_s*>(inst);
}

cursorInst_s* AsCursor(scene::sceneControlObjInst_s* inst) {
  return reinterpret_cast<cursorInst_s*>(inst);
}

int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(cursor_meInstConstruct(AsCursor(inst), reinterpret_cast<const cursorParams_s*>(params)));
}

void Destruct(obj::objInst_s* inst) {
  cursor_meInstDestruct(AsCursor(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  cursor_meInstMessage(AsCursor(inst), msg);
  return 0;
}

void Tick(scene::sceneControlObjInst_s* inst) {
  cursor_meInstTick(AsCursor(inst));
}

void Draw(scene::sceneControlObjInst_s* inst, uint32_t drawParams) {
  cursor_meInstDraw(AsCursor(inst), drawParams);
}

// A net sync set of the class table filled.
void SetNetSync(obj::objNetSyncFunctionSet_s& set, obj::objNetSyncPackFunc pack, obj::objNetSyncUnpackFunc unpack, obj::objNetSyncGetSizeFunc getSize, obj::objNetSyncGetParamsSizeFunc getParamsSize, obj::objNetSyncExecuteFunc execute) {
  set.netSyncPackGeneric = pack;
  set.netSyncUnpackGeneric = unpack;
  set.netSyncGetGenericSize = getSize;
  set.netSyncGetGenericParamsSize = getParamsSize;
  set.netSyncGenericExecute = execute;
}

// The garden of the cursor's scene.
garden::gardenMain_s* GardenOf(const cursorInst_s* cursor) {
  return cursor->base.scene->game->garden;
}

// The camera a cursor shows through: a couch cursor's partner's.
cursorCamera_s* CameraOf(cursorInst_s* cursor) {
  return cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor)->camera : cursor->camera;
}

// Whether the tool is in hand and of the type.
bool ToolIs(const cursorTool_s* tool, int32_t type) {
  return tool != nullptr && tool->type == type;
}

// The ring size of a cursor avatar (a marker's token or wedge).
float RingSize(avatarInst_s* token) {
  return entity::CursorAvatarOf(token)->size.current;
}

// The action group of the button menu panel of the cursor's role (the main cursor's or the couch cursor's).
uint32_t ButtonMenuGroup(ui::XuiButtonMenuProxy_s* proxy, uint32_t couch) {
  ui::uiXuiHandleManager_s* manager = ui::uiXuiSystemGetHandleManager(ui::uiButtonMenuProxyGetXuiSystem(proxy));
  ui::uiButtonMenu_s* menu = ui::uiButtonMenuGetObjectFromHandle(ui::uiXuiHandleManagerGetObj(manager, ui::uiButtonMenuProxyGetHandle(proxy)));
  return ui::uiButtonMenuPanelGetGroup(ui::uiButtonMenuGetPanel(menu, couch != 0 ? 1u : 0u));
}

// The scene's step this frame: its time scale times DeltaTick, none while it is paused (a NaN pause steps too).
float SceneStep(const app::appScene_s* scene) {
  if (scene->timer.pauseTimer > 0.0f) {
    return 0.0f;
  }
  return scene->timer.scale * app::appGetDeltaTick();
}

// A value kept within -limit..limit by the original's two fsels: at least -limit, then at most limit.
float ClampToLimit(float value, float limit) {
  const float negative = -limit;
  return std::min(std::max(negative, value), limit);
}

// The destination's x and z kept within the limit (inlined after each cursor_meClipVec of the position).
void ClampDestination(cursorInst_s* cursor, float limit) {
  const float x = cursor->destination.x;
  const float z = cursor->destination.z;
  cursor->destination.x = ClampToLimit(x, limit);
  cursor->destination.z = ClampToLimit(z, limit);
}

// Whether a clipped coordinate lies within 1 of the edge (a NaN does, as the original's tests let it through).
bool NearEdge(float value, float edge) {
  return !(value < edge - 1.0f) && !(value > edge + 1.0f);
}

// A garden width as the float the original converts it to (through a 64 bit integer, exact for an int).
float WidthToFloat(int32_t width) {
  return static_cast<float>(width);
}

}  // namespace

// cursor_meGetSize(size): the instance's size and its params' (5528 and 1312 bytes on the guest).
void cursor_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = static_cast<uint32_t>(sizeof(cursorInst_s));
  size->parameters = static_cast<uint32_t>(sizeof(cursorParams_s));
}
DETIP_NATIVE(sub_822C5848, cursor_meGetSize);

// cursorClassFuncGet(): the cursor's class table, filled on the first call.
obj::objFunc_s* cursorClassFuncGet() {
  CursorClassTable& table = CursorFuncs();
  if (!table.ready) {
    cursorClassFuncInit(table.funcs);
    table.ready = true;
  }
  return &table.funcs->__objFunc;
}
DETIP_NATIVE(sub_822C5860, cursorClassFuncGet);

// cursorClassFuncInit(funcs): the cursor's class table set up from the scene control class and filled: its object
// functions, its tick (+164) and its draw in the scene draw slot (+176), and its net sync create and update sets (the
// update set's parameter size is the tool action's).
void cursorClassFuncInit(scene::sceneControlObjFunc_s* funcs) {
  scene::sceneControlObjClassFuncInit(funcs);
  obj::objFunc_s& objFuncs = funcs->__objFunc;
  objFuncs.getSize = cursor_meGetSize;
  objFuncs.constructor = Construct;
  objFuncs.destructor = Destruct;
  objFuncs.message = Message;
  funcs->tick = Tick;
  funcs->drawScene = Draw;
  SetNetSync(objFuncs.netsync[obj::kSetCreate], cursorNetSyncPackCreate, cursorNetSyncUnpackCreate, cursorNetSyncGetCreateSize, cursorNetSyncGetCreateParamsSize, cursorNetSyncExecuteCreate);
  SetNetSync(objFuncs.netsync[obj::kSetUpdate], cursorNetSyncPackUpdate, cursorNetSyncUnpackUpdate, cursorNetSyncGetUpdateSize, cursorNetSyncGetToolActionParamsSize, cursorNetSyncExecuteUpdate);
}
DETIP_NATIVE(sub_822C58C0, cursorClassFuncInit);

// The cursor class's getter handed to the class table (native only, unmarked: the guest's table has it from the
// start). Runs once before the first cursor is made.
void cursorInstall() {
  obj::objDefSetClassFuncGet(kDefIdCursor, cursorClassFuncGet);
}

// cursorInstInitParts(cursor, scene) (name proposed): the cursor's target, surface monitor and marker set up. Stage 1
// hands cursor_meTargetChangeFunc to cursorTargetInit as well; the native cursorTargetInit sets it itself.
void cursorInstInitParts(cursorInst_s* cursor, app::appScene_s* scene) {
  cursorTargetInit(&cursor->target, cursor, cursor->params.targetParams);
  cursorSurfaceMonitorInit(&cursor->surfaceMonitor, cursor, scene);
  cursorMarkerInit(&cursor->marker, cursor, scene, cursor->params.markerParams);
}
DETIP_NATIVE(sub_822C5C30, cursorInstInitParts);

// meIsDefaultCursorOpen(cursor): whether the default cursor is what the player has: the cursor idle, tools not allowed
// here, or the cursor tool (type 7) in hand.
uint32_t meIsDefaultCursorOpen(cursorInst_s* cursor) {
  if (cursorInstIsIdle(cursor) != 0) {
    return 1;
  }
  if (cursorInstCanOpenTools(cursor) == 0) {
    return 1;
  }
  if (ToolIs(cursor->tool, kCursorToolCamera)) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_822C7948, meIsDefaultCursorOpen);

// meSetBoundaryMode(cursor, mode): for a couch cursor with a tool avatar, the boundary abilities (207, 208, 209 and
// 211) set to mode.
void meSetBoundaryMode(cursorInst_s* cursor, uint32_t mode) {
  if (cursor->couch == 0) {
    return;
  }
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr) {
    return;
  }
  avatarInst_s* avatar = tool->avatar;
  if (avatar == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBoundaryA, mode);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBoundaryB, mode);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBoundaryC, mode);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBoundaryD, mode);
}
DETIP_NATIVE(sub_822CA178, meSetBoundaryMode);

// cursorInstCanOpenTools(cursor) (name proposed): whether tools can be opened: never before the default tool was
// opened or in modes 6 and 7; in modes 1 and 2 with the cursor tool (type 7) in hand only inside the shop's region.
uint32_t cursorInstCanOpenTools(cursorInst_s* cursor) {
  if (cursor->toolsOpened == 0) {
    return 0;
  }
  const int32_t mode = cursor->mode;
  if (mode == kCursorModeBoundary || mode == kCursorModeBirdsEyeZoomed) {
    return 0;
  }
  if (mode != kCursorModeTool && mode != kCursorModeOpeningTool) {
    return 1;
  }
  if (!ToolIs(cursor->tool, kCursorToolCamera)) {
    return 1;
  }
  return garden::gardenRegionGetClosestRegionId(GardenOf(cursor), &cursor->position) == kRegionShop ? 1u : 0u;
}
DETIP_NATIVE(sub_822CAEC8, cursorInstCanOpenTools);

// cursorInstSetControlType(cursor, type): the controls switched (to the free type 1 for type 0, else 0); in the free
// type the camera's default distance and height (its limits, +56 and +80) are its distance and height again, on its
// avatar's body too.
void cursorInstSetControlType(cursorInst_s* cursor, uint32_t type) {
  const uint32_t free = type == 0 ? 1u : 0u;
  cursorControlsSetType(cursor->controls, free);
  cursorCamera_s* camera = cursor->camera;
  camera->free = static_cast<int32_t>(free);
  if (free != 1) {
    return;
  }
  // The original tests the limits' addresses (camera +56 and +80) against null, which they never are.
  const float distance = camera->limits.distanceDefault;
  camera->distance = distance;
  *cursorCameraGetViewDistance(camera) = distance;
  const float height = camera->limits.heightDefault;
  camera->height = height;
  *cursorCameraGetViewHeight(camera) = height;
}
DETIP_NATIVE(sub_822CA730, cursorInstSetControlType);

// cursorInstDonHeadCam(cursor): with an animal or a player's avatar targeted, the marker in head cam mode, the tool put
// away and the cursor in mode 3. Returns 1 when it did.
uint32_t cursorInstDonHeadCam(cursorInst_s* cursor) {
  cursorMarker_s* marker = cursor->marker;
  avatarInst_s* target = cursorMarkerGetCursor(marker)->target->info.avatar;
  if (target == nullptr) {
    return 0;
  }
  const int32_t tagClass = static_cast<int32_t>(target->_pinata.tagClass);
  if (tagClass != kTagClassAnimal && tagClass != kTagClassPlayer) {
    return 0;
  }
  cursorMarkerSetMarkerMode(marker, kMarkerModeHeadCam, kHeadCamMarkerArg);
  if (cursor->tool != nullptr) {
    cursorToolKill(&cursor->tool, 0);
  }
  cursor_meSetCursorMode(cursor, kCursorModeHeadCam, 0);
  return 1;
}
DETIP_NATIVE(sub_822CA7C0, cursorInstDonHeadCam);

// cursorInstStopTalkingToTarget(cursor): a targeted player's avatar that talks or waits to talk told to stop.
void cursorInstStopTalkingToTarget(cursorInst_s* cursor) {
  avatarInst_s* target = cursor->target->info.avatar;
  if (target == nullptr || static_cast<int32_t>(target->_pinata.tagClass) != kTagClassPlayer) {
    return;
  }
  if (support::supportPinataActorTalkToPlayerIsTalking(target) != 0 || support::supportPinataActorTalkToPlayerIsWaitingToTalk(target) != 0) {
    support::supportPinataMsg_Send_TalkToPlayerStop(target, &cursor->base.objInstance);
  }
}
DETIP_NATIVE(sub_822CAF88, cursorInstStopTalkingToTarget);

// cursorInstAttachToAvatar(cursor, avatar): the cursor attached to the avatar (none for one in the scene's delete list)
// and its camera told to follow it (its target without one).
void cursorInstAttachToAvatar(cursorInst_s* cursor, avatarInst_s* avatar) {
  if (avatar != nullptr && avatar->deleteListNode.prevPtr != nullptr) {
    avatar = nullptr;
  }
  cursor->attached = avatar;
  cursorCamera_s* camera = CameraOf(cursor);
  avatarInst_s* attached = cursor->attached;
  if (attached == camera->follow) {
    return;
  }
  camera->follow = attached != nullptr ? attached : camera->target.get();
}
DETIP_NATIVE(sub_822CB0D8, cursorInstAttachToAvatar);

// cursorInstCloseTool(cursor) (name proposed): the cookie cutter stepped back, and a local cursor's tool closing sent.
void cursorInstCloseTool(cursorInst_s* cursor) {
  cursorCookieCutterStepState(cursor, 0);
  if (util::IsLocal(cursor)) {
    cursorNetSyncSendSparkleOrCloseTool(cursor, nullptr, 1);
  }
}
DETIP_NATIVE(sub_822CB680, cursorInstCloseTool);

// cursorInstSetHelp(cursor, help) (name proposed): the help shown (the tools' tasks stopped and the target info
// refilled) or hidden (and the bag's targets ticked, unless the marker is in its help mode), when it changes.
void cursorInstSetHelp(cursorInst_s* cursor, uint32_t help) {
  if (help == static_cast<uint32_t>(cursor->help)) {
    return;
  }
  if (help != 0) {
    const uint32_t couch = static_cast<uint32_t>(cursor->couch);
    support::supportPinataMsg_Send_CursorToolStopTasks(couch == 0 ? 1u : 0u, couch);
    meFillTargetInfoStructureEx(cursor->target, nullptr, nullptr, 1, 0);
    cursor->help = static_cast<int32_t>(help);
    return;
  }
  cursorMarker_s* marker = cursor->marker;
  cursor->help = 0;
  if (cursorMarkerGetMode(marker) != kMarkerModeHelp) {
    cursorToolBagTickTargets(cursor->target);
  }
}
DETIP_NATIVE(sub_822CBC60, cursorInstSetHelp);

// cursorInstSetToolAbility(cursor, value) (name proposed): the cursor tool ability (194) set on the tool's avatar and,
// for a local cursor, on the marker's active token and on what the marker carries.
void cursorInstSetToolAbility(cursorInst_s* cursor, uint32_t value) {
  cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->avatar != nullptr) {
    support::supportPinataMsg_Send_AbilityModify(tool->avatar, kAbilityCursorTool, value);
  }
  if (!util::IsLocal(cursor)) {
    return;
  }
  support::supportPinataMsg_Send_AbilityModify(cursorMarkerGetActiveToken(cursor->marker), kAbilityCursorTool, value);
  avatarInst_s* picked = cursorMarkerGetPickedUp(cursor->marker);
  if (picked != nullptr) {
    support::supportPinataMsg_Send_AbilityModify(picked, kAbilityCursorTool, value);
  }
}
DETIP_NATIVE(sub_822CBCF8, cursorInstSetToolAbility);

// meSetAvatarInterfaceAction(cursor, avatar, group, action, slot): the avatar's action in the slot swapped for this
// one, the one it had kept (with the avatar, group and slot) to restore later. The original inlines the action query
// (message 296 with the group, slot and action and a cleared answer).
void meSetAvatarInterfaceAction(cursorInst_s* cursor, avatarInst_s* avatar, uint32_t group, uint32_t action, uint32_t slot) {
  uint32_t current[kInterfaceActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(avatar, group, slot, current);
  const uint32_t previous = current[kInterfaceActionValue];
  cursor->borrowedAvatar = avatar;
  cursor->borrowedGroup = group;
  cursor->borrowedSlot = slot;
  current[kInterfaceActionSet] = 1;
  current[kInterfaceActionValue] = action;
  cursor->borrowedAction = previous;
  support::supportPinataMsg_Send_ActionModify(avatar, group, slot, current);
}
DETIP_NATIVE(sub_822CC298, meSetAvatarInterfaceAction);

// meRestoreAvatarInterfaceAction(cursor, avatar, group): the action the cursor swapped out of the avatar put back, when
// it is that avatar; the borrowed avatar forgotten either way.
void meRestoreAvatarInterfaceAction(cursorInst_s* cursor, avatarInst_s* avatar, uint32_t group) {
  if (cursor->borrowedAvatar != avatar) {
    cursor->borrowedAvatar = nullptr;
    return;
  }
  uint32_t action[kInterfaceActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(avatar, group, cursor->borrowedSlot, action);
  const uint32_t saved = cursor->borrowedAction;
  const uint32_t slot = cursor->borrowedSlot;
  action[kInterfaceActionSet] = 1;
  action[kInterfaceActionValue] = saved;
  support::supportPinataMsg_Send_ActionModify(avatar, group, slot, action);
  cursor->borrowedAvatar = nullptr;
}
DETIP_NATIVE(sub_822CC330, meRestoreAvatarInterfaceAction);

// cursorInstRunCallout(cursor, actor, callout, other) (name proposed): the actor's callout run with the shared op code
// runtime: the pad of the cursor's controller (-2 for a remote cursor or one without a pad) and the actor's position;
// the other avatar is the actor itself without one.
void cursorInstRunCallout(cursorInst_s* cursor, avatarInst_s* actor, uint32_t callout, avatarInst_s* other) {
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  uint32_t flags = 0;
  uint32_t controller = 0xFFFFFFFEu;
  runTime->flags = 0;
  if (util::IsLocal(cursor)) {
    pad::padInfo_s* controllerPad = cursor->controls->pad;
    if (controllerPad != nullptr) {
      controller = pad::padInfoGetUser(controllerPad);
      flags = runTime->flags;
    }
  }
  runTime->pad = controller;
  runTime->flags = flags | avatar::kRunTimeHasPad | avatar::kRunTimeHasWp;
  runTime->wp = actor->position;
  avatar::avatarCalloutExec(&actor->_callout, static_cast<int32_t>(callout), nullptr, runTime, actor, other != nullptr ? other : actor);
}
DETIP_NATIVE(sub_822C9ED0, cursorInstRunCallout);

// cursorInstAvatarRemoved(workspace, cursor) (name proposed): the cursor taken out of the scene's four key slots; a
// local cursor also out of its own slot (the main or the couch cursor's), and its scene block cleared.
void cursorInstAvatarRemoved(cursorMain_s* workspace, cursorInst_s* cursor) {
  if (workspace == nullptr) {
    cursor->players = nullptr;
    return;
  }
  for (int slot = 0; slot < kCursorMainKeys; ++slot) {
    if (workspace->byKey[slot] == cursor) {
      workspace->byKey[slot] = nullptr;
    }
  }
  if (util::IsLocal(cursor)) {
    if (cursor->couch != 0) {
      workspace->couch = nullptr;
    } else {
      workspace->main = nullptr;
    }
  }
  cursor->players = nullptr;
}
DETIP_NATIVE(sub_822CC3B0, cursorInstAvatarRemoved);

// cursorInstIsIdle(cursor) (name proposed): whether the cursor is idle: no tool busy (the hand at level 1 with nothing
// carried counts while the can do set's count is not above 0), the marker idle or free, and a local cursor with the
// shop's border down.
uint32_t cursorInstIsIdle(cursorInst_s* cursor) {
  cursorTool_s* tool = cursor->tool;
  if (tool != nullptr) {
    if (tool->type != kCursorToolCursor || tool->level != 1) {
      return 0;
    }
    if (cursorMarkerGetPickedUp(cursor->marker) != nullptr) {
      return 0;
    }
    if (*ui::uiGameCanDoGetCount(ui::uiGameCanDoGetCurrentSet(), kCanDoIdleCount) > 0) {
      return 0;
    }
  }
  const int32_t mode = cursorMarkerGetMode(cursor->marker);
  if (mode != kMarkerModeIdle && mode != kMarkerModeFree) {
    return 0;
  }
  if (cursor->couch != 0) {
    return 1;
  }
  return garden::gardenShopGetShopBorder(GardenOf(cursor)) == nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_822C7780, cursorInstIsIdle);

// cursorInstToggleBirdsEyeMode(cursor, a): the cursor moved between its modes: from 5 to 1 (0 without a tool), from 6
// to 7, from 7 to 1 with the cursor tool (type 7; else 6), from any other to 5 when tools can open (else 7). Returns 1
// for the moves into 5 or 7.
uint32_t cursorInstToggleBirdsEyeMode(cursorInst_s* cursor, uint32_t a) {
  const int32_t mode = cursor->mode;
  if (mode == kCursorModeBirdsEye) {
    cursor_meSetCursorMode(cursor, cursor->tool != nullptr ? kCursorModeTool : kCursorModeIdle, a);
    return 0;
  }
  if (mode == kCursorModeBoundary) {
    cursor_meSetCursorMode(cursor, kCursorModeBirdsEyeZoomed, a);
    return 1;
  }
  if (mode == kCursorModeBirdsEyeZoomed) {
    const int32_t next = ToolIs(cursor->tool, kCursorToolCamera) ? kCursorModeTool : kCursorModeBoundary;
    cursor_meSetCursorMode(cursor, static_cast<uint32_t>(next), a);
    return 0;
  }
  const int32_t next = cursorInstCanOpenTools(cursor) != 0 ? kCursorModeBirdsEye : kCursorModeBirdsEyeZoomed;
  cursor_meSetCursorMode(cursor, static_cast<uint32_t>(next), a);
  return 1;
}
DETIP_NATIVE(sub_822CB000, cursorInstToggleBirdsEyeMode);

// cursorInstSetBaitAction(cursor, enable) (name proposed): with the bait bag (bag type 5, level 41) over a trap, the
// bait action (175) put on the tool avatar's button menu group when the trap can be baited, or the group's action
// restored.
void cursorInstSetBaitAction(cursorInst_s* cursor, uint32_t enable) {
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr || cursor->targetAvatar == nullptr || tool->type != kCursorToolBag) {
    return;
  }
  ui::XuiButtonMenuProxy_s* proxy = ui::uiGameGetButtonMenuProxy();
  if (proxy == nullptr) {
    return;
  }
  avatarInst_s* trap = cursor->targetAvatar;
  const uint32_t couch = static_cast<uint32_t>(cursor->couch);
  const int32_t tagClass = static_cast<int32_t>(trap->_pinata.tagClass);
  const uint32_t group = ButtonMenuGroup(proxy, couch);
  if (tagClass != kTagClassTrap) {
    return;
  }
  cursorTool_s* bait = cursor->tool;
  if (bait->level != kBagLevelBait) {
    return;
  }
  if (enable == 0) {
    meRestoreAvatarInterfaceAction(cursor, bait->avatar, group);
    return;
  }
  if (traps::trapsManagerCanTrapBeBaited(cursor->targetAvatar) == 0) {
    return;
  }
  meSetAvatarInterfaceAction(cursor, bait->avatar, group, kActionBaitTrap, 0);
}
DETIP_NATIVE(sub_822CC0E0, cursorInstSetBaitAction);

// cursorInstSetBaitCarryActions(cursor, overTrap) (name proposed): for the cursor of the ninth player key carrying bait,
// the carried avatar's carry group actions set: slot 2 cleared and slot 0 to drop (100), or to bait the trap (102)
// over a trap.
void cursorInstSetBaitCarryActions(cursorInst_s* cursor, uint32_t overTrap) {
  constexpr uint32_t kPlayerKeys = 9;
  constexpr uint32_t kBaitPlayer = 8;
  const int8_t key = cursor->sessionKey;
  const int8_t* keys = player::playerMainGetKeys();
  uint32_t index = 0;
  while (index < kPlayerKeys && keys[index] != key) {
    ++index;
  }
  // The original tests for no key found and then for any key but the last; only the ninth key goes on.
  if (index == kPlayerKeys || index != kBaitPlayer) {
    return;
  }
  avatarInst_s* picked = cursorMarkerGetPickedUp(cursor->marker);
  if (picked == nullptr || support::supportPinataTagIsBait(picked->_pinata.tag) == 0) {
    return;
  }
  meSetAvatarInterfaceAction(cursor, picked, kGroupCarry, 0, 2);
  uint32_t action = kActionCarryDrop;
  if (overTrap != 0 && cursor->targetAvatar != nullptr && static_cast<int32_t>(cursor->targetAvatar->_pinata.tagClass) == kTagClassTrap) {
    action = kActionCarryBait;
  }
  meSetAvatarInterfaceAction(cursor, picked, kGroupCarry, action, 0);
}
DETIP_NATIVE(sub_822CC1C0, cursorInstSetBaitCarryActions);

// cursor_meClipVec(cursor, vec, limit, track, outX, outZ): the vector's x and z kept within -limit..limit; when
// tracked, whether each sits on an edge (within 1) is kept for the cursor; what was cut off is given back on request.
void cursor_meClipVec(cursorInst_s* cursor, ml::mlVec* vec, float limit, uint32_t track, float* outX, float* outZ) {
  const float x = vec->x;
  const float z = vec->z;
  const float clippedX = ClampToLimit(x, limit);
  const float clippedZ = ClampToLimit(z, limit);
  vec->x = clippedX;
  vec->z = clippedZ;
  if (track != 0) {
    const bool edgeX = NearEdge(clippedX, limit) || NearEdge(clippedX, -limit);
    const bool edgeZ = NearEdge(clippedZ, limit) || NearEdge(clippedZ, -limit);
    cursor->clipX = edgeX ? 1 : 0;
    cursor->clipZ = edgeZ ? 1 : 0;
  }
  if (outX != nullptr) {
    *outX = x - vec->x;
  }
  if (outZ != nullptr) {
    *outZ = z - vec->z;
  }
}
DETIP_NATIVE(sub_822C7690, cursor_meClipVec);

// cursorInstGetGardenLimit(cursor, a) (name proposed): how far from the garden's middle the cursor may go: the cursor
// limit width with the default cursor (unless a) or an open spade on the garden's surface, else the garden's half
// width less the active ring's size.
float cursorInstGetGardenLimit(cursorInst_s* cursor, uint32_t a) {
  const float size = RingSize(cursorMarkerGetActiveToken(cursor->marker));
  garden::gardenMain_s* garden = GardenOf(cursor);
  if (a == 0 && meIsDefaultCursorOpen(cursor) != 0) {
    return cheats::cheatsCursorGardenLimit(cursor, WidthToFloat(garden::gardenMainGetCursorLimitHalfWidth(garden)));  // native only: the cheat No Clip (game/cheats)
  }
  cursorTool_s* tool = cursor->tool;
  if (ToolIs(tool, kCursorToolSpade)) {
    avatarInst_s* avatar = tool->avatar;
    if (avatar != nullptr && entity::meIsAvatarGardenSurface(avatar) != 0) {
      return WidthToFloat(garden::gardenMainGetCursorLimitHalfWidth(garden));
    }
  }
  return WidthToFloat(garden::gardenMainGetHalfWidth(garden)) - size;
}
DETIP_NATIVE(sub_822C7858, cursorInstGetGardenLimit);

// cursorInstClampToGarden(cursor, a): the position and destination kept inside the garden. In birds eye (modes 6 and
// 7) a cursor over the shop goes back to mode 0; elsewhere one off the shop goes to birds eye (mode 6), a local cursor
// running callout 15 or 16 on its token. With the cursor tool (type 7) in hand only the marker's appearance is
// refreshed.
void cursorInstClampToGarden(cursorInst_s* cursor, uint32_t a) {
  const float limit = cursorInstGetGardenLimit(cursor, a);
  cursor_meClipVec(cursor, &cursor->position, limit, 1, nullptr, nullptr);
  ClampDestination(cursor, limit);
  cheats::cheatsCursorKeepOnMap(cursor);  // native only: the cheat No Clip (game/cheats)
  const int32_t mode = cursor->mode;
  garden::gardenMain_s* garden = GardenOf(cursor);
  int32_t callout;
  if (mode >= kCursorModeBoundary && mode <= kCursorModeBirdsEyeZoomed) {
    if (garden::gardenRegionGetClosestRegionId(garden, &cursor->position) != kRegionShop) {
      return;
    }
    cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
    callout = kCalloutBirdsEyeOut;
  } else {
    if (ToolIs(cursor->tool, kCursorToolCamera)) {
      cursor_meSetAppearanceForTarget(cursor, nullptr);
      return;
    }
    if (garden::gardenRegionGetClosestRegionId(garden, &cursor->position) == kRegionShop) {
      return;
    }
    cursor_meSetCursorMode(cursor, kCursorModeBoundary, 0);
    callout = kCalloutBirdsEyeIn;
  }
  if (!util::IsLocal(cursor)) {
    return;
  }
  avatarInst_s* token = cursorMarkerGetActiveToken(cursor->marker);
  cursorInstRunCallout(cursor, token, static_cast<uint32_t>(callout), nullptr);
}
DETIP_NATIVE(sub_822C79C8, cursorInstClampToGarden);

// cursor_meClampToGardenAttached(cursor): the position and destination of a cursor attached to an avatar kept inside
// the garden (its widest half width in modes 6 and 7). Returns whether the destination moved; 0 while the star menu is
// open over an avatar of a class it keeps the cursor on.
uint32_t cursor_meClampToGardenAttached(cursorInst_s* cursor) {
  garden::gardenMain_s* garden = GardenOf(cursor);
  const int32_t mode = cursor->mode;
  const float size = RingSize(cursorMarkerGetWedge(cursor->marker, 0));
  const float width = WidthToFloat(garden::gardenMainGetHalfWidth(garden));
  const float limit = mode >= kCursorModeBoundary && mode <= kCursorModeBirdsEyeZoomed ? WidthToFloat(garden::gardenMainGetMaxHalfWidth(garden)) - size : width - size;
  const ml::mlVec before = cursor->destination;
  cursor_meClipVec(cursor, &cursor->position, limit, 1, nullptr, nullptr);
  ClampDestination(cursor, limit);
  if (cursorMarkerGetStarMenuScene(cursor->marker) != -1) {
    // Retail quirk: the attached avatar is read without a null check (the guest reads its low memory, which holds 0).
    // Natively that would crash, so no attached avatar reads as tag class 0.
    const avatarInst_s* attached = cursor->attached;
    const int32_t tagClass = attached != nullptr ? static_cast<int32_t>(attached->_pinata.tagClass) : 0;
    if (tagClass != kTagClassCrate && util::TagClassType(tagClass) == kTagClassTypeStarMenu) {
      return 0;
    }
  }
  const bool same = before.x == cursor->destination.x && before.y == cursor->destination.y && before.z == cursor->destination.z;
  return same ? 0u : 1u;
}
DETIP_NATIVE(sub_822C7B38, cursor_meClampToGardenAttached);

// meCorrectPos(cursor, pos, useBackground): the point's height set to the ground: by the background's hit test of a
// drop from 41 down to -31 (left as it is when nothing is hit), or by the surface monitor's height (no lower than -3,
// and 0 without a monitor).
void meCorrectPos(cursorInst_s* cursor, ml::mlVec* pos, uint32_t useBackground) {
  app::appScene_s* scene = cursor->base.scene;
  if (useBackground != 0 && scene != nullptr) {
    avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
    if (background == nullptr) {
      return;
    }
    const ml::mlVec from{pos->x, kHitFromHeight, pos->z};
    ml::mlVec to{pos->x, kHitToHeight, pos->z};
    hit::HitResult_s result{};
    if (pinatabg::pinatabgClassHitTestMovingPoint(background, &from, &to, 0xFFFFFFFFu, 0, &result) == 0) {
      return;
    }
    pos->y = result.point.y;
    return;
  }
  cursorSurfaceMonitor_s* monitor = cursor->surfaceMonitor;
  if (monitor == nullptr) {
    pos->y = 0.0f;
    return;
  }
  const float height = cursorSurfaceMonitorGetHeightAtPos(monitor, pos, nullptr);
  if (!(height > kSurfaceFloor)) {
    pos->y = kSurfaceFloor;
    return;
  }
  // The original asks the monitor a second time for the height it keeps.
  pos->y = cursorSurfaceMonitorGetHeightAtPos(cursor->surfaceMonitor, pos, nullptr);
}
DETIP_NATIVE(sub_822C7450, meCorrectPos);

// meTickOffset(cursor): the point the cursor is looked at from: the larger ring size (at least the minimum) out along
// the cursor's yaw turned by the offset distance (the other way for a couch cursor) from the position, its rotation
// toward the position kept, put on the ground (no lower than the position) and raised by the offset height.
void meTickOffset(cursorInst_s* cursor) {
  // The original turns the yaw by the offset distance field, as an angle.
  float angle;
  if (cursor->couch != 0) {
    angle = cursor->offsetDistance + cursor->rotation.y;
  } else {
    angle = cursor->rotation.y - cursor->offsetDistance;
  }
  cursorMarker_s* marker = cursor->marker;
  float size = RingSize(cursorMarkerGetWedge(marker, 0));
  const float second = RingSize(cursorMarkerGetWedge(marker, 1));
  size = std::max(second, size);
  const float least = cursor->offsetMin;
  size = std::max(least, size);
  ml::mlVec* offset = &cursor->offset;
  *offset = {0.0f, 0.0f, size};
  ml::mlVec turned{};
  ml::mlVecRotateYaw(&turned, offset, angle);
  *offset = cursor->position + turned;
  cursor->offsetRot = {};
  ml::mlVecGetYawTo(offset, &cursor->position, &cursor->offsetRot.y);
  meCorrectPos(cursor, offset, 1);
  const float ground = cursor->position.y;
  offset->y = std::max(offset->y, ground);
  offset->y += cursor->offsetHeight;
}
DETIP_NATIVE(sub_822C7558, meTickOffset);

// cursorInstIsBusy(cursor): whether the cursor is busy: opening a tool (mode 2), its marker in a busy mode (any but 1
// with its menu shut, 4, 13, 14, 18 and 19), or its tool says so.
uint32_t cursorInstIsBusy(cursorInst_s* cursor) {
  if (cursor->mode == kCursorModeOpeningTool) {
    return 1;
  }
  cursorMarker_s* marker = cursor->marker;
  switch (cursorMarkerGetMode(marker)) {
    case 1:
      if (cursorMarkerGetMenuOpen(marker) != 0) {
        return 1;
      }
      break;
    case 4:
    case 13:
    case 14:
    case 18:
    case 19:
      break;
    default:
      return 1;
  }
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr) {
    return 0;
  }
  return tool->funcs.getIsBusy(tool) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822CB160, cursorInstIsBusy);

// cursor_meTargetChangeFunc(cursor, info, current, suck, force, removing): whether the cursor takes the new target: not
// while it is busy talking (unless forced), else as its tool decides (yes without a tool). A taken avatar becomes the
// cursor's target and its carry, bait and trap actions are set; without an avatar they are cleared.
uint32_t cursor_meTargetChangeFunc(cursorInst_s* cursor, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t force, uint32_t removing) {
  bool taken = false;
  if (cursor->busyCount == 0 || force != 0) {
    cursorTool_s* tool = cursor->tool;
    taken = tool == nullptr || tool->funcs.targetChange(tool, info, current, suck, removing) != 0;
  }
  avatarInst_s* avatar = info->avatar;
  if (taken && avatar != nullptr) {
    cursor->targetAvatar = avatar;
    meAlterPickedUpAvatarActionsOnTarget(cursor, 1);
    cursorInstSetBaitAction(cursor, 1);
    cursorInstSetBaitCarryActions(cursor, 1);
    return 1;
  }
  if (avatar == nullptr) {
    meAlterPickedUpAvatarActionsOnTarget(cursor, 0);
    cursorInstSetBaitAction(cursor, 0);
    cursorInstSetBaitCarryActions(cursor, 0);
  }
  return taken ? 1u : 0u;
}
DETIP_NATIVE(sub_822C9BF8, cursor_meTargetChangeFunc);

// cursorInstOpenToolEx(cursor, kind, sub, a, data, size): the tool of the kind and sub kind asked for (with a copy of
// the data), the one in hand put away first, and the cursor set opening it. Returns 0 when that tool is already open
// and no data comes with it.
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size) {
  cursorTool_s* tool = cursor->tool;
  const int32_t current = tool != nullptr ? tool->type : kCursorNoTool;
  if (static_cast<int32_t>(kind) == current) {
    const int32_t currentSub = tool != nullptr ? tool->level : 0;
    if (static_cast<int32_t>(sub) == currentSub && data == nullptr) {
      return 0;
    }
  }
  cursor->nextSub = static_cast<int32_t>(sub);
  cursor->nextKind = static_cast<int32_t>(kind);
  if (size != 0) {
    void* copy = gl::glMemAlloc(size);
    cursor->toolData = copy;
    if (copy != data) {
      std::memcpy(copy, data, size);
    }
  }
  if (cursor->tool != nullptr) {
    cursorToolKill(&cursor->tool, a);
    cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
  }
  cursor_meSetCursorMode(cursor, kCursorModeOpeningTool, 0);
  return 1;
}
DETIP_NATIVE(sub_822C9CE0, cursorInstOpenToolEx);

// cursorInstSetOwner(cursor, scene, key): the cursor given to the player of the session key in the scene: placed at
// the player's starting point (its destination too), put in the scene's slot of that key and in its own slot (for a
// local cursor, or one of no key), and a local cursor's level tools loaded.
void cursorInstSetOwner(cursorInst_s* cursor, app::appScene_s* scene, uint32_t key) {
  constexpr uint32_t kAllLevelTools = 5;
  cursor->sessionKey = static_cast<int8_t>(static_cast<uint8_t>(key));
  cursorMain_s* players = util::SceneCursors(scene);
  const int32_t index = static_cast<int8_t>(static_cast<uint8_t>(key));
  cursor->players = players;
  // The starting point's group is the key as passed, or 0 for a key below 0. Its first argument, which it does not
  // read, is the scene.
  const uint32_t start = index < 0 ? 0u : key;
  ml::mlRot_s rot{};
  support::supportPinataMarkerGetStartingPoint(util::AddressWord(scene), scene->marker.list, start, &cursor->position, &rot);
  cursor->destination = cursor->position;
  if (index > -1) {
    players->byKey[index] = cursor;
  }
  if (util::IsLocal(cursor) || !(index > -1)) {
    if (cursor->couch != 0) {
      players->couch = cursor;
    } else {
      players->main = cursor;
    }
  }
  cursor->ownerScene = scene;
  if (util::IsLocal(cursor)) {
    cursorInstLoadLevelBasedToolBundles(cursor, kAllLevelTools);
  }
}
DETIP_NATIVE(sub_822C9DE0, cursorInstSetOwner);

// cursorInstCalculateMovementFromStick(cursor, x, y, move): the stick's move scaled by the cursor's speed (and the
// tutorial's and the boost's), turned to the camera for a local cursor (its partner's camera for a couch cursor).
// Returns 0 with the stick at rest.
uint32_t cursorInstCalculateMovementFromStick(cursorInst_s* cursor, float x, float y, ml::mlVec2* move) {
  if (x == 0.0f && y == 0.0f) {
    *move = {};
    return 0;
  }
  float speed = cursor->speedScale * cursor->speed;
  if (ui::uiTutorialGetFrozen() != 0 && ui::uiTutorialGetReleased() == 0) {
    speed *= cursor->params.tutorialSpeed;
  }
  if (cursor->boosted != 0) {
    speed *= cursor->boostScale;
  }
  *move = {speed * x, speed * y};
  if (!util::IsLocal(cursor)) {
    return 1;
  }
  cursorInst_s* owner = cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor) : cursor;
  cursorCameraConvertStickToCameraRelative(cursor, owner->camera, move);
  return 1;
}
DETIP_NATIVE(sub_822CB3C0, cursorInstCalculateMovementFromStick);

// cursorInstGetPartnerCursor(cursor) (name proposed): the other cursor of the same box. A local cursor's is the one in
// the scene's other own slot (none while that one has no scene); for a cursor of another box, the scene's cursor of its
// player key, or with both keys the same the cursor of that player with a different session key.
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor) {
  if (!util::IsLocal(cursor)) {
    const int8_t player = cursor->playerKey;
    const int8_t session = cursor->sessionKey;
    cursorMain_s* players = util::SceneCursors(cursor->base.scene);
    if (session != player) {
      // The player key goes as the byte it is, not sign extended.
      return cursorMainGetCursor(players, static_cast<uint8_t>(cursor->playerKey));
    }
    for (int32_t index = 0; index < kCursorMainKeys; ++index) {
      cursorInst_s* other = cursorMainGetCursor(players, static_cast<uint8_t>(index));
      if (other == nullptr || other->playerKey != session) {
        continue;
      }
      if (other->sessionKey != session) {
        return other;
      }
    }
    return nullptr;
  }
  app::appScene_s* scene = cursor->base.scene;
  cursorInst_s* partner = nullptr;
  if (scene != nullptr) {
    cursorMain_s* players = util::SceneCursors(scene);
    if (players != nullptr) {
      partner = cursor->couch != 0 ? players->main.get() : players->couch.get();
    }
  }
  if (partner != nullptr && partner->base.scene == nullptr) {
    return nullptr;
  }
  return partner;
}
DETIP_NATIVE(sub_822CBB08, cursorInstGetPartnerCursor);

// meLoadLevelBasedToolBundle(cursor, kind): the bundles of the player's level of a levelled tool loaded into its unit
// (the old ones freed first): kinds 0 and 4 by the profile's tool levels, 1 to 3 by its spade levels.
void meLoadLevelBasedToolBundle(cursorInst_s* cursor, uint32_t kind) {
  asset::assetDbPackageManagerLoadUnit_s* unit = &cursor->toolBundles[kind].unit;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
  player::playerInst_s* owner = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (owner == nullptr) {
    return;
  }
  player::profileInst_s* profile = owner->profile;
  if (profile == nullptr) {
    return;
  }
  const uint32_t couch = static_cast<uint32_t>(cursor->couch);
  uint32_t firstLevel = 0;
  uint32_t secondLevel = 0;
  uint32_t thirdLevel = 0;
  player::playerProfileGetSpadeLevels(profile, owner, &firstLevel, &secondLevel, &thirdLevel, couch);
  uint32_t level;
  uint32_t tag;
  switch (kind) {
    case 0:
      level = player::playerProfileGetToolIsUseable(profile, owner, couch, 0);
      tag = level + 928;
      break;
    case 1:
      level = firstLevel;
      tag = level + 1111;
      break;
    case 2:
      level = secondLevel;
      tag = level + 1133;
      break;
    case 3:
      level = thirdLevel;
      tag = level + 1155;
      break;
    case 4:
      level = player::playerProfileGetToolIsUseable(profile, owner, 0, 5);
      tag = level + 2206;
      break;
    default:
      return;
  }
  if (level == 0) {
    return;
  }
  char stats[stats::kAidTextSize];
  uint8_t aid[asset::kAidSize];
  stats::statsCommonGetStatsAidFromTag(static_cast<int32_t>(tag), stats);
  asset::statsCommonGetStatsAidFromTag(stats, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, 0);
}
DETIP_NATIVE(sub_822CBD98, meLoadLevelBasedToolBundle);

// meLookAtTick(cursor): the cursor's look at moved to the interact point of what the cursor shows: the camera's avatar
// with no tool, the hand or the cursor tool (type 7) in hand or while busy talking, else the tool's avatar.
void meLookAtTick(cursorInst_s* cursor) {
  cursorCamera_s* camera = CameraOf(cursor);
  bool cameraTarget = camera != nullptr;
  cursorTool_s* tool = cursor->tool;
  if (cameraTarget && tool != nullptr) {
    const int32_t type = tool->type;
    if (type != kCursorToolCursor && type != kCursorToolCamera) {
      cameraTarget = false;
    }
  }
  if (cursor->lookAt == nullptr) {
    return;
  }
  avatarInst_s* avatar;
  if (camera != nullptr && (cameraTarget || cursor->busyCount != 0)) {
    avatar = camera->avatar;
  } else {
    // Retail quirk: the tool is read without a null check (the guest reads its low memory, which holds 0). Natively
    // that would crash, so no tool gives no avatar.
    cursorTool_s* held = cursor->tool;
    avatar = held != nullptr ? held->avatar.get() : nullptr;
  }
  if (avatar == nullptr) {
    return;
  }
  ml::mlVec pos{};
  float radius = 0.0f;
  const uint32_t talking = cursorMarkerGetHelpMode(cursor->marker) == kMarkerHelpTalking ? 1u : 0u;
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &pos, &radius, talking);
  scene::sceneLookAt_s* lookAt = cursor->lookAt;
  scene::sceneLookAtOffset_s& offset = lookAt->unit.offset;
  offset.localOffset = pos;
  offset.jointId = -1;
  // The retail sceneLookAtChangeOffset reads the joint and offset from the look at; they are passed as it holds them.
  scene::sceneLookAtChangeOffset(lookAt, offset.jointId, &offset.localOffset);
}
DETIP_NATIVE(sub_822CBEC8, meLookAtTick);

// meAlterPickedUpAvatarActionsOnTarget(cursor, on): carrying bait over a trap, the carried avatar's action in the
// button menu's group set (174 in group 2, 175 in group 5, none in group 10, else 0), or put back when off.
void meAlterPickedUpAvatarActionsOnTarget(cursorInst_s* cursor, uint32_t on) {
  cursorMarker_s* marker = cursor->marker;
  if (marker == nullptr) {
    return;
  }
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(cursorMarkerGetActiveToken(marker)->_teamData.get());
  if (juice == nullptr) {
    return;
  }
  avatarInst_s* picked = pinatajuice::pinatajuiceGetPickingUp(juice);
  if (picked == nullptr) {
    return;
  }
  avatarInst_s* target = cursor->targetAvatar;
  if (target == nullptr || picked == target) {
    return;
  }
  const int32_t tagClass = static_cast<int32_t>(target->_pinata.tagClass);
  const int32_t tag = picked->_pinata.tag;
  const uint32_t couch = static_cast<uint32_t>(cursor->couch);
  // The original does not test the proxy here (cursorInstSetBaitAction does).
  ui::XuiButtonMenuProxy_s* proxy = ui::uiGameGetButtonMenuProxy();
  const uint32_t group = ButtonMenuGroup(proxy, couch);
  if (tagClass != kTagClassTrap) {
    return;
  }
  if (support::supportPinataTagIsBait(tag) == 0) {
    return;
  }
  if (on == 0) {
    meRestoreAvatarInterfaceAction(cursor, picked, group);
    return;
  }
  uint32_t action;
  switch (static_cast<int32_t>(group)) {
    case 2:
      action = kActionBaitGroupTwo;
      break;
    case 5:
      action = kActionBaitTrap;
      break;
    case 10:
      return;
    default:
      action = 0;
      break;
  }
  meSetAvatarInterfaceAction(cursor, picked, group, action, 0);
}
DETIP_NATIVE(sub_822CBFD0, meAlterPickedUpAvatarActionsOnTarget);

// cursorInstSetController(cursor, controller) (name proposed): a local cursor's pad moved to the controller (its force
// feedback count moved with it, the old controller's rumble stopped once unused) and its button menu panel told.
void cursorInstSetController(cursorInst_s* cursor, uint32_t controller) {
  if (!util::IsLocal(cursor)) {
    return;
  }
  cursorControls_s* controls = cursor->controls;
  pad::padInfo_s* controllerPad = controls != nullptr ? controls->pad.get() : nullptr;
  if (controllerPad != nullptr) {
    const uint32_t current = pad::padInfoGetUser(controllerPad) & 0xFFu;
    if (static_cast<int32_t>(controller) != static_cast<int32_t>(current)) {
      if (pad::padHardwareRumbleGetLocked() == 0) {
        uint32_t* users = pad::padHardwareRumbleGetControllerUsers(current);
        const uint32_t left = *users - 1u;
        *users = left;
        if (left == 0) {
          float* power = pad::padHardwareRumbleGetControllerPower(current);
          power[0] = 0.0f;
          power[1] = 0.0f;
        }
      }
      pad::padInfoSetUser(controllerPad, controller);
      if (pad::padHardwareRumbleGetLocked() == 0) {
        uint32_t* users = pad::padHardwareRumbleGetControllerUsers(controller);
        ++*users;
      }
    }
  }
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return;
  }
  // The original tests the handle manager's button menu list (+500) for null first; the accessor gives -1 then too.
  ui::uiXuiHandleManager_s* manager = ui::uiXuiSystemGetHandleManager(system);
  const uint32_t handle = ui::uiXuiHandleManagerGetFirstButtonMenuId(manager);
  if (handle == 0xFFFFFFFFu) {
    return;
  }
  ui::uiButtonMenu_s* menu = ui::uiButtonMenuGetObjectFromHandle(ui::uiXuiHandleManagerGetObj(manager, handle));
  if (menu == nullptr) {
    return;
  }
  ui::ButtonMenu___MeSetPanelPlayerAndState(menu, ui::uiButtonMenuGetPanel(menu, cursor->couch != 0 ? 1u : 0u), controller & 0xFFu);
}
DETIP_NATIVE(sub_822CB250, cursorInstSetController);

// cursor_meHotSwapTool(cursor, kind, sub): the tool swapped in when the cursor is free (not busy, the marker not busy,
// the menu lock off) and the player may use it. In a sub garden only the bait bag (for the watering can and the bag,
// when the player has it), the bag and the cursor tool (type 7; not for a couch cursor) open. A sub kind of 60 or more
// asks for the player's level of the tool. Returns 1 when a tool was opened. Natively a bag the More Bags setting adds
// opens as the bait bag, told which bag it is.
uint32_t cursor_meHotSwapTool(cursorInst_s* cursor, uint32_t kind, uint32_t sub) {
  if (cursorInstIsBusy(cursor) != 0) {
    return 0;
  }
  if (cursorMarkerGetBusy(cursor->marker) != 0) {
    return 0;
  }
  if (cursorInstLocksIsLockSet(cursor, kLockMenu) != 0) {
    return 0;
  }
  player::playerInst_s* owner = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (owner == nullptr) {
    return 0;
  }
  const int32_t type = static_cast<int32_t>(kind);
  bool allowed = true;
  if (support::supportSceneIsThisASubGardenScene(cursor->base.scene) != 0) {
    if (type == kCursorToolWateringCan || type == kCursorToolBag) {
      if (player::playerGetBagIsUseable(owner, kBagLevelBait) != 0) {
        cursorInstOpenToolEx(cursor, kCursorToolBag, kBagLevelBait, 0, nullptr, 0);
        return 1;
      }
    } else if (type != kCursorToolCamera) {
      allowed = false;
    }
  }
  if (type == kCursorToolCamera && cursor->couch != 0) {
    return 0;
  }
  if (!allowed) {
    return 0;
  }
  if (type != kCursorToolCamera && player::playerGetToolIsUseable(owner, type, static_cast<uint32_t>(cursor->couch)) == 0) {
    return 0;
  }
  uint32_t level = sub;
  if (!(static_cast<int32_t>(sub) < kSubFromPlayerLevel)) {
    const uint32_t couch = cursor->couch != 0 && type != kCursorToolPacket ? 1u : 0u;
    level = player::playerGetToolLevel(owner, type, couch);
  }
  if (const int32_t bag = static_cast<int32_t>(level); type == kCursorToolBag && entity::IsAddedBag(bag)) {
    cursorInstOpenToolEx(cursor, kind, kBagLevelBait, 0, &bag, static_cast<uint32_t>(sizeof(bag)));
    return 1;
  }
  // Native only: a mod's packet is the packet tool at its base's level, so a swap between two of one base opens the tool
  // again, with the size it opens at.
  if (const uint32_t size = static_cast<uint32_t>(kPacketToolBig); type == kCursorToolPacket && modding::packets::TakeChoice(cursor, level)) {
    cursorInstOpenToolEx(cursor, kind, level, 0, &size, static_cast<uint32_t>(sizeof(size)));
    return 1;
  }
  cursorInstOpenToolEx(cursor, kind, level, 0, nullptr, 0);
  return 1;
}
DETIP_NATIVE(sub_822C8510, cursor_meHotSwapTool);

// cursor_meTickToolOpeningClosing(cursor): while a tool opens (mode 2) its timer runs down and the tool is told its
// progress and the opening curve there (at least 0.01); once done the cursor is back in mode 1 and the tool's avatar
// blocks the path finder (for the hand or the cursor tool, type 7, the marker's path object is freed instead). The
// marker's path object then follows the position while the hand or the cursor tool is out.
void cursor_meTickToolOpeningClosing(cursorInst_s* cursor) {
  if (cursor->mode == kCursorModeOpeningTool) {
    const float step = SceneStep(cursor->base.scene);
    const float left = cursor->toolTime - step;
    cursor->toolTime = left;
    if (left > 0.0f) {
      const float progress = 1.0f - left / cursor->toolOpenTime;
      float curve = ml::mlSplineCatmullRom(kCursorCurveKeys, progress, cursor->toolCurve, 0);
      if (!(curve > 0.0f)) {
        curve = kToolCurveFloor;
      }
      cursorTool_s* tool = cursor->tool;
      tool->funcs.setOpenClose(tool, progress, curve);
    } else {
      cursor_meSetCursorMode(cursor, kCursorModeTool, 0);
      cursorTool_s* tool = cursor->tool;
      const int32_t type = tool->type;
      if (type != kCursorToolCursor && type != kCursorToolCamera) {
        cursorMarkerPickedUpAffectAStar(cursor->marker, tool->avatar, 1, 1);
      } else {
        cursorMarker_s* marker = cursor->marker;
        Ptr<scene::scenePathObject_s>* path = cursorMarkerGetPathObject(marker);
        if (*path != nullptr) {
          (*path)->avatar = nullptr;
          scene::scenePathObjectFree(*cursorMarkerGetPathObject(marker));
          *cursorMarkerGetPathObject(marker) = nullptr;
        }
      }
    }
  }
  // Retail quirk: the tool is read without a null check (the guest reads its low memory, which holds 0). Natively that
  // would crash, so no tool reads as type 0 and goes on as the hand does.
  const cursorTool_s* held = cursor->tool;
  const int32_t type = held != nullptr ? held->type : kCursorToolCursor;
  if (type != kCursorToolCursor && type != kCursorToolCamera) {
    return;
  }
  scene::scenePathObject_s* path = *cursorMarkerGetPathObject(cursor->marker);
  if (path == nullptr || path->avatar == nullptr) {
    return;
  }
  avatar::avatarPathObjectTickEx(path, &cursor->position, kPathRadius, kPathHeight);
}
DETIP_NATIVE(sub_822C81A0, cursor_meTickToolOpeningClosing);

// cursor_meSetAppearanceForTarget(cursor, target): the marker's appearance: the tool's for the target (its wedges also
// filled with the cookie cutter's colours by a couch cursor, but not for a spade in its modes 16 and 29),
// or the no tool appearance (its record cursorAppearanceAsset_s); the tokens' waist sizes refreshed.
void cursor_meSetAppearanceForTarget(cursorInst_s* cursor, avatarInst_s* target) {
  cursorTool_s* tool = cursor->tool;
  cursorMarker_s* marker = cursor->marker;
  cursorAppearance_s appearance{};
  uint32_t shown;
  cursorColoursAppearanceBegin();  // native only: the player's cursor colours
  if (tool != nullptr) {
    shown = tool->funcs.setAppearance(tool, target, &appearance);
    bool own = false;
    if (cursor->couch != 0) {
      cursorTool_s* current = cursor->tool;
      own = true;
      if (current->type == kCursorToolSpade) {
        const int32_t state = entity::SpadeOf(current->avatar)->mode;
        own = !(state == kSpadeModeOwnLookA || state == kSpadeModeOwnLookB);
      }
    }
    if (own) {
      cursorCookieCutterFillAppearance(cursor, reinterpret_cast<cursorCookieCutterAppearance_s*>(&appearance));
    }
  } else {
    char name[kAppearanceNameSize];
    libcmt::strncpy_s(name, kAppearanceNameSize, kNoToolAppearance, kAppearanceNameSize - 1);
    const auto* data = static_cast<const cursorAppearanceAsset_s*>(asset::assetManOpen(name));
    CopyAppearance(*data, &appearance);
    asset::assetManCloseData(data);
    shown = 1;
  }
  cursorMarker_s* tokens = cursor->marker;
  avatarInst_s* first = cursorMarkerGetWedge(tokens, 0);
  entity::CursorAvatarOf(first)->size.smartSize = 1;
  entity::entityAvatarPinataCursor_meGetTargetWaistSize(first, 0);
  avatarInst_s* second = cursorMarkerGetWedge(tokens, 1);
  entity::CursorAvatarOf(second)->size.smartSize = 1;
  entity::entityAvatarPinataCursor_meGetTargetWaistSize(second, 0);
  cursorMarkerSetAppearance(marker, &appearance, shown);
  cursorColoursAppearanceSet(cursor, target, shown != 0);  // native only: the player's cursor colours, or the target's own
}
DETIP_NATIVE(sub_822C8C38, cursor_meSetAppearanceForTarget);

// cursor_meInstDraw(cursor, pass): in pass 1 the tool drawn at full alpha (unless held) and the marker's accessory
// (mode 8, or 14 with one shown) or crate (mode 19); in pass 2 the cursor's own sprites.
void cursor_meInstDraw(cursorInst_s* cursor, uint32_t pass) {
  if (pass != 1) {
    if (pass == 2) {
      cursor_meDrawSprites(cursor);
    }
    return;
  }
  cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->held == 0) {
    cursorTool_s* drawn = cursor->tool;
    drawn->funcs.draw(drawn, 1.0f);
  }
  cursorMarker_s* marker = cursor->marker;
  if (marker == nullptr) {
    return;
  }
  switch (cursorMarkerGetMode(marker)) {
    case kMarkerModeAccessory:
      cursorMarker_meDrawAccessory(marker);
      break;
    case kMarkerModeAccessoryShown:
      if (cursorMarkerGetAccessoryShown(marker) != 0) {
        cursorMarker_meDrawAccessory(marker);
      }
      break;
    case kMarkerModeCrate:
      cursorMarker_meDrawCrate(marker);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_822C8B08, cursor_meInstDraw);

}  // namespace detip::native::cursor
