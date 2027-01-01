#pragma once

// support frustum (from the IDB), native (stage 2): supportFrustumConstructClippingFrustum (retail 0x8228BE08, never
// decompiled in stage 1 game/support/support_frustum.cpp, converted straight from the IDB).

#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::support {

void supportFrustumConstructClippingFrustum(float fovY, float aspect, float nearDist, float farDist, const ml::mlMtx44* camToWorld, ml::mlFrustum_s* out);

}  // namespace detip::native::support
