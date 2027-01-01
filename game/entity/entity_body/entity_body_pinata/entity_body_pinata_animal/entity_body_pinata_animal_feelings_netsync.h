#pragma once

// entity body pinata animal feelings netsync, native: an animal's feelings sent to the other boxes, a feeling and how
// long it lasts or a feeling cleared, and a received one set (stage 1 entity_body_pinata_animal_feelings_netsync.cpp).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::live

namespace detip::native::entity {

void entityBodyPinataAnimalFeelingsNetSyncCompressFeelingAndTime(uint32_t feeling, float time, uint8_t* buffer, uint32_t* bitOffset);
float entityBodyPinataAnimalFeelingsNetSyncDecompressFeelingAndTime(const uint8_t* buffer, uint32_t* bitOffset, uint32_t* feeling);
void entityBodyPinataFeelingsNetSyncSendFeelingAndTime(avatar::avatarInst_s* actor, uint32_t feeling, float time);
void entityBodyPinataFeelingsNetSyncHandleFeelingAndTime(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
void entityBodyPinataFeelingsNetSyncSendClearFeeling(avatar::avatarInst_s* actor, uint32_t feeling);

}  // namespace detip::native::entity
