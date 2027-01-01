#pragma once

// generator, the seed generator, native: one unit for each seed species saying whether the species can grow from seed
// and its worth, the pick of a species to hand out, and the serialisers of the units. generatorSerialiseInstall puts
// them in the serialise node type table (the guest's is constant data); it runs once before a save is loaded.

#include <cstdint>

#include "game/generator/generator_types.h"

namespace detip::native::garden {
struct gardenMain_s;
}  // namespace detip::native::garden

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::generator {

// generator_seedgenerator.cpp
generatorSeedGeneratorInst_s* generatorSeedGeneratorConstruct();
int32_t generatorSeedGeneratorGetSeedTag(const garden::gardenMain_s* gardenMain, int32_t maxPoints, int32_t isWeed);
int32_t generatorSeedGeneratorListUnitRuntime_Serialise(serialise::serialiseStream_s* stream, generatorSeedGeneratorListUnitRuntime_s* runtime);
int32_t generatorSeedGeneratorListUnit_Serialise(serialise::serialiseStream_s* stream, generatorSeedGeneratorListUnit_s* unit);
int32_t generatorSeedGeneratorInst_Serialise(serialise::serialiseStream_s* stream, generatorSeedGeneratorInst_s* inst);
void generatorSerialiseInstall();

}  // namespace detip::native::generator
