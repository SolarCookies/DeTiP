#pragma once

// entity_body_pinata_path, native: the functions of entity_body_pinata_path.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

entityBodyPinataPath_s* entityBodyPinataPathPushHardcore(entityBodyPinataInst_s* body, avatar::avatarInst_s* pathAvatar, int32_t currentNode, int32_t perch, uint32_t allowRemote);
uint32_t entityBodyPinataPathPop(entityBodyPinataInst_s* body, uint32_t allowRemote);
uint32_t entityBodyPinataPathIsUseable(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body);
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);
void entityBodyPinataPathMovementAddAvoidNode(entityBodyPinataInst_s* body, int32_t node);
void entityBodyPinataPathUpdateSize(entityBodyPinataInst_s* body);
int32_t entityBodyPinataPath_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataPath_s* path);
int32_t entityBodyPinataPathMovement_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataPathMovement_s* movement);
void entityBodyPinataPathExchangeAvatar(entityBodyPinataInst_s* body, avatar::avatarInst_s* from, avatar::avatarInst_s* to);
void entityBodyPinataPathForgetLost(entityBodyPinataInst_s* body);
void entityBodyPinataPositionMonitorTick(entityBodyPinataInst_s* body);

}  // namespace detip::native::entity
