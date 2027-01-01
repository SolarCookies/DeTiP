// action_netsync, native: the actions of an actor across the network: an action, an ability change and an interface
// override sent to every member of the running session, and their handlers on the machines that receive them.

#include "game/action/action_netsync.h"

#include <cstring>

#include "core/native.h"
#include "game/action/action_netsync_pending.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_msg_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::action {

namespace {

// The action messages: an action (309), a tool action (310), an ability change (311) and an interface override (312),
// all on channel 6.
constexpr uint32_t kMsgAction = 309;
constexpr uint32_t kMsgAbility = 311;
constexpr uint32_t kMsgOverrideInterface = 312;

// The pinata packs the actions use: the action's message id and trigger (+0), the interface's trigger (+32), its flag
// (+48) and the kind a tool holds (+64).
constexpr uint32_t kActionPack = 0x000;
constexpr uint32_t kTriggerPack = 0x020;
constexpr uint32_t kFlagPack = 0x030;
constexpr uint32_t kHeldKindPack = 0x040;

constexpr uint32_t kCommandInterface = 21;  // the command an interface override carries
constexpr uint32_t kOverrideTrigger = 3;

// The messages meDoAction sends: start (294), stop (295) and a query (298).
constexpr uint32_t kMsgActionStart = 294;
constexpr uint32_t kMsgActionStop = 295;
constexpr uint32_t kMsgActionQuery = 298;

// Pinata tags whose interface pip closes when their interface is overridden off.
constexpr int32_t kTagPipFirst = 390;
constexpr int32_t kTagPipLast = 393;
constexpr int32_t kTagPipOther = 403;

// The app scene type of the garden, whose cursors a tool action moves.
constexpr int32_t kSceneTypeGarden = 1;

// The kinds a cursor's tool holds: none, and the avatar its marker picked up.
constexpr int32_t kHeldKindNone = 8;
constexpr int32_t kHeldKindMarker = -1;

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &reinterpret_cast<const obj::objInst_s*>(avatar)->_id.complete;
}

const net::netPackInst_s* Pack(uint32_t offset) {
  return net::netPackPinataGetPack(offset);
}

// The garden scene's cursors on the app scene stack, null without a garden.
cursor::cursorMain_s* GardenCursors() {
  app::appScene_s* scene = app::appSceneGetSceneById(kSceneTypeGarden);
  return scene != nullptr ? scene::scenePinataGetCursorMain(scene->game) : nullptr;
}

}  // namespace

// actionNetSyncSendAbility(inst, command, ability) (name proposed): the actor's ability change (its avatar id, the
// command and the ability) sent to the running session (message 311).
void actionNetSyncSendAbility(avatar::avatarInst_s* inst, uint32_t command, uint32_t ability) {
  uint8_t* buffer = net::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(inst), 0u, 1u);
  const uint32_t bits = net::netPackPinataCompressActionCommandAndAbilityTo(buffer, command, static_cast<int32_t>(ability), net::kGameIdBits) + net::kGameIdBits;
  net::SendToSessionMembers(kMsgAbility, buffer, bits);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822AF288, actionNetSyncSendAbility);

// meHandleActionCommandAbility(msg, msgOffset): an ability change from another machine, given to the actor when it is
// here.
void meHandleActionCommandAbility(const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t* buffer = net::UnpackLiveMsg(msg, msgOffset);
  obj::gameIdComplete_s id = {};
  net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1u, 1u);
  uint32_t command = 0;
  uint32_t ability = 0;
  net::netPackPinataCompressActionCommandAndAbilityFrom(buffer, &command, &ability, net::kGameIdBits);
  net::ReleaseDataBuffer(buffer);
  if (owner != nullptr) {
    support::supportPinataMsg_Send_AbilityModify(owner, command, ability);
  }
}
DETIP_NATIVE(sub_822AF3F0, meHandleActionCommandAbility);

// actionNetSyncSendOverrideInterfaceAction(inst, [unused] x2, ability): the interface command (21) with the ability,
// trigger 3 and the flag set sent to the running session (message 312).
void actionNetSyncSendOverrideInterfaceAction(avatar::avatarInst_s* inst, [[maybe_unused]] uint32_t unused1, [[maybe_unused]] uint32_t unused2, uint32_t ability) {
  uint8_t* buffer = net::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(inst), 0u, 1u);
  uint32_t bits = net::netPackPinataCompressActionCommandAndAbilityTo(buffer, kCommandInterface, static_cast<int32_t>(ability), net::kGameIdBits) + net::kGameIdBits;
  uint32_t value = kOverrideTrigger;
  net::netPackInstCompressTo(Pack(kTriggerPack), buffer, &value, 0u, bits);
  value = 1;
  bits += Pack(kTriggerPack)->sizeInBits;
  net::netPackInstCompressTo(Pack(kFlagPack), buffer, &value, 0u, bits);
  bits += Pack(kFlagPack)->sizeInBits;
  net::SendToSessionMembers(kMsgOverrideInterface, buffer, bits);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822AF4C8, actionNetSyncSendOverrideInterfaceAction);

