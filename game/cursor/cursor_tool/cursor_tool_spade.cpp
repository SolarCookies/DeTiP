// cursor_tool_spade, native: the spade tool: the surface monitor's callback, the target's search flags while it digs,
// the cursor's position lock it holds while the spade's position is locked, its target and blade appearance, its open
// state (the spade grown, spun and faded in as it opens), its position (the spade's target position follows the
// cursor), its avatar's insertion (its parts from the player's spade levels) and its message handler (aiming and
// digging an area) (stage 1 game/cursor/cursor_tool/cursor_tool_spade.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_spade.h"
#include "game/cursor/cursor_tool/cursor_tool_spade_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_spade_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr uint32_t kColourSolidWhite = 0xFFFFFFFFu;            // ColourSolidWhite (0x820E8FF8), the tint before its alpha

// The surface tag of the kind a surface monitor's reach covers most (its kinds counted from this tag).
constexpr int32_t kSurfaceTagFirstKind = 664;

// The target's search flags while the spade is out: the avatars it looks for (64, or 8256 while the spade's multi hit
// runs and the tutorial's word is clear), the locations (4 while the tutorial's word is clear, else none), searching
// on.
constexpr uint32_t kSearchAttributes = 64;
constexpr uint32_t kSearchAttributesDigging = 8256;
constexpr uint32_t kSearchLocations = 4;
constexpr uint32_t kSearchOn = 1;

// The messages the tool takes: an avatar's message (293, the avatar at +4), the avatar's action asked (296) and its
// message 313, and a button released over the tool (supportPinataMsgAction_s, the button its action's word, 220 without
// one; handled in its answer).
constexpr uint32_t kMsgAboutAvatar = 293;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgAvatar = 313;
constexpr uint32_t kMsgButtonUp = 295;
constexpr uint32_t kNoButton = 220;
constexpr uint32_t kButtonPutAway = 16;
constexpr uint32_t kButtonPutAwayToo = 82;
constexpr uint32_t kButtonSpadeFirst = 31;
constexpr uint32_t kButtonSpadeLast = 36;
constexpr uint32_t kButtonAim = 37;
constexpr uint32_t kButtonDig = 38;

// The spade level at which it can cut trees.
constexpr uint32_t kCutTreesLevel = 4;

// The button a tool message carries.
uint32_t MessageButton(const support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  return action != nullptr ? action->action : kNoButton;
}

// The message handed on to the spade avatar.
void ForwardToAvatar(cursorTool_s* tool, obj::objMsg_s* msg) {
  obj::objInst_s* avatar = &tool->avatar->objectInstance;
  avatar->func->message(avatar, msg);
}

// The spade avatar given the target's current target and the point it targets.
void TakeCurrentTarget(cursorTool_s* tool) {
  cursorTargetInfo_s info;
  cursorTargetGetTargetInfo(tool->cursor->target, &info);
  entity::entityAvatarPinataSpadeSetTarget(tool->avatar, info.avatar, &info.pos);
}

// The cursor's position lock taken (counted in its hold count) unless it is held already.
void TakePositionLock(cursorInst_s* cursor) {
  if (cursor->locks.position != 0) {
    return;
  }
  const int32_t count = cursor->holdCount;
  cursor->locks.position = 1;
  cursor->holdCount = count + 1;
}

// The cursor's position lock given back when it is held.
void DropPositionLock(cursorInst_s* cursor) {
  if (cursor->locks.position == 0) {
    return;
  }
  const int32_t count = cursor->holdCount;
  cursor->locks.position = 0;
  cursor->holdCount = count - 1;
}

// The spade's player's three spade levels into a, b and c (the profile fills them as head, handle and extra), false
// without a player.
bool GetSpadeLevels(cursorInst_s* cursor, uint32_t* a, uint32_t* b, uint32_t* c) {
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint32_t>(static_cast<uint8_t>(cursor->playerKey)));
  if (player == nullptr) {
    return false;
  }
  player::playerProfileGetSpadeLevels(player->profile, player, a, b, c, static_cast<uint32_t>(cursor->couch));
  return true;
}

