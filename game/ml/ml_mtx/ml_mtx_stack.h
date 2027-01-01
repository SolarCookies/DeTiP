#pragma once

// ml_mtx_stack, native: the matrix stack. Each thread has its own: 31 matrices and a pointer to the top one. Each
// transform is built in the slot above the top matrix and multiplied onto the top one: top = transform * top.

#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::ml {

// One thread's matrix stack (name proposed).
struct mlMtxStack_s {
  mlMtx44 mtx[31];
  Ptr<mlMtx44> top;  // the top matrix, one of mtx
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(mlMtxStack_s) == 1988);  // the guest's (stage 1 game/ml/ml_mtx/ml_mtx_stack.h)
#endif

// The calling thread's matrix stack. The guest keeps a table indexed by the thread id; natively each thread owns its
// stack, made in the native arena on first use (its top is a Ptr into it) and given back when the thread ends.
mlMtxStack_s* mlMtxStackGetThread();

void mlMtxStackReset();
void mlMtxStackGet(mlMtx44* out);
void mlMtxStackResetWith(const mlMtx44* mtx);
void mlMtxStackRotRad(uint32_t axis, float angle);
void mlMtxStackTranslate(float x, float y, float z);
void mlMtxStackScale(float x, float y, float z);

}  // namespace detip::native::ml