// meHandleOverrideInterfaceAction(msg, msgOffset): an interface override from another machine: the actor here has its
// action for the trigger queried and modified (the command and the flag), then its ability modified; an interface
// command with ability 0 also closes the pip of the pinatas whose tags have one.
void meHandleOverrideInterfaceAction(const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t* buffer = net::UnpackLiveMsg(msg, msgOffset);
  obj::gameIdComplete_s id = {};
  net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
  uint32_t command = 0;
  uint32_t ability = 0;
  uint32_t trigger = 0;
  uint32_t flag = 0;
  const uint32_t bits = net::netPackPinataCompressActionCommandAndAbilityFrom(buffer, &command, &ability, net::kGameIdBits) + net::kGameIdBits;
  net::netPackInstCompressFrom(Pack(kTriggerPack), buffer, &trigger, 0u, bits);
  net::netPackInstCompressFrom(Pack(kFlagPack), buffer, &flag, 0u, Pack(kTriggerPack)->sizeInBits + bits);
  net::ReleaseDataBuffer(buffer);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1u, 1u);
  if (owner == nullptr) {
    return;
  }
  uint32_t action[4] = {};
  support::supportPinataMsg_Send_ActionQuery(owner, trigger, flag, action);
  action[3] = 1;
  action[0] = command;
  support::supportPinataMsg_Send_ActionModify(owner, trigger, flag, action);
  support::supportPinataMsg_Send_AbilityModify(owner, command, ability);
  const int32_t tag = owner->_pinata.tag;
  if (((tag >= kTagPipFirst && tag <= kTagPipLast) || tag == kTagPipOther) && static_cast<int32_t>(command) == static_cast<int32_t>(kCommandInterface) && ability == 0) {
    ui::Pip__CloseForOwner(owner);
  }
}
DETIP_NATIVE(sub_822AF680, meHandleOverrideInterfaceAction);

// meActionMsgHandler([unused], msg, msgOffset): an action message from another machine, by its id (309 to 312), to its
// handler. Always 0. (The original reads the id into a local it leaves uninitialised; it is cleared here.)
uint32_t meActionMsgHandler([[maybe_unused]] platform::online::liveSessionUser_s* unused, const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t value = 0;
  net::netPackInstCompressFrom(platform::online::liveMsgsInstGetHeaderPack(), reinterpret_cast<const uint8_t*>(msg), &value, 0u, msgOffset);
  switch ((value & 0xFFFF) - kMsgAction) {
    case 0:
      meHandleActionMsg(msg, msgOffset);
      break;
    case 1:
      meHandleToolActionMsg(msg, msgOffset);
      break;
    case 2:
      meHandleActionCommandAbility(msg, msgOffset);
      break;
    case 3:
      meHandleOverrideInterfaceAction(msg, msgOffset);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_822AF808, meActionMsgHandler);

// meHandleActionMsg(msg, msgOffset): an action from another machine (its message id, the command, trigger and ability)
// done by the actor here.
void meHandleActionMsg(const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t* buffer = net::UnpackLiveMsg(msg, msgOffset);
  uint32_t msgId = 0;
  uint32_t trigger = 0;
  uint32_t command = 0;
  uint32_t ability = 0;
  const net::netPackInst_s* actionPack = Pack(kActionPack);
  net::netPackInstCompressFrom(actionPack, buffer, &msgId, 0u, 0u);
  net::netPackInstCompressFrom(actionPack, buffer, &trigger, 1u, 0u);
  const uint32_t packBits = actionPack->sizeInBits;
  const uint32_t bits = net::netPackPinataCompressActionCommandAndAbilityFrom(buffer, &command, &ability, packBits) + packBits;
  support::supportPinataActionExec_s action = {command, trigger, ability, 0u};
  obj::gameIdComplete_s id = {};
  net::netPackCommonAvatarFrom(buffer, &id, bits, 1u);
  net::ReleaseDataBuffer(buffer);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1u, 1u);
  meDoAction(owner, msgId, &action);
}
DETIP_NATIVE(sub_822AF8D0, meHandleActionMsg);