// A spade part added to the cursor's tool list and put at the head of its scene's first ignore list.
void AddPart(cursorTool_s* tool, cursorTarget_s* targets, app::appScene_s* scene, avatarInst_s* part) {
  if (part == nullptr) {
    return;
  }
  cursorTargetToolListAddAvatar(targets, part);
  cursorMain_s* cursors = util::SceneCursors(scene);
  cursorTargetListAddAvatarToHead(cursors->ignoreLists[0], part, tool->cursor);
}

}  // namespace

// cursorToolSpadeSetOpenCloseState(tool, progress, curve) (name proposed): the spade avatar scaled to the curve (its
// matrix rebuilt and the scale synced) when it changed, spun by a full turn times the progress (its matrix built), and
// its tint's alpha set from the progress (when it has a tint).
void cursorToolSpadeSetOpenCloseState(cursorTool_s* tool, float progress, float curve) {
  avatarInst_s* avatar = tool->avatar;
  ml::mlVec& scale = avatar->_model.scale;
  if (!(curve == scale.x) || !(curve == scale.y) || !(curve == scale.z)) {
    scale = {curve, curve, curve};
    avatar->_mtx.isValid = 0;
    avatar->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyModelScale;
  }
  ml::mlRot_s pyr{};
  avatar::avatarRotGetPYR(tool->avatar, &pyr);
  pyr.y += progress * ml::kTwoPi;
  avatar::avatarRotSetPYR(tool->avatar, &pyr);
  avatar::avatarMtxBuild(tool->avatar);
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(tool->avatar->_teamData.get());
  if (juice != nullptr) {
    const uint8_t alpha = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(progress * 255.0f)));
    juice->colour.rgb = (kColourSolidWhite & 0xFFFFFF00u) | alpha;
  }
}
DETIP_NATIVE(sub_822EC9C8, cursorToolSpadeSetOpenCloseState);

// _cursorToolSpadeSetFunctionTable(tool): the spade's tool functions.
void _cursorToolSpadeSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolSpadeInit;
  funcs.kill = cursorToolSpadeKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolSpadePreCursorTick;
  funcs.tick = cursorToolSpadeTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolSpadeSetPosRot;
  funcs.setOpenClose = cursorToolSpadeSetOpenCloseState;
  funcs.message = cursorToolSpadeMessage;
  funcs.targetChange = cursorToolSpadeTargetChange;
  funcs.setAppearance = cursorToolSpadeSetAppearance;
  funcs.getIsBusy = cursorToolSpadeGetIsBusy;
  funcs.setEnabled = cursorToolSpadeSetEnabled;
}
DETIP_NATIVE(sub_822EC510, _cursorToolSpadeSetFunctionTable);

// cursorToolSpadeInit(tool, classParams, instParams, data): the surface monitor calls the spade back, the spade learns
// the surface under the cursor (told of it unless it works an area), the search flags are set, the spade opens, the
// target leaves its talking mode for mode 1 (cursorTargetSetMode, which the original inlines) and the spade takes the
// current target.
void cursorToolSpadeInit(cursorTool_s* tool, [[maybe_unused]] const void* classParams, [[maybe_unused]] const void* instParams, [[maybe_unused]] const void* data) {
  cursorToolSpade_s* spadeTool = SpadeToolOf(tool);
  cursorSurfaceMonitor_s* monitor = tool->cursor->surfaceMonitor;
  cursorSurfaceMonitorSetChangedCallback(monitor, cursorToolSpade_meSurfaceChangedCallback, tool);
  avatarInst_s* spade = tool->avatar;
  entity::entityAvatarPinataSpadeInst_s* part = entity::SpadeOf(spade);
  const int32_t mode = part->mode;
  part->surface = cursorSurfaceMonitorGetKindMost(monitor) + kSurfaceTagFirstKind;
  if (mode != entity::kSpadeModeArea) {
    entity::entityAvatarPinataSpadeNotifySurfaceChange(spade);
  }
  spadeTool->digging = 0;
  meSetSearchFlags(tool);
  if (spadeTool->opening != 1) {
    spadeTool->opening = 1;
  }
  cursorTarget_s* target = tool->cursor->target;
  spadeTool->positionLocked = 0;
  spadeTool->digMode = kSpadeToolDigNone;
  cursorTargetSetMode(target, static_cast<uint32_t>(kCursorTargetModeClamp));
  TakeCurrentTarget(tool);
}
DETIP_NATIVE(sub_822EC5B8, cursorToolSpadeInit);

