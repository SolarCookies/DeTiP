#pragma once

// cam, native: the functions of the camera system that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined.
//
// The guest keeps the main camera, the camera manager and the shakes in three globals. Natively each is one object in
// the native arena (a camera's node and the viewed camera point into them), made cleared on first use, as the guest's
// start cleared.
//
// The _Serialise functions save the cameras, the manager, the shakes and the camera moves (cam_move.cpp) through a
// serialise stream; the structure type ids they use are below.

#include <cstdint>

#include "game/cam/cam_types.h"
#include "ml/ml_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::cam {

// The structure type ids the camera's _Serialise functions pass to serialiseStreamRW_BeginStructureX.
inline constexpr uint32_t kListNodeNodeType = 1003;   // dsLinkedListNode_s
inline constexpr uint32_t kQuatNodeType = 1015;       // mlQuat
inline constexpr uint32_t kShotNodeType = 9022;       // camMoveShot_s
inline constexpr uint32_t kMarkersNodeType = 9023;    // camMoveShotMarkers_s
inline constexpr uint32_t kShotPointNodeType = 9024;  // camMoveShotPoint_s
inline constexpr uint32_t kCamVirtNodeType = 9027;    // camVirt_s
inline constexpr uint32_t kEnvelopeNodeType = 9036;   // mlEnvelope_s

// The main camera (the guest's 0x82C34D48), the camera manager (0x83D28CD8) and the shakes (0x82C34BC4).
camMainWorkspace_s* camMainGetWorkspace();
camManWorkspace_s* camManGetWorkspace();
camShakeWorkspace_s* camShakeGetWorkspace();

// The function the camera manager calls with 0 when the connected cameras change, or null (the guest's 0x83D28D58).
using camManChangedCallback_t = void (*)(uint32_t reason);
camManChangedCallback_t& camManChangedCallback();

// cam_main.cpp
void camMainSetViewport(int32_t x, int32_t y, int32_t w, int32_t h);
void camMainDisableMode(uint32_t mode, gpu::D3DDevice* device);
float camMainGetAspectRatio();
void camMainGetOutputViewport(camViewport_s* viewport);
void camMainGetPos(ml::mlVec* pos);
const ml::mlVec* camMainGetPosPtr();
void camMainUpdate(gpu::D3DDevice* device);
void meCalculateView();
void meOrthoCameraEnable(gpu::D3DDevice* device);
void meConstructClippingFrustum();
void meUpdateOutputViewport();
void camMainPostDrawLetterbox();

// cam_man.cpp
uint32_t camManBeginDrawX(uint32_t view);
void camManUpdateAndCalculateViewForActiveCameraX();
uint32_t camManUpdateAndCalculateViewX(uint32_t view, camVirt_s* cam, gpu::D3DDevice* device);
void camManConnect(uint32_t view, camVirt_s* cam);
void camManDisconnect(camVirt_s* cam);
uint32_t camManSetCameraViewX(uint32_t view, const char* name);
uint32_t camManGetNumberOfActiveCameras();
int32_t camManWorkspace_Serialise(serialise::serialiseStream_s* stream, camManWorkspace_s* ws);

// cam_move.cpp
int32_t camMoveShotPoint_Serialise(serialise::serialiseStream_s* stream, camMoveShotPoint_s* point);
int32_t camMoveShot_Serialise(serialise::serialiseStream_s* stream, camMoveShot_s* shot);
int32_t camMoveShotMarkers_Serialise(serialise::serialiseStream_s* stream, camMoveShotMarkers_s* markers);
int32_t camMoveInst_Serialise(serialise::serialiseStream_s* stream, camMoveInst_s* inst);

// cam_shake.cpp
void camShakeReset();
void camShakeTick();
void camShakeUpdateCam(ml::mlVec* pos, ml::mlRot_s* rot);
camShake_s* camShakeExecAsset(void* owner, const uint8_t* aid, const ml::mlVec* pos);
camShake_s* camShakeAlloc(void* owner, uint32_t dir);
void meRotAdd(uint32_t dir, ml::mlVec* pos, const ml::mlRot_s* rot, float amount);
int32_t camShake_Serialise(serialise::serialiseStream_s* stream, camShake_s* shake);
int32_t camShakeWorkspace_Serialise(serialise::serialiseStream_s* stream, camShakeWorkspace_s* ws);

// cam_virt.cpp
void camVirtInit(camVirt_s* cam, const char* name, uint32_t flags);
void camVirtSetFocusCallback(camVirt_s* cam, camVirtFocusFunc callback, void* data);
void camVirtGetDirVec(const camVirt_s* cam, ml::mlVec* dir);
void camVirtSetLookAt(camVirt_s* cam, const ml::mlVec* target);
void camVirtSetRotD(camVirt_s* cam, const ml::mlRot_s* rot);
void camVirtSetQuat(camVirt_s* cam, const ml::mlQuat* quat);
int32_t camVirt_Serialise(serialise::serialiseStream_s* stream, camVirt_s* cam);

}  // namespace detip::native::cam
