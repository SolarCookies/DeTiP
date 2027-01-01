#pragma once

// entity mind pinata animal inst, native: the animal mind instance: its construction and destruction, the surfaces it
// will cross, and its save.

#include <cstdint>

#include "game/entity/entity_mind_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::entity {

int32_t _entityMindPinataAnimalInstConstruct(entityMindPinataAnimalInst_s* mind, const entityMindPinataAnimalParams_s* params, int32_t fromStream);
void _entityMindPinataAnimalInstDestruct(entityMindPinataAnimalInst_s* mind);
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t willCross);
void entityMindPinataAnimalInstSetReluctantSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCross);
uint32_t entityMindPinataAnimalInstGetWillCrossBoundarySurface(entityMindPinataAnimalInst_s* mind);
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);
int32_t entityMindPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalInst_s* mind);

}  // namespace detip::native::entity
