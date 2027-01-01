// support_pinata_impact_netsync, native: the live messages of impacts: an avatar exploding, its hit points and a
// produce tap sent to the other boxes of the session, and the explode and hit points messages they receive.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_support.h"

namespace detip::native::support {

using namespace pinata_label;

namespace {

constexpr uint32_t kMsgExplode = 178;
constexpr uint32_t kMsgHitPoints = 202;
constexpr uint32_t kMsgProduceTap = 208;
constexpr uint32_t kMsgImpactSfx = 241;
constexpr uint32_t kChannelImpactSfx = 2;

}  // namespace

// supportPinataImpactNetSyncSendExplode(avatar, pos): the avatar's explosion sent to the session: whether it has a
// position, its game id and the position. Retail quirk: with a position the game id and the position are both packed
// at bit 0, over the flag, and the message's size leaves the game id out.
void supportPinataImpactNetSyncSendExplode(avatar::avatarInst_s* avatar, const ml::mlVec* pos) {
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t data = pos != nullptr ? 1u : 0u;
  live::netPackInst_s* boolPack = net::netPackGetPinataBoolPack();
  net::netPackInstCompressTo(boolPack, buffer, &data, 0u, 0u);
  const uint32_t flagBits = net::netPackInstGetFirstEntryBits(boolPack);
  uint32_t bits = 0;
  if (pos != nullptr) {
    net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 1u);
    ml::mlNetPosCompressTo(buffer, pos, net::mlNetPosGetPackHolderWord(), avatar->scene.get(), 0);
    bits = net::mlNetPosGetPackedBits() + flagBits;
  } else {
    net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), flagBits, 1u);
    bits = flagBits + kGameIdBits;
  }
  SendToSessionMembers(kMsgExplode, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8257E4F8, supportPinataImpactNetSyncSendExplode);

// supportPinataImpactNetSyncHandleExplode(avatar, msg, offset): a received explosion: the avatar explodes as the remote
// one did, if it is in a scene. (The original passes the sent position on as well, which the explosion does not take.)
void supportPinataImpactNetSyncHandleExplode(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t hasPos = 0;
  obj::gameIdComplete_s id{};
  ml::mlVec pos{};
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  const uint32_t flagBits = net::netPackPinataCompressBoolFrom(buffer, &hasPos, 0u);
  if (hasPos != 0) {
    app::appScene_s* scene = avatar->scene.get();
    net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
    ml::mlNetPosCompressFrom(buffer, &pos, net::mlNetPosGetPackHolderWord(), scene, 0);
  } else {
    net::netPackCommonAvatarFrom(buffer, &id, flagBits, 1u);
  }
  if (avatar->scene != nullptr) {
    supportPinataImpactDoExplodeByRemote(avatar);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8257E6B8, supportPinataImpactNetSyncHandleExplode);

// supportPinataImpactNetSyncSendHitPoints(avatar, hitPoints): the avatar's hit points sent to the session.
void supportPinataImpactNetSyncSendHitPoints(avatar::avatarInst_s* avatar, uint32_t hitPoints) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  live::netPackInst_s* pack = net::netPackGetPinataHitPointsPack();
  net::netPackInstCompressTo(pack, buffer, &hitPoints, 0u, kGameIdBits);
  const uint32_t bits = net::netPackInstGetFirstEntryBits(pack) + kGameIdBits;
  SendToSessionMembers(kMsgHitPoints, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8257E7C8, supportPinataImpactNetSyncSendHitPoints);

// supportPinataImpactNetSyncHandleHitPoints(avatar, msg, offset): the hit points a received message carries.
uint32_t supportPinataImpactNetSyncHandleHitPoints([[maybe_unused]] avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t data = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackInstCompressFrom(net::netPackGetPinataHitPointsPack(), buffer, &data, 0u, kGameIdBits);
  ReleaseDataBuffer(buffer);
  return data;
}
DETIP_NATIVE(sub_8257E940, supportPinataImpactNetSyncHandleHitPoints);

// supportPinataImpactNetSyncSendProduceTap(avatar): a tap on the avatar's produce sent to the session.
void supportPinataImpactNetSyncSendProduceTap(avatar::avatarInst_s* avatar) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  SendToSessionMembers(kMsgProduceTap, buffer, kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8257E9F0, supportPinataImpactNetSyncSendProduceTap);

// supportPinataImpactNetSyncSendImpactSfx(avatar, sfx, sessionKey) (name proposed): the impact sound the avatar played
// and the session key it played for, sent to the session.
void supportPinataImpactNetSyncSendImpactSfx(avatar::avatarInst_s* avatar, uint32_t sfx, uint32_t sessionKey) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, avatar);
  live::netPackInst_s* sfxPack = net::netPackGetPinataImpactSfxPack();
  uint32_t data = sfx;
  net::netPackInstCompressTo(sfxPack, buffer, &data, 0u, kGameIdBits);
  data = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(sessionKey)));
  const uint32_t keyBit = net::netPackInstGetBits(sfxPack) + kGameIdBits;
  live::netPackInst_s* keyPack = net::netPackGetCommonIntPack();
  net::netPackInstCompressTo(keyPack, buffer, &data, 0u, keyBit);
  const uint32_t bits = net::netPackInstGetFirstEntryBits(keyPack) + keyBit;
  SendToSessionMembers(kMsgImpactSfx, buffer, bits, kChannelImpactSfx);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8257EB38, supportPinataImpactNetSyncSendImpactSfx);

}  // namespace detip::native::support
