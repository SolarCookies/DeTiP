// entity_avatar_pinata_houseblock_netsync, native: a house block over the network: its create message (mode, completed
// and animating flags, build timer), its mode changes and its approval.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_support.h"

namespace detip::native::entity {

using namespace houseblock;

namespace {

using platform::online::netPackInst_s;

// The pinata avatar's part of the live create params (_pinataavatarNetSyncGetCreateParamsSize, 82515310: 304 bytes);
// the guest's unpacked bytes, as it has no native layout yet.
constexpr uint32_t kPinataAvatarParamsSize = 304;

// The block's live create params (320 bytes on the guest).
struct houseBlockNetSyncCreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  int32_t mode;                                   // +0x130
  uint32_t completed;                             // +0x134
  uint32_t animStarted;                           // +0x138
  float buildCompleteTimer;                       // +0x13C
};

static_assert(sizeof(houseBlockNetSyncCreateParams_s) == 320);

constexpr uint32_t kPackBool = 80;   // the pinata packs' bool pack
constexpr uint32_t kMsgCompleted = 356;  // the object message a block created completed gets

constexpr uint32_t kMsgMode = 199;
constexpr uint32_t kMsgApproved = 200;
constexpr uint32_t kChannelMode = 2;
constexpr uint32_t kChannelDefault = 6;

netPackInst_s* ModePack() {
  return platform::online::netPackPinataHouseBlockGetModePack();
}

netPackInst_s* TimerPack() {
  return platform::online::netPackPinataHouseBlockGetTimerPack();
}

// A pack written from `data` at *offset and the offset moved past it; the same read back.
void PackAt(netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t* offset) {
  platform::online::netPackInstCompressTo(pack, buffer, data, 0u, *offset);
  *offset += platform::online::netPackInstGetSizeInBits(pack);
}

void UnpackAt(netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t* offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, data, 0u, *offset);
  *offset += platform::online::netPackInstGetSizeInBits(pack);
}

// A flag sent through the bool pack at *offset, the offset moved past its first entry; read back, the offset moved
// past the bits read.
void PackFlag(uint8_t* buffer, uint32_t* local, uint32_t value, uint32_t* offset) {
  netPackInst_s* pack = platform::online::netPackPinataGetPack(kPackBool);
  *local = value;
  platform::online::netPackInstCompressTo(pack, buffer, local, 0u, *offset);
  *offset += platform::online::netPackInstGetFirstEntryBits(pack);
}

void UnpackFlag(const uint8_t* buffer, uint32_t* result, uint32_t* offset) {
  *offset += net::netPackPinataCompressBoolFrom(buffer, result, *offset);
}

}  // namespace

// _entityAvatarPinataHouseBlockNetSyncGetCreateSize(block): the mode and timer packs and two flags.
uint32_t _entityAvatarPinataHouseBlockNetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return platform::online::netPackInstGetSizeInBits(TimerPack()) + platform::online::netPackInstGetSizeInBits(ModePack()) + 2u;
}
DETIP_NATIVE(sub_82349588, _entityAvatarPinataHouseBlockNetSyncGetCreateSize);

// _entityAvatarPinataHouseBlockNetSyncPackCreate(block, buffer, offset): the mode, the completed and animating flags,
// the build timer.
void _entityAvatarPinataHouseBlockNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataHouseBlockInst_s* part = HouseBlockOf(avatar_support::AsAvatar(inst));
  uint32_t value = static_cast<uint32_t>(part->mode);
  PackAt(ModePack(), buffer, &value, offset);
  PackFlag(buffer, &value, part->completed != 0 ? 1u : 0u, offset);
  PackFlag(buffer, &value, part->animStarted != 0 ? 1u : 0u, offset);
  PackAt(TimerPack(), buffer, &part->buildCompleteTimer, offset);
}
DETIP_NATIVE(sub_823495A8, _entityAvatarPinataHouseBlockNetSyncPackCreate);

// _entityAvatarPinataHouseBlockNetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataHouseBlockNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<houseBlockNetSyncCreateParams_s*>(params);
  UnpackAt(ModePack(), buffer, &create->mode, offset);
  UnpackFlag(buffer, &create->completed, offset);
  UnpackFlag(buffer, &create->animStarted, offset);
  UnpackAt(TimerPack(), buffer, &create->buildCompleteTimer, offset);
}
DETIP_NATIVE(sub_823496A0, _entityAvatarPinataHouseBlockNetSyncUnpackCreate);

// _entityAvatarPinataHouseBlockNetSyncCreateExecute(obj, params): the pinata avatar made from the params, put in its
// mode with its timer and flags; a completed block hears it is (message 356). Returns it, or null.
obj::objInst_s* _entityAvatarPinataHouseBlockNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<houseBlockNetSyncCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* block = avatar_support::AsAvatar(made);
  entityAvatarPinataHouseBlockInst_s* part = HouseBlockOf(block);
  entityAvatarPinataHouseBlockSetMode(block, static_cast<uint32_t>(create->mode));
  part->buildCompleteTimer = create->buildCompleteTimer;
  const uint32_t completed = create->completed;
  part->completed = completed;
  if (completed != 0) {
    obj::objMsg_s msg{};
    obj::objMsgInit(&msg, kMsgCompleted);
    SendMsg(block, &msg);
  }
  part->animStarted = create->animStarted;
  return made;
}
DETIP_NATIVE(sub_82349748, _entityAvatarPinataHouseBlockNetSyncCreateExecute);

// entityAvatarPinataHouseBlockNetSyncSendMode(block): every session member told the block's mode (channel 2).
void entityAvatarPinataHouseBlockNetSyncSendMode(avatarInst_s* block) {
  uint32_t mode = static_cast<uint32_t>(HouseBlockOf(block)->mode);
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, block);
  platform::online::netPackInstCompressTo(ModePack(), buffer, &mode, 0u, kGameIdBits);
  SendToSessionMembers(kMsgMode, buffer, platform::online::netPackInstGetSizeInBits(ModePack()) + kGameIdBits, kChannelMode);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823497D8, entityAvatarPinataHouseBlockNetSyncSendMode);

// entityAvatarPinataHouseBlockNetSyncSendApproved(block): every session member told the block was approved.
void entityAvatarPinataHouseBlockNetSyncSendApproved(avatarInst_s* block) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, block);
  SendToSessionMembers(kMsgApproved, buffer, kGameIdBits, kChannelDefault);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82349950, entityAvatarPinataHouseBlockNetSyncSendApproved);

// The create params' size (native only, unmarked; the guest's table shares the fertiliser pile's, 320 bytes).
uint32_t entityAvatarPinataHouseBlockNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(houseBlockNetSyncCreateParams_s));
}

}  // namespace detip::native::entity
