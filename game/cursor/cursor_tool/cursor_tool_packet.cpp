// cursor_tool_packet, native: the seed packet tool: its function table, init (the packet's size, its use action and
// scales), position and rotation, appearance and busy state, and its message handler (put away, or swapped between
// the small and the big packet) (stage 1 game/cursor/cursor_tool/cursor_tool_packet.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_packet.h"
#include "game/cursor/cursor_tool/cursor_tool_packet_types.h"
#include "game/cursor/cursor_tool/cursor_tool_spade_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_wateringcan.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet_types.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_constants.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

// The packet avatar's use action (its action group 3, slot 3), asked with message 296: 169 for the big packet, 170 for
// the small one.
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kActionGroupUse = 3;
constexpr uint32_t kActionSlotUse = 3;
constexpr uint32_t kActionBigPacket = 169;

// The messages the tool takes: a button released over it (supportPinataMsgAction_s, the button its action's word, 220
// without one; handled in its answer), the packet avatar's message 313 and the drop (660, +12 set when it was in use).
constexpr uint32_t kMsgButtonUp = 295;
constexpr uint32_t kMsgAvatar = 313;
constexpr uint32_t kMsgDropped = 660;
constexpr uint32_t kNoButton = 220;
constexpr uint32_t kButtonPutAway = 16;
constexpr uint32_t kButtonPutAwayToo = 82;
constexpr uint32_t kButtonPacketA = 27;
constexpr uint32_t kButtonPacketB = 28;
constexpr uint32_t kButtonSmallPacket = 169;
constexpr uint32_t kButtonBigPacket = 170;
constexpr uint32_t kNoPour = 0xFFFFFFFFu;

// The packet's appearance asset by the tool's level (22 to 25), else the plain packet's (aid names, a raw asset record
// each: cursorAppearance_s).
constexpr int32_t kAppearanceFirstLevel = 22;
constexpr const char* kAppearanceNames[] = {
    "aid_misc_pinata_cursor_marker_appearance_packetgrass",
    "aid_misc_pinata_cursor_marker_appearance_packetgrasslong",
    "aid_misc_pinata_cursor_marker_appearance_packetsand",
    "aid_misc_pinata_cursor_marker_appearance_packetsnow",
};
constexpr const char* kAppearancePlain = "aid_misc_pinata_cursor_marker_appearance_packet";
constexpr uint32_t kAppearanceKinds = 4;

// The button a tool message carries.
uint32_t MessageButton(const support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  return action != nullptr ? action->action : kNoButton;
}

// The message handed on to the packet avatar.
void ForwardToAvatar(cursorTool_s* tool, obj::objMsg_s* msg) {
  obj::objInst_s* avatar = &tool->avatar->objectInstance;
  avatar->func->message(avatar, msg);
}

// The packet swapped for the other size: the swap sent to the other boxes, and the tool opened again at that size
// (handed over as its data) unless it is that size already.
void SwapPacketSize(cursorTool_s* tool, uint32_t big) {
  cursorNetSyncSendCycleTool(tool->cursor, big);
  const uint32_t size = big;
  if (PacketToolOf(tool)->size == static_cast<int32_t>(big)) {
    return;
  }
  cursorInstOpenToolEx(tool->cursor, static_cast<uint32_t>(tool->type), static_cast<uint32_t>(tool->level), 1, &size, static_cast<uint32_t>(sizeof(size)));
}

}  // namespace

// cursorToolPacketInit(tool, classParams, instParams, data): the packet's size from the data (big without one), the
// packet avatar told whether it is the big packet and its use action set to match (asked with message 296, changed
// only when it differs), the scales taken from the instance parameters, the size's game scale handed to the avatar's
// juice and its scale to the avatar's target area, and the tool set up.
void cursorToolPacketInit(cursorTool_s* tool, [[maybe_unused]] const void* classParams, const void* instParams, const void* data) {
  cursorToolPacket_s* packet = PacketToolOf(tool);
  const auto* params = static_cast<const cursorToolPacketInstParamsRecord_s*>(instParams);
  const auto* size = static_cast<const uint32_t*>(data);
  packet->size = size != nullptr ? static_cast<int32_t>(*size) : kPacketToolBig;
  avatarInst_s* avatar = tool->avatar;
  entity::entityAvatarPinataPacketInst_s* part = entity::PacketOf(avatar);
  part->unknown_EC8 = packet->size == kPacketToolBig ? 1u : 0u;
  // The action the query fills (the original's frame slot, which it does not clear first).
  support::supportPinataActionExec_s value{};
  support::supportPinataMsgActionQuery_s query{};
  obj::objMsgInit(&query.head, kMsgActionQuery);
  query.group = kActionGroupUse;
  query.slot = kActionSlotUse;
  query.action = &value.action;
  query.answer = 0;
  obj::objInst_s* inst = &avatar->objectInstance;
  inst->func->message(inst, &query.head);
  const uint32_t wanted = (part->unknown_EC8 == 0 ? 1u : 0u) + kActionBigPacket;
  if (static_cast<int32_t>(value.action) != static_cast<int32_t>(wanted)) {
    value.action = wanted;
    value.unknown_0C = 1;
    support::supportPinataMsg_Send_ActionModify(avatar, kActionGroupUse, kActionSlotUse, &value.action);
  }
  packet->bigScale = params->bigScale;
  const float bigGameScale = params->bigGameScale;
  packet->bigGameScale = bigGameScale;
  packet->smallScale = params->smallScale;
  const float smallGameScale = params->smallGameScale;
  packet->smallGameScale = smallGameScale;
  const bool big = packet->size == kPacketToolBig;
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(tool->avatar->_teamData.get());
  pinatajuice::pinatajuiceSetGameScale(juice, big ? bigGameScale : smallGameScale);
  const float scale = packet->size == kPacketToolBig ? packet->bigScale : packet->smallScale;
  entity::PacketOf(tool->avatar)->targetArea = scale;
  if (packet->setUp != 1) {
    packet->setUp = 1;
  }
}
DETIP_NATIVE(sub_822EBCC0, cursorToolPacketInit);