// meHandleToolActionMsg(msg, msgOffset): a tool action from another machine (its message id, the command, trigger and
// ability, the kind the tool holds and the user's session key) for that user's cursor in the garden: the cursor moved
// onto the avatar it points at (targeting it when the avatar is in a scene and allows it) or to the position sent, then
// the action done by what the cursor holds (or the marker's avatar) when its kind is the one sent.
void meHandleToolActionMsg(const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t* buffer = net::UnpackLiveMsg(msg, msgOffset);
  uint32_t msgId = 0;
  uint32_t trigger = 0;
  uint32_t command = 0;
  uint32_t ability = 0;
  const net::netPackInst_s* actionPack = Pack(kActionPack);
  net::netPackInstCompressFrom(actionPack, buffer, &msgId, 0u, 0u);
  net::netPackInstCompressFrom(actionPack, buffer, &trigger, 1u, 0u);
  const uint32_t packBits = actionPack->sizeInBits;
  uint32_t bits = net::netPackPinataCompressActionCommandAndAbilityFrom(buffer, &command, &ability, packBits) + packBits;
  support::supportPinataActionExec_s action = {command, trigger, ability, 0u};
  // The original reads the held kind into the slot that held the ability, which it has already copied.
  uint32_t heldKind = ability;
  const net::netPackInst_s* heldKindPack = Pack(kHeldKindPack);
  net::netPackInstCompressFrom(heldKindPack, buffer, &heldKind, 0u, bits);
  bits += heldKindPack->firstEntry[0].sizeInBits;
  uint8_t sessionKey = 0;
  bits += net::netPackCommonCompressSessionKeyFrom(buffer, &sessionKey, bits);
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(GardenCursors(), sessionKey);
  if (cursor != nullptr) {
    uint32_t flag = command;
    bits += net::netPackPinataCompressBoolFrom(buffer, &flag, bits);
    if (flag != 0) {
      const uint32_t positionBit = net::netPackPinataCompressBoolFrom(buffer, &flag, bits) + bits;
      ml::mlVec position = {};
      if (flag != 0) {
        obj::gameIdComplete_s id = {};
        net::netPackCommonAvatarFrom(buffer, &id, positionBit, 1u);
        avatar::avatarInst_s* avatar = game::gameIdFindOwner(&id, 1u, 1u);
        if (avatar != nullptr) {
          avatar::avatarPosGet(avatar, &position);
          cursor::cursorInstSetPosAndRot(cursor, &position, nullptr, 0u);
          if (avatar->scene != nullptr && avatar->deleteListNode.prevPtr == nullptr) {
            cursor::meFillTargetInfoStructureEx(cursor->target, avatar, nullptr, 0u, 1u);
          }
        }
      } else {
        ml::mlNetPosXZCompressFrom(buffer, &position, positionBit, cursor->base.scene, 0);
        cursor::cursorInstSetPosAndRot(cursor, &position, nullptr, 0u);
      }
    }
    // The original reads a cursor without a tool as kind 8, and then its avatar at guest address 60; natively a cursor
    // without a tool has no avatar.
    const cursor::cursorTool_s* tool = cursor->tool;
    const int32_t kind = tool != nullptr ? tool->type : kHeldKindNone;
    const int32_t wanted = static_cast<int32_t>(heldKind);
    avatar::avatarInst_s* doer = nullptr;
    bool known = true;
    if (kind == wanted) {
      doer = tool != nullptr ? tool->avatar.get() : nullptr;
    } else if (wanted == kHeldKindMarker) {
      doer = cursor::cursorMarkerGetPickedUp(cursor->marker);
    } else {
      known = false;
    }
    if (known && doer != nullptr && doer->scene != nullptr) {
      meDoAction(doer, msgId, &action);
    }
  }
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822AF9F0, meHandleToolActionMsg);

// meDoAction(inst, msgId, action): the action message (294 start, 295 stop or 298 query) sent to the instance's own
// handler, the action's +12 cleared. Nothing without an instance or for another id. The query carries the action's
// trigger number in the message's trigger slot, as a word.
void meDoAction(avatar::avatarInst_s* inst, uint32_t msgId, support::supportPinataActionExec_s* action) {
  if (inst == nullptr) {
    return;
  }
  support::supportPinataMsgAction_s msg = {};
  const int32_t id = static_cast<int32_t>(msgId);
  if (id == static_cast<int32_t>(kMsgActionQuery)) {
    const uint32_t value = action->unknown_04;
    obj::objMsgInit(&msg.head, msgId);
    msg.action = action;
    action->unknown_0C = 0;
    msg.answer = 0;
    msg.secondPlayer = 0;
    std::memcpy(&msg.trigger, &value, sizeof(value));
  } else if (id == static_cast<int32_t>(kMsgActionStop)) {
    obj::objMsgInit(&msg.head, kMsgActionStop);
    msg.action = action;
    msg.trigger = nullptr;
    msg.answer = 0;
    msg.flag = 0xFF;
    msg.secondPlayer = 0;
    action->unknown_0C = 0;
  } else if (id == static_cast<int32_t>(kMsgActionStart)) {
    obj::objMsgInit(&msg.head, kMsgActionStart);
    msg.action = action;
    msg.answer = 0;
    msg.flag = 0xFF;
    msg.secondPlayer = 0;
    action->unknown_0C = 0;
  } else {
    return;
  }
  obj::objInst_s* object = reinterpret_cast<obj::objInst_s*>(inst);
  object->func->message(object, &msg.head);
}
DETIP_NATIVE(sub_822AFCB0, meDoAction);

}  // namespace detip::native::action
