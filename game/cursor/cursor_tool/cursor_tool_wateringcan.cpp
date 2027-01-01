// cursor_tool_wateringcan, native: the watering can tool: its finished and dose callbacks on the can avatar, its scale
// and appearance, whether it is busy pouring, its message handler and the dose shown on the marker's rings as it
// changes; and the packet's target change, which stage 1 has here (stage 1
// game/cursor/cursor_tool/cursor_tool_wateringcan.cpp).

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_fertiliser.h"
#include "game/cursor/cursor_tool/cursor_tool_spade_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_wateringcan.h"
#include "game/cursor/cursor_tool/cursor_tool_wateringcan_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr uint32_t kColourSolidWhite = 0xFFFFFFFFu;  // ColourSolidWhite (0x820E8FF8)

// The messages the tool takes: a button released over it (supportPinataMsgAction_s, the button its action's word, 220
// without one; handled in its answer), the can avatar's message 313 and the drop (660, +12 set when it was in use).
constexpr uint32_t kMsgButtonUp = 295;
constexpr uint32_t kMsgAvatar = 313;
constexpr uint32_t kMsgDropped = 660;
constexpr uint32_t kNoButton = 220;
constexpr uint32_t kButtonPutAway = 16;
constexpr uint32_t kButtonPutAwayToo = 82;
constexpr uint32_t kButtonCanFirst = 27;
constexpr uint32_t kButtonCanLast = 30;

// The cursor's tool asked for once the can is finished is the plain cursor (type 0, level 1).
constexpr int32_t kPlainCursorSub = 1;

// The dose's slots on the marker's two rings: eight wedges on each, the slots alternating between the carrier's ring
// (wedge avatar 1) and the tokens' ring (wedge avatar 0).
constexpr int32_t kDoseSlots = 16;

// The button a tool message carries.
uint32_t MessageButton(const support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  return action != nullptr ? action->action : kNoButton;
}

// The message handed on to the can avatar.
void ForwardToAvatar(cursorTool_s* tool, obj::objMsg_s* msg) {
  obj::objInst_s* avatar = &tool->avatar->objectInstance;
  avatar->func->message(avatar, msg);
}

// A wedge's fill: the original clamps the ring's alpha with two fsel whose operands make it 1 whatever it is, except a
// NaN, which it keeps.
float ClampFill(float fill) {
  return std::min(std::max(fill, 1.0f), 1.0f);
}

}  // namespace

// _cursorToolWateringCanSetFunctionTable(tool): the watering can's tool functions (the fertiliser's kill and open and
// close state, the packet's target change).
void _cursorToolWateringCanSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolWateringCanInit;
  funcs.kill = cursorToolFertiliserKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolNullTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolWateringCanSetPosRot;
  funcs.setOpenClose = cursorToolFertiliserSetOpenCloseState;
  funcs.message = cursorToolWateringCanMessage;
  funcs.targetChange = cursorToolPacketTargetChange;
  funcs.setAppearance = cursorToolWateringCanSetAppearance;
  funcs.getIsBusy = cursorToolWateringCanGetIsBusy;
  funcs.setEnabled = cursorToolNullSetEnabled;
}
DETIP_NATIVE(sub_822ED508, _cursorToolWateringCanSetFunctionTable);

// _cursorToolWateringCanGetSize(): the watering can's size.
uint32_t _cursorToolWateringCanGetSize() {
  return static_cast<uint32_t>(sizeof(cursorToolWateringCan_s));
}
DETIP_NATIVE(sub_822ED5B0, _cursorToolWateringCanGetSize);

