#pragma once

// avatar pos (from the IDB), native (stage 2): avatarPosGet (retail 0x821EBC08, never decompiled in stage 1
// game/avatar/avatar_pos.cpp, converted straight from the IDB).

#include "game/avatar/avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar
