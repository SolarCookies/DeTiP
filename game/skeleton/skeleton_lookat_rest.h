#pragma once

// skeleton lookat (the rest), native (stage 2): skeletonLookAtUpdate (stage 1 game/skeleton/skeleton_lookat.cpp).

#include "game/skeleton/skeleton_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::skeleton {

void skeletonLookAtUpdate(skeletonBuild_s* build, const avatar::avatarInst_s* avatar);

}  // namespace detip::native::skeleton