// cursorToolWateringCanInit(tool, classParams, instParams, data): the can's finished callback set, its refill rate the
// stats' rate scaled by the class parameters, its dose callback set and run at once, the tool not finished, and the
// scale from the instance parameters kept as the tool's and the can's target area. The original reads the stats
// without testing them.
void cursorToolWateringCanInit(cursorTool_s* tool, const void* classParams, const void* instParams, [[maybe_unused]] const void* data) {
  cursorToolWateringCan_s* wateringCan = WateringCanToolOf(tool);
  const float scaleRate = static_cast<const cursorToolWateringCanClassParamsRecord_s*>(classParams)->refillRateScale;
  entity::WateringCanOf(tool->avatar)->stopCallback = cursorToolWateringCan_meWateringCanFinishedCallback;
  entity::WateringCanOf(tool->avatar)->callbackContext = tool;
  avatarInst_s* can = tool->avatar;
  const stats::statsAvatarWateringCan_s* stats = entity::WateringCanStats(can);
  entity::WateringCanOf(can)->dose.refillRate = stats->refillRate * scaleRate;
  avatarInst_s* avatar = tool->avatar;
  entity::entityAvatarPinataWateringCanInst_s* part = entity::WateringCanOf(avatar);
  part->waterCallbackData = tool;
  part->waterCallback = cursorToolWateringCan_meWateringCanDoseChangedCallback;
  cursorToolWateringCan_meWateringCanDoseChangedCallback(avatar, part->dose.current, part->dose.max, part->dose.infinite, tool);
  avatarInst_s* again = tool->avatar;
  wateringCan->finished = 0;
  const float scale = static_cast<const cursorToolWateringCanInstParamsRecord_s*>(instParams)->scale;
  wateringCan->scale = scale;
  entity::WateringCanOf(again)->target.area = scale;
}
DETIP_NATIVE(sub_822ED5B8, cursorToolWateringCanInit);

// cursorToolWateringCanSetPosRot(tool, pos, rot, offset, offsetRot): the can moved to the offset, and its target kept
// when the cursor moved far enough.
void cursorToolWateringCanSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot) {
  // The native message still takes the rotation's address as a word (consolidation retypes it).
  support::supportPinataMsg_Send_SetXZ(tool->avatar, offset, offsetRot);
  avatarInst_s* avatar = tool->avatar;
  ml::mlVec* last = &entity::WateringCanOf(avatar)->target.pos;
  if (ml::mlNetVecIsNear(pos, last, avatar->scene) != 0) {
    return;
  }
  *last = *pos;
}
DETIP_NATIVE(sub_822ED688, cursorToolWateringCanSetPosRot);

// cursorToolPacketTargetChange(tool, info, current, suck, removing): the cursor's own target change. Returns 1 when
// that took the target or the old one is being removed.
uint32_t cursorToolPacketTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing) {
  const uint32_t taken = cursorToolMimicTargetChange(tool, info, current, suck);
  if (taken != 0 || removing != 0) {
    return 1;
  }
  return taken;
}
DETIP_NATIVE(sub_822ED988, cursorToolPacketTargetChange);

// cursorToolWateringCanSetAppearance(tool, target, appearance): the default appearance with the can's scale as the
// seed hole's radius and the pond hole's reach, and whether the can never runs dry in the three words after them.
// Returns that flag.
uint32_t cursorToolWateringCanSetAppearance(cursorTool_s* tool, avatarInst_s* target, cursorAppearance_s* appearance) {
  const uint32_t infinite = entity::WateringCanOf(tool->avatar)->dose.infinite;
  cursorToolGetDefaultAppearance(tool, target, appearance);
  const float scale = WateringCanToolOf(tool)->scale;
  appearance->seedHoleRadius = scale;
  std::memcpy(appearance->unknown_24, &infinite, sizeof(infinite));
  appearance->pondHoleReach = scale;
  std::memcpy(appearance->unknown_50, &infinite, sizeof(infinite));
  appearance->unknown_58 = infinite;
  return infinite;
}
DETIP_NATIVE(sub_822ED9C8, cursorToolWateringCanSetAppearance);

