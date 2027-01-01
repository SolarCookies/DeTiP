#pragma once

// entity scenecontrol pinata ruffians, native: what the ruffians, their appear table and the pest start fights
// controllers share: the random numbers they draw inline and the rolls built on them.

#include <cstdint>

#include "game/ml/ml_rnd/ml_rnd.h"

namespace detip::native::entity::scenecontrol::ruffians {

inline constexpr float kRollRange = 99.0f;  // 0x82161710

using ml::NextRandomSeed;
using ml::RandomUnit;

// The roll of 1 to 99 the ruffians draw: a seed's float in [0, 1) scaled by 99 plus 1, toward zero.
inline int32_t RandomRoll() {
  const uint32_t seed = NextRandomSeed();
  return static_cast<int32_t>(RandomUnit(seed) * kRollRange + 1.0f);
}

// A roll of 0 to 99: a seed's float in [0, 1) times 100, toward zero.
inline int32_t RandomPercent() {
  const uint32_t seed = NextRandomSeed();
  return static_cast<int32_t>(RandomUnit(seed) * 100.0f);
}

}  // namespace detip::native::entity::scenecontrol::ruffians
