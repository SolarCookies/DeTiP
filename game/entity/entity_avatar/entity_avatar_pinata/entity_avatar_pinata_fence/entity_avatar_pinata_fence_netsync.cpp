// entity_avatar_pinata_fence_netsync, native: the fence's net sync: its create message (its mode) and its gates'
// requests and swings.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_net.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace fence_net;

constexpr uint32_t kVersionLive = 0;

// The pinata avatar's part of the live create params (the guest's unpacked bytes: 304, the byte at +188 below 128 when
// the fence is to be put in the tick tree), then the fence's mode.
constexpr uint32_t kPinataAvatarParamsSize = 304;
constexpr uint32_t kParamsTickTree = 188;

struct fenceNetSyncCreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  int32_t mode;                                   // +0x130
};

static_assert(sizeof(fenceNetSyncCreateParams_s) == 308);

// The gate's interface action (the actions' group 3, its first action: +768 of the juice's actions) the UI shows: 24
// to open, 25 to close.
constexpr uint32_t kGateActionOffset = 768;
constexpr uint32_t kActionOpen = 24;
constexpr uint32_t kActionClose = 25;

constexpr uint32_t kMsgGateRequest = 188;
constexpr uint32_t kMsgGateSwing = 189;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgUiRefresh = 661;

netPackInst_s* Pack() {
  return platform::online::netPackGetFenceCreatePack(kVersionLive);
}

// The gate's action word in its juice's actions, null without actions. (The original writes guest address 768 then.)
uint32_t* GateAction(avatarInst_s* fence) {
  uint8_t* actions = pinatajuice::JuiceOf(fence)->actions;
  return actions != nullptr ? reinterpret_cast<uint32_t*>(actions + kGateActionOffset) : nullptr;
}

void SetGateAction(uint32_t* action, uint32_t value) {
  if (action != nullptr) {
    *action = value;
  }
}

// The UI told the gates changed (message 661).
void RefreshUi() {
  support::supportPinataMsgEmpty_s msg{};
  obj::objMsgInit(&msg.head, kMsgUiRefresh);
  ui::uiSystemMessageHandler(&msg);
}

}  // namespace

// _entityAvatarPinataFenceNetSyncGetCreateSize(inst): the bits of the fence's pack.
uint32_t _entityAvatarPinataFenceNetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return PackBits(Pack());
}
DETIP_NATIVE(sub_823388C0, _entityAvatarPinataFenceNetSyncGetCreateSize);

// _entityAvatarPinataFenceNetSyncGetCreateParamsSize(params): the create params' size (308 bytes on the guest; the
// paving's create shares it).
uint32_t _entityAvatarPinataFenceNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(fenceNetSyncCreateParams_s));
}
DETIP_NATIVE(sub_823388D0, _entityAvatarPinataFenceNetSyncGetCreateParamsSize);

// _entityAvatarPinataFenceNetSyncPackCreate(inst, buffer, offset): the fence's mode packed at *offset.
void _entityAvatarPinataFenceNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const int32_t mode = FenceOf(avatar_support::AsAvatar(inst))->mode;
  platform::online::netPackInstCompressTo(Pack(), buffer, &mode, 0u, *offset);
  *offset += PackBits(Pack());
}
DETIP_NATIVE(sub_823388D8, _entityAvatarPinataFenceNetSyncPackCreate);

// _entityAvatarPinataFenceNetSyncUnpackCreate(obj, params, buffer, offset): the fence's mode read into params.
void _entityAvatarPinataFenceNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<fenceNetSyncCreateParams_s*>(params);
  platform::online::netPackInstCompressFrom(Pack(), buffer, &create->mode, 0u, *offset);
  *offset += PackBits(Pack());
}
DETIP_NATIVE(sub_82338940, _entityAvatarPinataFenceNetSyncUnpackCreate);

