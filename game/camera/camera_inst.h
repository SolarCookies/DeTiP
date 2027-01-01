#pragma once

// camera_inst, native: the game camera's instance as a save keeps it (stage 1 game/camera/camera_inst.cpp). Stage 1
// has no struct for it; the layout below is the serialiser's offsets, 740 bytes on the guest.

#include <cstddef>
#include <cstdint>

#include "game/cam/cam_types.h"
#include "game/ml/ml_types.h"
#include "game/prim/prim_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::camera {

// The collision cylinders a camera keeps.
inline constexpr uint32_t kCameraCylinders = 10;

// cameraInst_s.preferences (8 bytes).
struct cameraPreferences_s {
  int32_t raceCamera;
  uint32_t invertYawRotation;
};

// cameraInst_s.string: the string camera, its look at, yaw limits and distance (52 bytes).
struct cameraString_s {
  struct {
    ml::mlVec velocity;  // the look at point, saved under this name
  } lookAt;
  uint32_t setCurrentYaw;
  uint32_t limitYaw;
  float limitYawSpeedD;
  uint32_t limitYawDoReverseHitTest;
  float currentYawR;
  float targetYawR;
  float prevXZDist;
  float timeOut;
  int32_t distanceIndex;
  uint32_t initFlag;
};

// cameraInst_s.editor: the editor camera's angles and indices (24 bytes).
struct cameraEditor_s {
  float pitch;
  float yaw;
  float radius;
  int32_t yawIndex;
  int32_t pitchIndex;
  int32_t distanceIndex;
};

// cameraInst_s.lookAtBias (12 bytes).
struct cameraLookAtBias_s {
  ml::mlVec current;
};

// cameraInst_s.focus: water, flying and the overloaded position, rotation and velocity (84 bytes).
struct cameraFocus_s {
  int32_t flags;
  uint32_t inWater;
  float waterLevel;
  uint32_t flying;
  uint32_t overloadPosition;
  uint32_t overloadRotation;
  uint32_t overloadVelocity;
  ml::mlVec position;
  ml::mlQuat rotation;
  ml::mlVec velocity;
  uint32_t lookAtBiasSet;
  ml::mlVec lookAtBiasPosition;
};

// cameraInst_s: the camera instance (740 bytes on the guest).
struct cameraInst_s {
  cam::camVirt_s vcam;                              // +0x000
  float radius;                                     // +0x078
  uint32_t connected;                               // +0x07C
  Ptr<avatar::avatarInst_s> previousFocalAvatar;    // +0x080
  cameraPreferences_s preferences;                  // +0x084
  uint32_t firstTick;                               // +0x08C
  uint32_t firstTickInThisMode;                     // +0x090
  uint32_t firstPerson;                             // +0x094
  uint32_t wasFirstPerson;                          // +0x098
  float firstPersonPitch;                           // +0x09C
  float firstPersonYaw;                             // +0x0A0
  ml::mlV2_s previousStick;                         // +0x0A4
  int32_t mode;                                     // +0x0AC
  int32_t numCylinders;                             // +0x0B0
  prim::PrimCylinder_s cylinders[kCameraCylinders]; // +0x0B4
  ml::mlVec velocity;                               // +0x1F4
  ml::mlVec wantedVelocity;                         // +0x200
  ml::mlVec wantedPosition;                         // +0x20C
  ml::mlVec lookAtPosition;                         // +0x218
  ml::mlVec wantedLookAtPosition;                   // +0x224
  cameraString_s string;                            // +0x230
  cameraEditor_s editor;                            // +0x264
  cameraLookAtBias_s lookAtBias;                    // +0x27C
  cameraFocus_s focus;                              // +0x288
  int32_t distanceOverride;                         // +0x2DC
  Ptr<void> vehicle;                                // +0x2E0, a saved structure the serialiser only points at
};

static_assert(sizeof(cameraPreferences_s) == 8 && sizeof(cameraString_s) == 52 && sizeof(cameraEditor_s) == 24);
static_assert(sizeof(cameraLookAtBias_s) == 12 && sizeof(cameraFocus_s) == 84);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cameraInst_s) == 740);
static_assert(offsetof(cameraInst_s, cylinders) == 0xB4 && offsetof(cameraInst_s, string) == 0x230 && offsetof(cameraInst_s, vehicle) == 0x2E0);
#endif

int32_t cameraInst_Serialise(serialise::serialiseStream_s* stream, cameraInst_s* camera);

}  // namespace detip::native::camera
