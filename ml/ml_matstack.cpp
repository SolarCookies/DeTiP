// ml_matstack, native: the matrix stack, a position, rotation and scale applied to its top matrix in one call.
// mlMtxStackTranslate, mlMtxStackRotRad and mlMtxStackScale each multiply the calling thread's top matrix by one
// transform; these two run them in a fixed order and skip the ones that would change nothing.

#include "ml/ml_matstack.h"

#include "core/native.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"

namespace detip::native::ml {

namespace {

constexpr uint32_t kAxisX = 'x';
constexpr uint32_t kAxisY = 'y';
constexpr uint32_t kAxisZ = 'z';

// Every component exactly zero. A NaN component is not zero.
bool IsZero(const mlVec* v) {
  return v->x == 0.0f && v->y == 0.0f && v->z == 0.0f;
}

}  // namespace

// matStackPosRotScale(position, rotation, unused, scale) (name proposed): the top matrix translated to position, rotated
// by yaw, pitch and roll in that order, then scaled. A zero position, a zero angle and a null rotation or scale are
// skipped. Callers pass 0 for unused.
void matStackPosRotScale(const mlVec* position, const mlRot_s* rotation, [[maybe_unused]] uint32_t unused, const mlVec* scale) {
  if (!IsZero(position)) {
    mlMtxStackTranslate(position->x, position->y, position->z);
  }
  if (rotation != nullptr) {
    if (rotation->y != 0.0f) {
      mlMtxStackRotRad(kAxisY, rotation->y);
    }
    if (rotation->p != 0.0f) {
      mlMtxStackRotRad(kAxisX, rotation->p);
    }
    if (rotation->r != 0.0f) {
      mlMtxStackRotRad(kAxisZ, rotation->r);
    }
  }
  if (scale != nullptr) {
    mlMtxStackScale(scale->x, scale->y, scale->z);
  }
}
DETIP_NATIVE(sub_82246D38, matStackPosRotScale);

// matStackInversePosRot(position, rotation) (name proposed): the inverse of matStackPosRotScale without the scale: the top
// matrix rotated by minus roll, minus pitch and minus yaw in that order, then translated by minus position.
void matStackInversePosRot(const mlVec* position, const mlRot_s* rotation) {
  if (rotation != nullptr) {
    if (rotation->r != 0.0f) {
      mlMtxStackRotRad(kAxisZ, -rotation->r);
    }
    if (rotation->p != 0.0f) {
      mlMtxStackRotRad(kAxisX, -rotation->p);
    }
    if (rotation->y != 0.0f) {
      mlMtxStackRotRad(kAxisY, -rotation->y);
    }
  }
  if (!IsZero(position)) {
    mlMtxStackTranslate(-position->x, -position->y, -position->z);
  }
}
DETIP_NATIVE(sub_82246E08, matStackInversePosRot);

}  // namespace detip::native::ml