// cursorToolSpadeKill(tool, explode): the surface monitor's callback cleared, the cursor's position lock given back
// when the tool holds it, and the cursor's target tool list cleared.
void cursorToolSpadeKill(cursorTool_s* tool, [[maybe_unused]] uint32_t explode) {
  cursorToolSpade_s* spadeTool = SpadeToolOf(tool);
  cursorSurfaceMonitorSetChangedCallback(tool->cursor->surfaceMonitor, nullptr, nullptr);
  if (spadeTool->positionLocked != 0) {
    DropPositionLock(tool->cursor);
    spadeTool->positionLocked = 0;
  }
  cursorTargetToolListClear(tool->cursor->target);
}
DETIP_NATIVE(sub_822EC6A8, cursorToolSpadeKill);

// cursorToolSpadePreCursorTick(tool): when the spade's position locks or unlocks, the cursor's position lock taken or
// given back with it (the cursor's word at +3868 set to match).
void cursorToolSpadePreCursorTick(cursorTool_s* tool) {
  cursorToolSpade_s* spadeTool = SpadeToolOf(tool);
  const uint32_t locked = entity::entityAvatarPinataSpade_meGetIsPositionLocked(tool->avatar, 0);
  if (static_cast<int32_t>(locked) == spadeTool->positionLocked) {
    return;
  }
  cursorInst_s* cursor = tool->cursor;
  spadeTool->positionLocked = static_cast<int32_t>(locked);
  cursor->deflectionFlag = static_cast<int32_t>(locked);
  if (spadeTool->positionLocked != 0) {
    TakePositionLock(cursor);
  } else {
    DropPositionLock(cursor);
  }
}
DETIP_NATIVE(sub_822EC6F8, cursorToolSpadePreCursorTick);

// cursorToolSpadeTick(tool): the marker's first ring's bumpiness worked out, and the search flags set again when the
// spade starts or stops its multi hit (its modes 13 to 15).
void cursorToolSpadeTick(cursorTool_s* tool) {
  cursorToolSpade_s* spadeTool = SpadeToolOf(tool);
  entity::entityAvatarPinataCursorCalcBumpiness(cursorMarkerGetWedge(tool->cursor->marker, 0));
  const int32_t mode = entity::SpadeOf(tool->avatar)->mode;
  const int32_t digging = mode >= entity::kSpadeModeMultiInto && mode <= entity::kSpadeModeMultiOut ? 1 : 0;
  if (digging == spadeTool->digging) {
    return;
  }
  spadeTool->digging = digging;
  meSetSearchFlags(tool);
}
DETIP_NATIVE(sub_822EC780, cursorToolSpadeTick);

// cursorToolSpadeTargetChange(tool, info, current, suck, removing): the spade's target set; when it took it (or the old
// one is being removed) the target takes no interface and the cursor's new target is sent with the tool's skin and the
// cursor's scene type. Returns 1 then, else 0.
uint32_t cursorToolSpadeTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, [[maybe_unused]] uint32_t* suck, uint32_t removing) {
  const uint32_t taken = entity::entityAvatarPinataSpadeSetTarget(tool->avatar, info->avatar, &info->pos);
  if (taken == 0 && removing == 0) {
    return taken;
  }
  info->interfaceId = kCursorInterfaceNone;
  cursorInst_s* cursor = tool->cursor;
  const int32_t sceneType = util::AppSceneType(cursor->base.scene);
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, tool->avatar.get(), current->avatar.get(), static_cast<uint32_t>(tool->avatarSkin), static_cast<uint32_t>(sceneType));
  return 1;
}
DETIP_NATIVE(sub_822ED058, cursorToolSpadeTargetChange);

// cursorToolSpadeSetAppearance(tool, target, appearance): the blade's appearance, or the default one when the blade
// has none. Returns 1.
uint32_t cursorToolSpadeSetAppearance(cursorTool_s* tool, avatarInst_s* target, cursorAppearance_s* appearance) {
  if (entity::entityAvatarPinataSpadeGetBladeProperties(tool->avatar, appearance) == 0) {
    cursorToolGetDefaultAppearance(tool, target, appearance);
  }
  return 1;
}
DETIP_NATIVE(sub_822ED108, cursorToolSpadeSetAppearance);

