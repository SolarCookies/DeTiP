#pragma once

// ui_zoomicon, native: what the zooming icon's serialiser calls that has no native version yet.

#include <cstdint>

#include "game/ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ml {

// mlV2_Serialise(stream, v) (sub_8224ABB8): a two float vector (x, y). (As in actor_mind_goal_pending.h.)
int32_t mlV2_Serialise(serialise::serialiseStream_s* stream, mlV2_s* v);

}  // namespace detip::native::ml
