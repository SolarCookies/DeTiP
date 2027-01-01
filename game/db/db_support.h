#pragma once

// db, native: what the asset database's files share: the float constants, the joint matrices of a pose, and moving a
// relocated pointer.

#include <cstddef>
#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/db/db_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::db {

namespace fpu = ml::fpu;

// The matrix of joint `joint` in a pose: the matrices follow the pose's 16 byte header, 64 bytes each.
inline const mlMtx44* PoseJointMtx(const anim::animPose_s* pose, int32_t joint) {
  return reinterpret_cast<const mlMtx44*>(pose + 1) + joint;
}

// A pointer a relocate callback moves by offset bytes (callers that skip a null one test it first, as the original
// does). Installed content is never relocated; the callbacks are kept for what the Types table and the hit function
// table name.
template <typename T>
void RelocateBy(Ptr<T>& pointer, ptrdiff_t offset) {
  pointer = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(pointer.get()) + static_cast<uintptr_t>(offset));
}

}  // namespace detip::native::db
