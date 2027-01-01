#pragma once

// ml_rnd_volume, native: random points in volumes and on their surfaces, from the global generator.

#include <cstdint>

#include "game/ml/ml_types.h"

namespace detip::native::ml {

void mlRndVolumeCuboid(mlVec* out, int32_t surface, const mlVec* extent);
void mlRndVolumeEllipsoidPitchYawRange(mlVec* out, int32_t surface, const mlVec* extent, float pitchLow, float pitchHigh, float yawLow, float yawHigh);
void mlRndVolumeXZEllipse(mlVec* out, int32_t surface, const mlV2_s* extent);
void mlRndVolumeXZFrame(mlVec* out, int32_t surface, const mlV2_s* extent);
void mlRndVolumeXTubePitchRange(mlVec* out, int32_t surface, const mlVec* extent, float pitchLow, float pitchHigh);

}  // namespace detip::native::ml
