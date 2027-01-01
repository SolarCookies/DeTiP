// cam_virt, native: virtual cameras: a position, a rotation (euler angles or a quaternion), the lens and the name the
// camera manager finds them by.
//
// camVirt_Serialise is not native: serialisers walk a guest stream.

#include <bit>

#include "game/cam/cam.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "math/math_euler.h"
#include "math/math_vec.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_quat.h"
#include "ml/ml_quat_b2.h"
#include "ml/ml_vec_b1.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::cam {

namespace {

constexpr float kDefaultNear = std::bit_cast<float>(0x3C23D70Au);             // 0x820E62A4, 0.01
constexpr float kDefaultFar = 100.0f;                                         // 0x8215C72C
constexpr float kNoFocalLength = -1.0f;                                       // 0x820F5ABC
constexpr float kDirLength = -1.0f;                                           // 0x820F5ABC: the camera looks down -z
constexpr double kTurnsToRad = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0, 2 pi from a float

// The direction a camera with no rotation looks (0x821160F4).
constexpr ml::mlVec kForwardVec = {0.0f, 0.0f, -1.0f};

// An angle in degrees to radians, wrapped to a turn either way of 0 (fctid rounds to the nearest turn).
float WrapDegrees(float degrees) {
  const float turns = (degrees * ml::kDegreesToRadians) * ml::kInverseTwoPi;
  const float whole = static_cast<float>(ml::fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTurnsToRad);
}

// strncpy_s(name, 33, source, 32), as camVirtInit calls it: at most 32 characters, always terminated, the rest of the
// buffer left as it was.
void CopyName(char* name, const char* source) {
  uint32_t length = 0;
  while (length < kCamVirtNameSize - 1 && source[length] != '\0') {
    name[length] = source[length];
    ++length;
  }
  name[length] = '\0';
}

}  // namespace

// camVirtInit(cam, name, flags): a camera at the origin with no rotation, a 16:9 aspect, the default lens (0.01 to
// 100) and the name given.
void camVirtInit(camVirt_s* cam, const char* name, uint32_t flags) {
  cam->pos = {0.0f, 0.0f, 0.0f};
  cam->flags = static_cast<uint8_t>(flags);
  if ((flags & kCamVirtEuler) != 0) {
    cam->rot = {0.0f, 0.0f, 0.0f};
  } else {
    ml::mlQuatIdentity(&cam->quat);
  }
  cam->aspectType = kAspect16x9;
  cam->focalLength = kNoFocalLength;
  cam->nearDist = kDefaultNear;
  cam->farDist = kDefaultFar;
  CopyName(cam->name, name);
  cam->node.prevPtr = nullptr;
  cam->node.nextPtr = nullptr;
  cam->planeIdx = 0;
  cam->focusCallback = nullptr;
  cam->focusData = nullptr;
}
DETIP_NATIVE(sub_821F3340, camVirtInit);

// camVirtSetFocusCallback(cam, callback, data): the camera's focus callback and the data it is called with, written
// inline by the race; null clears both.
void camVirtSetFocusCallback(camVirt_s* cam, camVirtFocusFunc callback, void* data) {
  cam->focusCallback = callback;
  cam->focusData = data;
}

// camVirtGetDirVec(cam, dir): the unit direction the camera looks in.
void camVirtGetDirVec(const camVirt_s* cam, ml::mlVec* dir) {
  if ((cam->flags & kCamVirtEuler) != 0) {
    const float pitch = cam->rot.p;
    const float yaw = cam->rot.y;
    *dir = {};
    ml::mlVecFromPitchYawRad(dir, pitch, yaw, kDirLength);
    return;
  }
  ml::mlQuatMultVec(&cam->quat, &kForwardVec, dir);
  ml::mlVecMeNormalize(dir);
}
DETIP_NATIVE(sub_821F3410, camVirtGetDirVec);

// camVirtSetLookAt(cam, target): the camera turned to look at target (no roll). The pitch and yaw are those
// mlVecGetPitchYawTo gives with target first and the camera's position second, as the original passes them.
void camVirtSetLookAt(camVirt_s* cam, const ml::mlVec* target) {
  const ml::mlVec from = cam->pos;
  float pitch;
  float yaw;
  ml::mlVecGetPitchYawTo(target, &from, &pitch, &yaw);
  if ((cam->flags & kCamVirtEuler) != 0) {
    cam->rot = {pitch, yaw, 0.0f};
    return;
  }
  ml::mlQuat quat;
  math::mathEulerToQuat(0, pitch, yaw, 0.0f, &quat);
  camVirtSetQuat(cam, &quat);
}
DETIP_NATIVE(sub_821F3498, camVirtSetLookAt);

// camVirtSetRotD(cam, rot): the euler angles set from degrees, each wrapped to radians.
void camVirtSetRotD(camVirt_s* cam, const ml::mlRot_s* rot) {
  cam->rot.p = WrapDegrees(rot->p);
  cam->rot.y = WrapDegrees(rot->y);
  cam->rot.r = WrapDegrees(rot->r);
}
DETIP_NATIVE(sub_821F3550, camVirtSetRotD);

// camVirtSetQuat(cam, quat): the rotation set from a quaternion, converted to euler angles for an euler camera (the
// pitch negated and the yaw turned half way round).
void camVirtSetQuat(camVirt_s* cam, const ml::mlQuat* quat) {
  if ((cam->flags & kCamVirtEuler) == 0) {
    cam->quat = *quat;
    return;
  }
  ml::mlQuat normalized;
  float euler[3];
  math::mathQuatNormalize(quat, &normalized);
  math::mathQuatToEuler(&normalized, 0, &euler[0], &euler[1], &euler[2]);
  cam->rot.p = -euler[0];
  cam->rot.y = euler[1] + ml::kPi;
  cam->rot.r = euler[2];
}
DETIP_NATIVE(sub_821F35E8, camVirtSetQuat);

// camVirt_Serialise(stream, cam): the position, the quaternion (not the euler angles) in a rotation sub structure that
// covers both, the lens, the name, flags, plane and screen values. aspectType leaves the stream's success as it was.
// Returns 1.
int32_t camVirt_Serialise(serialise::serialiseStream_s* stream, camVirt_s* cam) {
  using namespace serialise;
  constexpr uint32_t kRotationSize = sizeof(cam->rot) + sizeof(cam->quat);  // the euler angles and the quaternion
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camVirt_s));
  RWStructure(stream, &cam->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  if (serialiseStreamRW_BeginStructureX(stream, &cam->rot, "rotation", kNodeSubStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, kRotationSize);
    RWStructure(stream, &cam->quat, "quat", kQuatNodeType, 1, ml::mlQuat_Serialise);
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialiseStreamRW_Failed(stream, &cam->rot, kRotationSize);
  }
  RWFloat(stream, &cam->focalLength, "focalLength");
  RWFloat(stream, &cam->nearDist, "nearDist");
  RWFloat(stream, &cam->farDist, "farDist");
  RWIntLeaveSuccess(stream, &cam->aspectType, "aspectType");
  RWString(stream, cam->name, sizeof(cam->name), "name");
  RWByte(stream, &cam->flags, "flags");
  RWByte(stream, &cam->planeIdx, "planeIdx");
  RWFloat(stream, &cam->screenRatio, "screenRatio");
  RWFloat(stream, &cam->screenDist, "screenDist");
  return 1;
}
DETIP_NATIVE(sub_821F36A0, camVirt_Serialise);

}  // namespace detip::native::cam