// cursorToolSpadeGetIsBusy(tool): whether the spade avatar is busy.
int32_t cursorToolSpadeGetIsBusy(cursorTool_s* tool) {
  return static_cast<int32_t>(entity::entityAvatarPinataSpadeGetIsBusy(tool->avatar));
}
DETIP_NATIVE(sub_822ED150, cursorToolSpadeGetIsBusy);

// cursorToolSpadeSetEnabled(tool, held) (name proposed): the spade's parts shown unless the tool is held.
void cursorToolSpadeSetEnabled(cursorTool_s* tool, uint32_t held) {
  entity::entityAvatarPinataSpadeShowParts(tool->avatar, held == 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_822ED158, cursorToolSpadeSetEnabled);

// cursorToolSpadeCanCutTrees(cursor): 1 when the cursor's player has a spade head of level 4 or more, 0 without a
// player.
uint32_t cursorToolSpadeCanCutTrees(cursorInst_s* cursor) {
  uint32_t head = 0;
  uint32_t handle = 0;
  uint32_t extra = 0;
  // The original hands the last two slots the other way round from cursorToolSpadeAvatarHasBeenInserted; only the
  // head is read.
  if (!GetSpadeLevels(cursor, &head, &extra, &handle)) {
    return 0;
  }
  return head >= kCutTreesLevel ? 1u : 0u;
}
DETIP_NATIVE(sub_822ED168, cursorToolSpadeCanCutTrees);

// meSetSearchFlags(tool): the target's search flags: while the tutorial's word (0x83DC25F0) is clear, location 4 and
// the multi hit's avatars while the spade's multi hit runs (else attribute 64); once it is set, attribute 64 and no
// location; searching on.
void meSetSearchFlags(cursorTool_s* tool) {
  cursorTarget_s* target = tool->cursor->target;
  uint32_t attributes = kSearchAttributes;
  uint32_t locations = 0;
  if (ui::uiTutorialGetReleased() == 0) {
    locations = kSearchLocations;
    if (SpadeToolOf(tool)->digging != 0) {
      attributes = kSearchAttributesDigging;
    }
  }
  target->searchFlags.attributes = attributes;
  target->searchFlags.locations = locations;
  target->searchFlags.ignore = kSearchOn;
}
DETIP_NATIVE(sub_822ED1E8, meSetSearchFlags);

// cursorToolSpade_meSurfaceChangedCallback(surface, data): the spade learns the surface tag under the cursor (data is
// the tool), and is told of it unless it works an area.
void cursorToolSpade_meSurfaceChangedCallback(int32_t surface, void* data) {
  avatarInst_s* spade = static_cast<cursorTool_s*>(data)->avatar;
  entity::entityAvatarPinataSpadeInst_s* part = entity::SpadeOf(spade);
  const int32_t mode = part->mode;
  part->surface = surface;
  if (mode == entity::kSpadeModeArea) {
    return;
  }
  entity::entityAvatarPinataSpadeNotifySurfaceChange(spade);
}
DETIP_NATIVE(sub_822ED248, cursorToolSpade_meSurfaceChangedCallback);

// cursorToolSpadeSetPosRot(tool, pos, rot, offset, offsetRot): the spade moved to the offset, and its target position
// moved on to the cursor's position (entityAvatarPinataSpadeSetTargetPosEx unforced, which the original inlines:
// nothing when it is near the old one, else the nearest hidden item found and handed to the extra part, the blade
// filled from the cursor's area while the spade works one, and the spade's target and abilities refreshed).
void cursorToolSpadeSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot) {
  // The native message still takes the rotation's address as a word (consolidation retypes it).
  support::supportPinataMsg_Send_SetXZ(tool->avatar, offset, offsetRot);
  entity::entityAvatarPinataSpadeSetTargetPosEx(tool->avatar, pos, 0);
}
DETIP_NATIVE(sub_822EC7F0, cursorToolSpadeSetPosRot);

