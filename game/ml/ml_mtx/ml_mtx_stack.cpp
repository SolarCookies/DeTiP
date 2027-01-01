// ml_mtx_stack, native: the calling thread's matrix stack.

#include "game/ml/ml_mtx/ml_mtx_stack.h"

#include <cstring>

#include "game/ml/ml_mtx.h"
#include "game/ml/ml_mtx/ml_mtx_stack_pending.h"
#include "ml/ml_mtx_b2.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::ml {

namespace {

// The calling thread's stack, cleared when made.
struct ThreadStack {
  mlMtxStack_s* stack = New<mlMtxStack_s>();
  ~ThreadStack() { Delete(stack); }
};

thread_local ThreadStack g_stack;

}  // namespace

// mlMtxStackGetThread(): the calling thread's matrix stack.
mlMtxStack_s* mlMtxStackGetThread() {
  return g_stack.stack;
}

// mlMtxStackReset(): the stack emptied to its first matrix, set to the identity.
void mlMtxStackReset() {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  mlMtx44* first = &stack->mtx[0];
  stack->top = first;
  mlMtxIdentity(first);
}
DETIP_NATIVE(sub_82246AE0, mlMtxStackReset);

// mlMtxStackGet(out): the top matrix copied to out, unless out is the top matrix.
void mlMtxStackGet(mlMtx44* out) {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  const mlMtx44* top = stack->top;
  *out = *top;
}
DETIP_NATIVE(sub_82246B28, mlMtxStackGet);

// mlMtxStackResetWith(mtx): the stack emptied to its first matrix, set to a copy of mtx (no copy when mtx is that
// matrix).
void mlMtxStackResetWith(const mlMtx44* mtx) {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  mlMtx44* first = &stack->mtx[0];
  stack->top = first;
  *first = *mtx;
}
DETIP_NATIVE(sub_82246ED8, mlMtxStackResetWith);

namespace {

// The scratch matrix after the top one multiplied onto the top: top = scratch times top (D3DXMatrixMultiply).
void MultiplyScratchOntoTop(mlMtxStack_s* stack) {
  mlMtx44* const top = stack->top;
  d3dx::D3DXMatrixMultiply(top, top + 1, top);
}

}  // namespace

// mlMtxStackRotRad(axis, angle): the top matrix turned by angle about the axis ('x', 'y' or 'z').
void mlMtxStackRotRad(uint32_t axis, float angle) {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  mlMtxRotationAxis(stack->top + 1, axis, angle);
  MultiplyScratchOntoTop(stack);
}
DETIP_NATIVE(sub_82246B88, mlMtxStackRotRad);

// mlMtxStackTranslate(x, y, z): the top matrix translated.
void mlMtxStackTranslate(float x, float y, float z) {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  d3dx::D3DXMatrixTranslation(stack->top + 1, x, y, z);
  MultiplyScratchOntoTop(stack);
}
DETIP_NATIVE(sub_82246C08, mlMtxStackTranslate);

// mlMtxStackScale(x, y, z): the top matrix scaled.
void mlMtxStackScale(float x, float y, float z) {
  mlMtxStack_s* stack = mlMtxStackGetThread();
  d3dx::D3DXMatrixScaling(stack->top + 1, x, y, z);
  MultiplyScratchOntoTop(stack);
}
DETIP_NATIVE(sub_82246CA0, mlMtxStackScale);

}  // namespace detip::native::ml