// _entityAvatarPinataFenceNetSyncCreateExecute(obj, params): the pinata avatar made and its mode taken: modes 5 and 6
// start its gate opening inward (mode 5), 2 and 3 outward (mode 2), with its action set to close; 1, 4 and 7 leave it
// as it is made; any other mode is set as it comes. A fence whose params say so goes into the tick tree. Returns it, or
// null.
obj::objInst_s* _entityAvatarPinataFenceNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  auto* create = reinterpret_cast<fenceNetSyncCreateParams_s*>(params);
  avatarInst_s* fence = avatar_support::AsAvatar(made);
  const int32_t mode = create->mode;
  int32_t openMode = 0;
  switch (mode) {
    case kFenceModeOpeningIn:
    case kFenceModeOpenIn:
      openMode = kFenceModeOpeningIn;
      break;
    case kFenceModeOpeningOut:
    case kFenceModeOpenOut:
      openMode = kFenceModeOpeningOut;
      break;
    case kFenceModeClosed:
    case kFenceModeClosingOut:
    case kFenceModeClosingIn:
      break;
    default:
      entityAvatarPinataFenceSetMode(fence, mode);
      break;
  }
  if (openMode != 0) {
    entityAvatarPinataFenceSetMode(fence, openMode);
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(fence);
    if (juice != nullptr) {
      juice->dontAffectAStarUponInsert = 1;
    }
    SetGateAction(GateAction(fence), kActionClose);
  }
  if (create->pinataavatar[kParamsTickTree] < 128) {
    entityAvatarPinataFenceInst_s* part = FenceOf(fence);
    part->panelsDirty = 1;
    ++part->pickedUp;
    avatar::avatarInstChangeTickTreeStatus(fence, 1);
  }
  return made;
}
DETIP_NATIVE(sub_823389A8, _entityAvatarPinataFenceNetSyncCreateExecute);

// entityAvatarPinataFenceNetSyncSendGateRequest(fence, open): the fence's game id and whether to open its gate, sent to
// the host.
void entityAvatarPinataFenceNetSyncSendGateRequest(avatarInst_s* fence, uint32_t open) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, fence);
  PackFlag(buffer, open != 0 ? 1u : 0u, kGameIdBits);
  SendToHost(kMsgGateRequest, buffer, FirstEntryBits(platform::online::netPackGetFlagPack()) + kGameIdBits, kChannel);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82338AD0, entityAvatarPinataFenceNetSyncSendGateRequest);

// entityAvatarPinataFenceNetSyncHandleRequest(fence, msg, offset): on the host, a box's request to open or close the
// gate executed as the fence's action (24 to open, 25 to close, message 295), and the UI told.
void entityAvatarPinataFenceNetSyncHandleRequest(avatarInst_s* fence, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (fence->scene.get() == nullptr) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t open = 0;
  net::netPackPinataCompressBoolFrom(buffer, &open, kGameIdBits);
  support::supportPinataActionExec_s action{};
  action.unknown_04 = 0;
  action.unknown_08 = 0;
  action.unknown_0C = 1;
  action.action = open != 0 ? kActionOpen : kActionClose;
  support::supportPinataMsgAction_s execute{};
  obj::objMsgInit(&execute.head, kMsgActionExecute);
  action.unknown_0C = 0;
  execute.trigger = nullptr;
  execute.action = &action;
  execute.answer = 0;
  execute.flag = 0xFF;
  execute.secondPlayer = 0;
  obj::objInstSendMsg(avatar_support::AsObj(fence), &execute.head);
  RefreshUi();
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82338BE0, entityAvatarPinataFenceNetSyncHandleRequest);

// entityAvatarPinataFenceNetSyncSendGateSwing(fence, open, flag): the fence's game id, whether its gate opens and, when
// it does, a flag (outward), sent to the session's members.
void entityAvatarPinataFenceNetSyncSendGateSwing(avatarInst_s* fence, uint32_t open, uint32_t flag) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, fence);
  PackFlag(buffer, open != 0 ? 1u : 0u, kGameIdBits);
  uint32_t bits = FirstEntryBits(platform::online::netPackGetFlagPack()) + kGameIdBits;
  if (open != 0) {
    bits += net::netPackPinataCompressBoolTo(buffer, flag, bits);
  }
  SendToSessionMembers(kMsgGateSwing, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82338D00, entityAvatarPinataFenceNetSyncSendGateSwing);

// entityAvatarPinataFenceNetSyncHandleSwing(fence, msg, offset): the gate swung on the host: opened (with its flag) or
// closed, its action set to match, and the UI told.
void entityAvatarPinataFenceNetSyncHandleSwing(avatarInst_s* fence, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (fence->scene.get() == nullptr) {
    return;
  }
  uint32_t* action = GateAction(fence);
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t value = 0;
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &value, kGameIdBits);
  uint32_t next = kActionOpen;
  if (value != 0) {
    net::netPackPinataCompressBoolFrom(buffer, &value, bits + kGameIdBits);
    support::supportPinataMsg_Send_Open(fence, value);
    next = kActionClose;
  } else {
    support::supportPinataMsg_Send_Close(fence);
  }
  SetGateAction(action, next);
  RefreshUi();
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82338EA8, entityAvatarPinataFenceNetSyncHandleSwing);

}  // namespace detip::native::entity
