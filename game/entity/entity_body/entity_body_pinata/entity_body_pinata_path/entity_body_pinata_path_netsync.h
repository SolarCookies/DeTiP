#pragma once

// entity_body_pinata_path_netsync, native: the functions of entity_body_pinata_path_netsync.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::entity {

void entityBodyPinataPathNetSyncPack(entityBodyPinataInst_s* body, uint8_t* buffer, uint32_t* offset);
void entityBodyPinataPathNetSyncUnpack(entityBodyPinataPathNetSyncParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t entityBodyPinataPathNetSyncGetSizeInBits(entityBodyPinataInst_s* body);
void entityBodyPinataPathNetSyncExecute(const entityBodyPinataPathNetSyncParams_s* params, entityBodyPinataInst_s* body, int32_t sceneId);
uint32_t entityBodyPinataPathNetSync_meShouldPackPathDetails(const entityBodyPinataInst_s* body);

}  // namespace detip::native::entity