// cursorToolPacketSetPosRot(tool, pos, rot, offset, offsetRot): the packet avatar moved to the offset (turned half a
// circle back), and its target moved on to the cursor's position (entityAvatarPinataPacketSetTargetEx unforced, which
// the original inlines: nothing when it is near the old one, else whether it can pour there and the old target kept).
void cursorToolPacketSetPosRot(cursorTool_s* tool, const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot) {
  ml::mlRot_s turned{};
  turned = {offsetRot->p, offsetRot->y - ml::kPi, offsetRot->r};
  // The native message still takes the rotation's address as a word (consolidation retypes it).
  support::supportPinataMsg_Send_SetXZ(tool->avatar, offset, &turned);
  entity::entityAvatarPinataPacketSetTargetEx(tool->avatar, pos, 0);
}
DETIP_NATIVE(sub_822EBDF8, cursorToolPacketSetPosRot);

// cursorToolPacketSetAppearance(tool, target, appearance): the appearance asset of the packet's kind (by the tool's
// level) copied out, with the size's scale as the seed hole's radius and the pond hole's reach. Returns 1. The
// original copies the name into a 128 byte buffer first, and copies the asset without testing it.
uint32_t cursorToolPacketSetAppearance(cursorTool_s* tool, [[maybe_unused]] avatarInst_s* target, cursorAppearance_s* appearance) {
  const uint32_t kind = static_cast<uint32_t>(tool->level - kAppearanceFirstLevel);
  const char* name = kind < kAppearanceKinds ? kAppearanceNames[kind] : kAppearancePlain;
  const auto* record = static_cast<const cursorAppearanceAsset_s*>(asset::assetManOpen(name));
  CopyAppearance(*record, appearance);
  asset::assetManCloseData(record);
  const cursorToolPacket_s* packet = PacketToolOf(tool);
  const float scale = packet->size == kPacketToolBig ? packet->bigScale : packet->smallScale;
  appearance->seedHoleRadius = scale;
  appearance->pondHoleReach = scale;
  return 1;
}
DETIP_NATIVE(sub_822EC3C8, cursorToolPacketSetAppearance);

// _cursorToolPacketSetFunctionTable(tool): the packet's tool functions (the bag's open and close state).
void _cursorToolPacketSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolPacketInit;
  funcs.kill = cursorToolNullKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolNullTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolPacketSetPosRot;
  funcs.setOpenClose = cursorToolBagSetOpenCloseState;
  funcs.message = cursorToolPacketMessage;
  funcs.targetChange = cursorToolPacketTargetChange;
  funcs.setAppearance = cursorToolPacketSetAppearance;
  funcs.getIsBusy = cursorToolPacketGetIsBusy;
  funcs.setEnabled = cursorToolNullSetEnabled;
}
DETIP_NATIVE(sub_822EBC18, _cursorToolPacketSetFunctionTable);

// cursorToolPacketGetIsBusy(tool): 1 while the packet avatar is picked up, pouring or sucking (its modes 2 to 7).
int32_t cursorToolPacketGetIsBusy(cursorTool_s* tool) {
  const uint32_t mode = static_cast<uint32_t>(entity::PacketOf(tool->avatar)->mode);
  return mode >= static_cast<uint32_t>(entity::kPacketModePickedUp) && mode <= static_cast<uint32_t>(entity::kPacketModeSuckOutOf) ? 1 : 0;
}
DETIP_NATIVE(sub_822EC4E8, cursorToolPacketGetIsBusy);

// cursorToolPacketMessage(tool, msg): a button released over the packet, not yet handled: 16 and 82 put it away (any
// pour stopped, the plain cursor opened again, the message handled), 27 and 28 go to the packet avatar, 169 and 170
// swap to the small or the big packet (handled). Message 313, and 660 once handled, go to the packet avatar.
void cursorToolPacketMessage(cursorTool_s* tool, obj::objMsg_s* msg) {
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
  switch (MessageButton(action)) {
    case kButtonPutAway:
    case kButtonPutAwayToo: {
      uint32_t& pourStart = entity::entityAvatarPinataPacketPourStartTick();
      if (pourStart != kNoPour) {
        pourStart = kNoPour;
      }
      cursorInstOpenToolEx(tool->cursor, 0, 1, 1, nullptr, 0);
      action->answer = 1;
      break;
    }
    case kButtonPacketA:
    case kButtonPacketB:
      ForwardToAvatar(tool, msg);
      break;
    case kButtonSmallPacket:
      SwapPacketSize(tool, static_cast<uint32_t>(kPacketToolSmall));
      action->answer = 1;
      break;
    case kButtonBigPacket:
      SwapPacketSize(tool, static_cast<uint32_t>(kPacketToolBig));
      action->answer = 1;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_822EBFE0, cursorToolPacketMessage);

}  // namespace detip::native::cursor
