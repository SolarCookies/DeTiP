#pragma once

// ml_vec_b3, native: vector tests, lengths and moves towards a target.

#include "ml/ml_types.h"

namespace detip::native::ml {

void mlVecMoveTowards(mlVec* current, const mlVec* target, float speed, float time);
bool mlVecIsNearlyEqual(const mlVec* a, const mlVec* b, float tolerance);
void mlVecSetLength(mlVec* out, const mlVec* in, float length);
void mlVecNormalizeOr(mlVec* out, const mlVec* in, const mlVec* fallback);
bool mlVecIsFinite(const mlVec* v);
void mlVecMeApproach(mlVec* pos, const mlVec* target, float t, float max_step);
void mlVecMidpoint(mlVec* out, const mlVec* a, const mlVec* b);

}  // namespace detip::native::ml
