#pragma once

// generator, the seed generator, native (stage 2): the structs stage 1 game/generator/generator_seedgenerator.cpp
// reaches by offset, on host types. Field names are the serialisers'.

#include <cstdint>

namespace detip::native::generator {

inline constexpr int32_t kFirstSeedTag = 431;  // the seed species, tags 431 to 496
inline constexpr int32_t kSeedTagEnd = 497;
inline constexpr uint32_t kSeedUnits = kSeedTagEnd - kFirstSeedTag;

// generatorSeedGeneratorListUnitRuntime_s.
struct generatorSeedGeneratorListUnitRuntime_s {
  uint32_t newSeed;  // the species waits to be handed out first
};

// generatorSeedGeneratorListUnit_s (20 bytes): a seed species and whether it can be handed out.
struct generatorSeedGeneratorListUnit_s {
  int32_t tag;
  uint32_t isUsable;
  int32_t playerPoints;  // what the species is worth (its stats' word at +932)
  uint32_t isWeed;       // its stats' word at +896
  generatorSeedGeneratorListUnitRuntime_s runtime;
};

// generatorSeedGeneratorInst_s (1320 bytes): the "seedList" of every seed species.
struct generatorSeedGeneratorInst_s {
  generatorSeedGeneratorListUnit_s unit[kSeedUnits];
};

static_assert(sizeof(generatorSeedGeneratorListUnit_s) == 20 && sizeof(generatorSeedGeneratorInst_s) == 1320);

}  // namespace detip::native::generator