// cursorToolSpadeAvatarHasBeenInserted(tool, avatar) (name proposed): with a player, the spade's head, handle and extra
// set from the cursor's player's spade levels, and (when the cursor has its target) the spade and each of its parts
// added to the target's tool list, each part also put at the head of the avatar's scene's first ignore list.
void cursorToolSpadeAvatarHasBeenInserted(cursorTool_s* tool, avatarInst_s* avatar) {
  app::appScene_s* scene = avatar->scene;
  uint32_t head = 0;
  uint32_t handle = 0;
  uint32_t extra = 0;
  if (!GetSpadeLevels(tool->cursor, &head, &handle, &extra)) {
    return;
  }
  entity::entityAvatarPinataSpadeSetHead(tool->avatar, static_cast<int32_t>(head));
  entity::entityAvatarPinataSpadeSetHandle(tool->avatar, static_cast<int32_t>(handle));
  entity::entityAvatarPinataSpadeSetExtra(tool->avatar, static_cast<int32_t>(extra));
  cursorTarget_s* targets = tool->cursor->target;
  if (targets == nullptr) {
    return;
  }
  cursorTargetToolListAddAvatar(targets, tool->avatar);
  AddPart(tool, targets, scene, entity::SpadeOf(tool->avatar)->parts.head.avatar);
  AddPart(tool, targets, scene, entity::SpadeOf(tool->avatar)->parts.handle.avatar);
  AddPart(tool, targets, scene, entity::SpadeOf(tool->avatar)->parts.extra.avatar);
}
DETIP_NATIVE(sub_822ECAB8, cursorToolSpadeAvatarHasBeenInserted);

// cursorToolSpadeMessage(tool, msg): a button released over the spade, not yet handled: 16 and 82 put it away (the
// plain cursor opened again), 31 to 36 go to the spade avatar, 37 starts aiming at an area's next point when the
// target's candidates hold more than one, and 38 digs (the target's candidates emptied, the cursor's position held)
// when there is a target, else stops; 16, 82, 37 and 38 are handled, the last two after the spade takes the current
// target. Messages 296 and 313, and 293 about another avatar, go to the spade avatar.
void cursorToolSpadeMessage(cursorTool_s* tool, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgAboutAvatar: {
      avatarInst_s* avatar = tool->avatar;
      if (avatar != nullptr && reinterpret_cast<const cursorToolSpadeMsgAvatar_s*>(msg)->avatar.get() != avatar) {
        ForwardToAvatar(tool, msg);
      }
      return;
    }
    case kMsgActionQuery:
    case kMsgAvatar:
      ForwardToAvatar(tool, msg);
      return;
    case kMsgButtonUp:
      break;
    default:
      return;
  }
  auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  if (action->answer != 0) {
    return;
  }
  cursorToolSpade_s* spadeTool = SpadeToolOf(tool);
  const uint32_t button = MessageButton(action);
  if (button == kButtonPutAway || button == kButtonPutAwayToo) {
    cursorInstOpenToolEx(tool->cursor, 0, 1, 1, nullptr, 0);
    action->answer = 1;
    return;
  }
  if (button >= kButtonSpadeFirst && button <= kButtonSpadeLast) {
    ForwardToAvatar(tool, msg);
    return;
  }
  if (button == kButtonAim) {
    // The candidates list's back links followed to their end, and the nodes after it counted.
    cursorTarget_s* target = tool->cursor->target;
    auto* last = reinterpret_cast<cursorTargetListNode_s*>(target->candidates.get());
    for (cursorTargetListNode_s* back = last->previous; back != nullptr; back = back->previous) {
      last = back;
    }
    uint32_t count = 0;
    for (cursorTargetListNode_s* node = last->next; node != nullptr; node = node->next) {
      ++count;
    }
    if (count > 1) {
      spadeTool->digMode = kSpadeToolDigAiming;
      cursorTargetSetMode(target, static_cast<uint32_t>(kCursorTargetModeView));
      TakeCurrentTarget(tool);
    }
    action->answer = 1;
    return;
  }
  if (button == kButtonDig) {
    cursorInst_s* cursor = tool->cursor;
    cursorTarget_s* target = cursor->target;
    if (target->info.avatar.get() != nullptr) {
      spadeTool->digMode = kSpadeToolDigDigging;
      // Mode 0 also empties the candidates.
      cursorTargetSetMode(target, static_cast<uint32_t>(kCursorTargetModeNone));
      TakePositionLock(cursor);
      spadeTool->positionLocked = 1;
    } else {
      spadeTool->digMode = kSpadeToolDigNone;
      cursorTargetSetMode(target, static_cast<uint32_t>(kCursorTargetModeClamp));
    }
    TakeCurrentTarget(tool);
    action->answer = 1;
  }
}
DETIP_NATIVE(sub_822ECC48, cursorToolSpadeMessage);

}  // namespace detip::native::cursor
