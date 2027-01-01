// camera_inst, native: the camera instance's serialiser, which saves and restores the game camera's state (stage 1
// game/camera/camera_inst.cpp).

#include "game/camera/camera_inst.h"

#include "game/cam/cam.h"
#include "game/ml/ml_serialise.h"
#include "game/prim/prim.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::camera {

namespace {

using serialise::serialiseStream_s;

// The structure type ids of the members.
constexpr uint32_t kTypeIdSubStructure = 19;  // a structure in place, unregistered
constexpr uint32_t kTypeIdCamVirt = 9027;     // camVirt_s
constexpr uint32_t kTypeIdCylinder = 9049;    // PrimCylinder_s
constexpr uint32_t kTypeIdV2 = 1012;          // mlV2_s
constexpr uint32_t kTypeIdQuat = 1015;        // mlQuat

// A structure in place whose end is not checked (the guest's sub structure macro): its body runs after a good begin;
// a failed begin clears a read member and fails the stream.
template <typename T, typename Body>
void SerialiseSubStructure(serialiseStream_s* stream, T* member, const char* name, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, kTypeIdSubStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(T));
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, sizeof(T));
}

void SerialiseVec(serialiseStream_s* stream, ml::mlVec* vec, const char* name) {
  serialise::RWStructure(stream, vec, name, ml::kTypeIdVec, 1, ml::mlVec_Serialise);
}

}  // namespace

// cameraInst_Serialise(stream, camera): the camera instance: its virtual camera, radius, connection and previous focal
// avatar, its preferences, first tick and first person state, the previous stick, its mode, its ten cylinders (a loop
// of one name), the velocities and wanted positions, the string camera (its look at, yaw limits and distance), the
// editor's angles, the look at bias, the focus (water, flying, the overloaded position, rotation and velocity, the
// bias position), the distance override and the vehicle. The mode, an enum, leaves the stream's success alone.
// Returns 1.
int32_t cameraInst_Serialise(serialiseStream_s* stream, cameraInst_s* camera) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(cameraInst_s));
  RWStructure(stream, &camera->vcam, "vcam", kTypeIdCamVirt, 1, cam::camVirt_Serialise);
  RWFloat(stream, &camera->radius, "radius");
  RWBool(stream, &camera->connected, "connected");
  RWPointer(stream, &camera->previousFocalAvatar, "previousFocalAvatar");
  SerialiseSubStructure(stream, &camera->preferences, "preferences", [&] {
    RWInt(stream, &camera->preferences.raceCamera, "raceCamera");
    RWBool(stream, &camera->preferences.invertYawRotation, "invertYawRotation");
  });
  RWBool(stream, &camera->firstTick, "firstTick");
  RWBool(stream, &camera->firstTickInThisMode, "firstTickInThisMode");
  RWBool(stream, &camera->firstPerson, "firstPerson");
  RWBool(stream, &camera->wasFirstPerson, "wasFirstPerson");
  RWFloat(stream, &camera->firstPersonPitch, "firstPersonPitch");
  RWFloat(stream, &camera->firstPersonYaw, "firstPersonYaw");
  RWStructure(stream, &camera->previousStick, "previousStick", kTypeIdV2, 1, ml::mlV2_Serialise);
  RWIntLeaveSuccess(stream, &camera->mode, "mode");
  RWInt(stream, &camera->numCylinders, "numCylinders");
  stream->isSerialisingLoop = 1;
  for (prim::PrimCylinder_s& cylinder : camera->cylinders) {
    RWStructure(stream, &cylinder, "cylinders", kTypeIdCylinder, 1, prim::PrimCylinder_Serialise);
  }
  stream->isSerialisingLoop = 0;
  SerialiseVec(stream, &camera->velocity, "velocity");
  SerialiseVec(stream, &camera->wantedVelocity, "wantedVelocity");
  SerialiseVec(stream, &camera->wantedPosition, "wantedPosition");
  SerialiseVec(stream, &camera->lookAtPosition, "lookAtPosition");
  SerialiseVec(stream, &camera->wantedLookAtPosition, "wantedLookAtPosition");
  cameraString_s& string = camera->string;
  SerialiseSubStructure(stream, &string, "string", [&] {
    SerialiseSubStructure(stream, &string.lookAt, "lookAt", [&] {
      SerialiseVec(stream, &string.lookAt.velocity, "velocity");
    });
    RWBool(stream, &string.setCurrentYaw, "setCurrentYaw");
    RWBool(stream, &string.limitYaw, "limitYaw");
    RWFloat(stream, &string.limitYawSpeedD, "limitYawSpeedD");
    RWBool(stream, &string.limitYawDoReverseHitTest, "limitYawDoReverseHitTest");
    RWFloat(stream, &string.currentYawR, "currentYawR");
    RWFloat(stream, &string.targetYawR, "targetYawR");
    RWFloat(stream, &string.prevXZDist, "prevXZDist");
    RWFloat(stream, &string.timeOut, "timeOut");
    RWInt(stream, &string.distanceIndex, "distanceIndex");
    RWBool(stream, &string.initFlag, "initFlag");
  });
  cameraEditor_s& editor = camera->editor;
  SerialiseSubStructure(stream, &editor, "editor", [&] {
    RWFloat(stream, &editor.pitch, "pitch");
    RWFloat(stream, &editor.yaw, "yaw");
    RWFloat(stream, &editor.radius, "radius");
    RWInt(stream, &editor.yawIndex, "yawIndex");
    RWInt(stream, &editor.pitchIndex, "pitchIndex");
    RWInt(stream, &editor.distanceIndex, "distanceIndex");
  });
  SerialiseSubStructure(stream, &camera->lookAtBias, "lookAtBias", [&] {
    SerialiseVec(stream, &camera->lookAtBias.current, "current");
  });
  cameraFocus_s& focus = camera->focus;
  SerialiseSubStructure(stream, &focus, "focus", [&] {
    RWInt(stream, &focus.flags, "flags");
    RWBool(stream, &focus.inWater, "inWater");
    RWFloat(stream, &focus.waterLevel, "waterLevel");
    RWBool(stream, &focus.flying, "flying");
    RWBool(stream, &focus.overloadPosition, "overloadPosition");
    RWBool(stream, &focus.overloadRotation, "overloadRotation");
    RWBool(stream, &focus.overloadVelocity, "overloadVelocity");
    SerialiseVec(stream, &focus.position, "position");
    RWStructure(stream, &focus.rotation, "rotation", kTypeIdQuat, 1, ml::mlQuat_Serialise);
    SerialiseVec(stream, &focus.velocity, "velocity");
    RWBool(stream, &focus.lookAtBiasSet, "lookAtBiasSet");
    SerialiseVec(stream, &focus.lookAtBiasPosition, "lookAtBiasPosition");
  });
  RWInt(stream, &camera->distanceOverride, "distanceOverride");
  RWPointer(stream, &camera->vehicle, "vehicle");
  return 1;
}
DETIP_NATIVE(sub_821F3AC8, cameraInst_Serialise);

}  // namespace detip::native::camera