// cursorToolWateringCanGetIsBusy(tool): 1 while the can pours into, pours, pours into again or pours again.
int32_t cursorToolWateringCanGetIsBusy(cursorTool_s* tool) {
  switch (entity::WateringCanOf(tool->avatar)->mode) {
    case entity::kWateringCanModePourInto:
    case entity::kWateringCanModePour:
    case entity::kWateringCanModePourIntoAgain:
    case entity::kWateringCanModePourAgain:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822EDA10, cursorToolWateringCanGetIsBusy);

// cursorToolWateringCan_meWateringCanFinishedCallback(can, context): a finished can (the context is the tool): unless
// the cursor's tool is the plain cursor already, the plain cursor is asked for, the tool killed (the explodo run) and
// the cursor put back to mode 0, then to mode 2 (the tool opening).
void cursorToolWateringCan_meWateringCanFinishedCallback([[maybe_unused]] avatarInst_s* can, void* context) {
  auto* tool = static_cast<cursorTool_s*>(context);
  if (WateringCanToolOf(tool)->finished != 1) {
    return;
  }
  cursorInst_s* cursor = tool->cursor;
  const cursorTool_s* open = cursor->tool;
  if (open != nullptr && open->type == kCursorToolCursor && open->level == kPlainCursorSub) {
    return;
  }
  cursor->nextSub = kPlainCursorSub;
  cursor->nextKind = kCursorToolCursor;
  if (open != nullptr) {
    cursorToolKill(&cursor->tool, 1);
    cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
  }
  cursor_meSetCursorMode(cursor, kCursorModeOpeningTool, 0);
}
DETIP_NATIVE(sub_822EDA70, cursorToolWateringCan_meWateringCanFinishedCallback);

// cursorToolWateringCanMessage(tool, msg): a button released over the can, not yet handled: 16 and 82 put the can away
// (the plain cursor opened again, the message handled), 27 to 30 go to the can avatar. Message 313, and 660 once
// handled, go to the can avatar too.
void cursorToolWateringCanMessage(cursorTool_s* tool, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatar || (id == kMsgDropped && reinterpret_cast<const entity::entityAvatarPinataPacketMsgDropped_s*>(msg)->inUse != 0)) {
    ForwardToAvatar(tool, msg);
    return;
  }
  if (id != kMsgButtonUp) {
    return;
  }
  auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  if (action->answer != 0) {
    return;
  }
  const uint32_t button = MessageButton(action);
  if (button == kButtonPutAway || button == kButtonPutAwayToo) {
    cursorInstOpenToolEx(tool->cursor, 0, 1, 1, nullptr, 0);
    action->answer = 1;
    return;
  }
  if (button >= kButtonCanFirst && button <= kButtonCanLast) {
    ForwardToAvatar(tool, msg);
  }
}
DETIP_NATIVE(sub_822ED790, cursorToolWateringCanMessage);

// cursorToolWateringCan_meWateringCanDoseChangedCallback(can, current, max, infinite, data): unless the can never runs
// dry, the dose shown on the marker's rings (data is the tool): the first `current` slots in the appearance's full
// colour, the rest up to `max` in its partial colour, the others white, each wedge's alpha its ring's fill clamped.
void cursorToolWateringCan_meWateringCanDoseChangedCallback([[maybe_unused]] avatarInst_s* can, uint32_t current, uint32_t max, uint32_t infinite, void* data) {
  if (infinite != 0) {
    return;
  }
  auto* tool = static_cast<cursorTool_s*>(data);
  cursorMarker_s* marker = tool->cursor->marker;
  avatarInst_s* tokens = cursorMarkerGetWedge(marker, 0);
  avatarInst_s* carrier = cursorMarkerGetWedge(marker, 1);
  cursorAppearance_s appearance;
  cursorToolGetDefaultAppearance(tool, tool->avatar, &appearance);
  const int32_t full = static_cast<int32_t>(current);
  const int32_t partial = static_cast<int32_t>(max);
  for (int32_t slot = 0; slot < kDoseSlots; ++slot) {
    avatarInst_s* ring = (slot & 1) == 0 ? carrier : tokens;
    entity::entityAvatarPinataCursorInst_s* rings = entity::CursorAvatarOf(ring);
    entity::entityAvatarPinataCursorWedgeLook_s& look = rings->wedges[slot / 2].target;
    if (slot < full) {
      std::memcpy(&look.colour, appearance.evenCells[0], sizeof(look.colour));
    } else if (slot < partial) {
      std::memcpy(&look.colour, appearance.oddCells[0], sizeof(look.colour));
    } else {
      std::memcpy(&look.colour, &kColourSolidWhite, sizeof(look.colour));
    }
    look.alpha = ClampFill(rings->alpha.delta);
  }
}
DETIP_NATIVE(sub_822EDB10, cursorToolWateringCan_meWateringCanDoseChangedCallback);

}  // namespace detip::native::cursor
