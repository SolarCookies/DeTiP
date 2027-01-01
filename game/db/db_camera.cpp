// db_camera, native: animated cameras: a float stream per position and rotation component.

#include "game/db/db.h"

#include "core/native.h"
#include "game/db/db_support.h"
#include "math/math_quat.h"

namespace detip::native::db {

namespace {

// The key of a stream nearest below time, without interpolation: the last one past the end.
float KeyAtTime(const dbFloatStream_s* stream, float time) {
  const uint32_t count = stream->numKeys;
  const float scaled = time / stream->duration * static_cast<float>(static_cast<int32_t>(count));
  uint32_t key = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(scaled));
  if (key >= count) {
    key = count - 1;
  }
  return stream->keys[key];
}

}  // namespace

// dbCameraRelocate(camera, offset): the key pointers of every stream moved by offset (the last stream only when it has
// keys).
void dbCameraRelocate(dbCamera_s* camera, ptrdiff_t offset) {
  for (dbFloatStream_s& stream : camera->position) {
    RelocateBy(stream.keys, offset);
  }
  for (dbFloatStream_s& stream : camera->rotation) {
    RelocateBy(stream.keys, offset);
  }
  RelocateBy(camera->lens.keys, offset);
  if (camera->aspect.keys != nullptr) {
    RelocateBy(camera->aspect.keys, offset);
  }
}
DETIP_NATIVE(sub_821FA6B8, dbCameraRelocate);

// dbCameraGetPositionAtTime(camera, time, position, interpolate): the camera position at time, between the keys
// around it when interpolate is set, else the key at or before it.
void dbCameraGetPositionAtTime(const dbCamera_s* camera, float time, mlVec* position, int32_t interpolate) {
  if (interpolate == 0) {
    position->x = KeyAtTime(&camera->position[0], time);
    position->y = KeyAtTime(&camera->position[1], time);
    position->z = KeyAtTime(&camera->position[2], time);
    return;
  }
  // The original's two frame slots, which the three components pass in turn as from and to.
  float slot58;
  float slot50;
  const float t0 = dbFloatStreamGetLinearlyInterpolatedPositionAtTime(&camera->position[0], time, &slot58, &slot50);
  position->x = (1.0f - t0) * slot58 + slot50 * t0;
  const float t1 = dbFloatStreamGetLinearlyInterpolatedPositionAtTime(&camera->position[1], time, &slot50, &slot58);
  position->y = (1.0f - t1) * slot50 + slot58 * t1;
  const float t2 = dbFloatStreamGetLinearlyInterpolatedPositionAtTime(&camera->position[2], time, &slot50, &slot58);
  position->z = (1.0f - t2) * slot50 + slot58 * t2;
}
DETIP_NATIVE(sub_821FA740, dbCameraGetPositionAtTime);

// dbCameraGetRotationAtTime(camera, time, rotation, interpolate): the camera rotation at time, a quaternion slerped
// between the keys around it (by the x stream fraction) when interpolate is set, else the keys at or before it.
void dbCameraGetRotationAtTime(const dbCamera_s* camera, float time, mlQuat* rotation, int32_t interpolate) {
  if (interpolate == 0) {
    rotation->x = KeyAtTime(&camera->rotation[0], time);
    rotation->y = KeyAtTime(&camera->rotation[1], time);
    rotation->z = KeyAtTime(&camera->rotation[2], time);
    rotation->w = KeyAtTime(&camera->rotation[3], time);
    return;
  }
  mlQuat from;
  mlQuat to;
  float* fromKeys = &from.x;
  float* toKeys = &to.x;
  const float t = dbFloatStreamGetLinearlyInterpolatedPositionAtTime(&camera->rotation[0], time, fromKeys, toKeys);
  for (uint32_t i = 1; i < 4; ++i) {
    dbFloatStreamGetLinearlyInterpolatedPositionAtTime(&camera->rotation[i], time, fromKeys + i, toKeys + i);
  }
  math::mathQuatSlerp(&from, &to, rotation, t);
}
DETIP_NATIVE(sub_821FA900, dbCameraGetRotationAtTime);

}  // namespace detip::native::db
