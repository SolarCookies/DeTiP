#pragma once

// entity body pinata animal, native: the animal body, the pinata body of the garden's animals (class 66, stage 1
// game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.cpp): its class table, wildcard and variant
// colour, special ability and pulse displacement, dynamic movement attributes and the dragon's textures. Its parts are
// in entity_body_pinata_animal/.

#include <cstdint>

#include "game/entity/entity_body_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

obj::objFunc_s* entityBodyPinataAnimalClassFuncGet();
void entityBodyPinataAnimalInitDataTable();
void entityBodyPinataAnimalSetIsWildcard(entityBodyPinataAnimalInst_s* body, uint32_t isWildcard);
void entityBodyPinataAnimalSetVariantColour(entityBodyPinataAnimalInst_s* body, int32_t colour);
int32_t entityBodyPinataAnimalGetBasicCost(entityBodyPinataAnimalInst_s* body);
void _entityBodyPinataAnimalUpdateDynamicMovementAttributes(entityBodyPinataAnimalInst_s* body);
int32_t entityBodyPinataAnimalDragonTexture_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalDragonTexture_s* dragonTexture);
void entityBodyPinataAnimalSetNetSyncSwitches(avatar::avatarInst_s* actor, const uint32_t* values);
void entityBodyPinataAnimalDragonSetupTextures(avatar::avatarInst_s* actor, uint32_t surface);
uint32_t entityBodyPinataAnimalDragonGetTextureIndex(avatar::avatarInst_s* actor);
void entityBodyPinataAnimalDragonApplyOverrideTextures(avatar::avatarInst_s* actor, entityBodyPinataAnimalDragonTexture_s* texture);
uint32_t entityBodyPinataAnimalCheckForOtherAnimals(entityBodyPinataAnimalInst_s* body);
int32_t entityBodyPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalInst_s* body);

// The animal body's instance serialiser handed to the serialise module by its class node type (10066). Native only,
// unmarked: the guest's table of them (0x82BE9D38, entry 419) is constant data. Runs once before a native load.
void entityBodyPinataAnimalSerialiseInstall();

}  // namespace detip::native::entity
