// entity_body_pinata_animal_feelings_netsync, native: an animal's feelings sent to the other boxes: a feeling and how
// long it lasts, or a feeling cleared; and a received feeling set on the animal.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings_netsync.h"

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/entity/entity_body/entity_body_pinata_netsync_pending.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr uint32_t kMsgFeelingClear = 120;
constexpr uint32_t kMsgFeelingAndTime = 121;

// The channels the two messages go on.
constexpr uint32_t kChannelFeelingAndTime = 2;
constexpr uint32_t kChannelFeelingClear = 6;

// The bits a game id takes at the start of a message (netPackCommonAvatarTo at bit 0).
constexpr uint32_t kGameIdBits = 21;

// The session key of the current group the outbox sends on.

// A received live message unpacked from offset into a data buffer, which is returned.
uint8_t* UnpackLiveMsg(live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = live::GetDataBuffer(0);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, offset);
  return buffer;
}

// The actor's game id packed at bit 0 of a send buffer.
void PackGameId(uint8_t* buffer, avatar::avatarInst_s* actor) {
  net::netPackCommonAvatarTo(buffer, &AsObj(actor)->_id.complete, 0, 1);
}

}  // namespace

// entityBodyPinataAnimalFeelingsNetSyncCompressFeelingAndTime(feeling, time, buffer, bitOffset): the feeling and its
// time packed into buffer at the bit offset, which moves past them. The original packs them from its parameter area.
void entityBodyPinataAnimalFeelingsNetSyncCompressFeelingAndTime(uint32_t feeling, float time, uint8_t* buffer, uint32_t* bitOffset) {
  live::netPackInst_s* feelingPack = net::netPackGetPinataFeelingsPack();
  live::netPackInst_s* timePack = net::netPackGetPinataFeelingTimePack();
  net::netPackInstCompressTo(feelingPack, buffer, &feeling, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(feelingPack);
  net::netPackInstCompressTo(timePack, buffer, &time, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(timePack);
}
DETIP_NATIVE(sub_8237DE50, entityBodyPinataAnimalFeelingsNetSyncCompressFeelingAndTime);

// entityBodyPinataAnimalFeelingsNetSyncDecompressFeelingAndTime(buffer, bitOffset, feeling): the feeling unpacked into
// feeling and its time returned, the bit offset moved past them.
float entityBodyPinataAnimalFeelingsNetSyncDecompressFeelingAndTime(const uint8_t* buffer, uint32_t* bitOffset, uint32_t* feeling) {
  live::netPackInst_s* feelingPack = net::netPackGetPinataFeelingsPack();
  live::netPackInst_s* timePack = net::netPackGetPinataFeelingTimePack();
  float time = 0.0f;
  net::netPackInstCompressFrom(feelingPack, buffer, feeling, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(feelingPack);
  net::netPackInstCompressFrom(timePack, buffer, &time, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(timePack);
  return time;
}
DETIP_NATIVE(sub_8237DEC8, entityBodyPinataAnimalFeelingsNetSyncDecompressFeelingAndTime);

// entityBodyPinataFeelingsNetSyncSendFeelingAndTime(actor, feeling, time): the actor's game id, the feeling and its
// time sent to every member of the session.
void entityBodyPinataFeelingsNetSyncSendFeelingAndTime(avatar::avatarInst_s* actor, uint32_t feeling, float time) {
  uint8_t* buffer = live::GetDataBuffer(1);
  PackGameId(buffer, actor);
  uint32_t bits = kGameIdBits;
  entityBodyPinataAnimalFeelingsNetSyncCompressFeelingAndTime(feeling, time, buffer, &bits);
  live::SendToSessionMembers(kMsgFeelingAndTime, buffer, bits, kChannelFeelingAndTime);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8237DF48, entityBodyPinataFeelingsNetSyncSendFeelingAndTime);

// entityBodyPinataFeelingsNetSyncHandleFeelingAndTime(actor, msg, offset): a received feeling set on the actor's body
// (a negative time becomes -1) while the actor is in a scene.
void entityBodyPinataFeelingsNetSyncHandleFeelingAndTime(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t feeling = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t bits = kGameIdBits;
  float time = entityBodyPinataAnimalFeelingsNetSyncDecompressFeelingAndTime(buffer, &bits, &feeling);
  if (time < 0.0f) {
    time = -1.0f;
  }
  if (actor->scene != nullptr) {
    entityBodyPinataAnimalInst_s* body = BodyOfActor(actor);
    entityBodyPinataAnimalFeelingsSet(body, &body->_feelings, feeling, time, nullptr);
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8237E0C0, entityBodyPinataFeelingsNetSyncHandleFeelingAndTime);

// entityBodyPinataFeelingsNetSyncSendClearFeeling(actor, feeling): the actor's game id and the feeling it no longer has
// sent to every member of the session. The original packs the feeling from its parameter area.
void entityBodyPinataFeelingsNetSyncSendClearFeeling(avatar::avatarInst_s* actor, uint32_t feeling) {
  live::netPackInst_s* feelingPack = net::netPackGetPinataFeelingsPack();
  uint8_t* buffer = live::GetDataBuffer(1);
  PackGameId(buffer, actor);
  net::netPackInstCompressTo(feelingPack, buffer, &feeling, 0, kGameIdBits);
  const uint32_t bits = net::netPackInstGetBits(feelingPack) + kGameIdBits;
  live::SendToSessionMembers(kMsgFeelingClear, buffer, bits, kChannelFeelingClear);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8237E1A0, entityBodyPinataFeelingsNetSyncSendClearFeeling);

}  // namespace detip::native::entity
