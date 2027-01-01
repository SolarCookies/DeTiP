// entity_avatar_pinata_paving_netsync, native: the paving slab's net sync (stage 1 entity_avatar_pinata_paving.cpp):
// its create message (whether a disco slab shows its other colour) and the colour message the session's boxes send each
// other. entityAvatarPinataPavingNetSyncPackCreate (82350CC8) sits with the packet's code by link order.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_pending.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace fence_net;

constexpr uint32_t kMsgColour = 240;
constexpr uint32_t kColourStep = 6;

// The live create's params: the pinata avatar's part (the guest's unpacked bytes: 304), then whether the slab shows
// its other colour (the fence's params size, 308 bytes, covers it).
constexpr uint32_t kPinataAvatarParamsSize = 304;

struct pavingNetSyncCreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  uint32_t otherColour;                           // +0x130
};

static_assert(sizeof(pavingNetSyncCreateParams_s) == 308);

}  // namespace

// entityAvatarPinataPavingNetSyncPackCreate(paving, buffer, offset): whether it shows its other colour.
void entityAvatarPinataPavingNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const avatarInst_s* paving = avatar_support::AsAvatar(inst);
  PackFlag(buffer, PavingOf(paving)->alternativeColourIndex != 0 ? 1u : 0u, *offset);
  *offset += FirstEntryBits(platform::online::netPackGetFlagPack());
}
DETIP_NATIVE(sub_82350CC8, entityAvatarPinataPavingNetSyncPackCreate);

// entityAvatarPinataPavingNetSyncUnpackCreate(obj, params, buffer, offset): the same read into the params.
void entityAvatarPinataPavingNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<pavingNetSyncCreateParams_s*>(params);
  *offset += net::netPackPinataCompressBoolFrom(buffer, &create->otherColour, *offset);
}
DETIP_NATIVE(sub_82350D40, entityAvatarPinataPavingNetSyncUnpackCreate);

// entityAvatarPinataPavingNetSyncCreateExecute(obj, params): the pinata avatar made from the params, its colour moved
// on when it showed the other one; a slab of the garden's floor (its juice's owner kind 0) is put down at height 0.
// Returns it, or null.
obj::objInst_s* entityAvatarPinataPavingNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* paving = avatar_support::AsAvatar(made);
  if (reinterpret_cast<pavingNetSyncCreateParams_s*>(params)->otherColour != 0) {
    entityAvatarPinataPavingNextColour(paving);
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(paving->_teamData.get());
  if (juice == nullptr || juice->owner != 0) {
    return made;
  }
  ml::mlVec pos{};
  avatar::avatarPosGet(paving, &pos);
  pos.y = 0.0f;
  avatar::avatarPosSet(paving, &pos);
  avatar::avatarMtxBuild(paving);
  return made;
}
DETIP_NATIVE(sub_82350D88, entityAvatarPinataPavingNetSyncCreateExecute);

// entityAvatarPinataPavingNetSyncSendColour(paving) (name proposed): every session member told whether the slab shows
// its other colour.
void entityAvatarPinataPavingNetSyncSendColour(avatarInst_s* paving) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, paving);
  PackFlag(buffer, PavingOf(paving)->alternativeColourIndex != 0 ? 1u : 0u, kGameIdBits);
  SendToSessionMembers(kMsgColour, buffer, FirstEntryBits(platform::online::netPackGetFlagPack()) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82350E20, entityAvatarPinataPavingNetSyncSendColour);

// The colour a session member sent (live message 240, which the message handler unpacks inline): when it is not the
// one the slab shows, the colour moves on. Returns the bits read when the colour is already right, else 0 (the
// original returns what the colour's move leaves in r3).
uint32_t entityAvatarPinataPavingNetSyncHandleColour(avatarInst_s* paving, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t flag = 0;
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &flag, kGameIdBits);
  ReleaseDataBuffer(buffer);
  if (PavingOf(paving)->alternativeColourIndex == flag * kColourStep) {
    return bits;
  }
  entityAvatarPinataPavingNextColour(paving);
  return 0;
}

}  // namespace detip::native::entity
