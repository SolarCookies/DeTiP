// cam_man, native: the camera manager: the virtual cameras connected, the one each view looks through, and handing the
// main camera over to it.
//
// camManWorkspace_Serialise is not native: serialisers walk a guest stream.

#include "game/cam/cam.h"
#include "game/cam/cam_pending.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "math/math_euler.h"
#include "math/math_vec.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_quat_b2.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cam {

namespace {

// The main camera looks through cam (cameras without their own aspect follow the display's) and is recalculated.
void ViewThrough(camVirt_s* cam, gpu::D3DDevice* device) {
  if ((cam->flags & kCamVirtOwnAspect) == 0) {
    cam->aspectType = kAspectViewport;
  }
  camMainWorkspace_s* ws = camMainGetWorkspace();
  ws->virtCam = cam;
  ws->viewIsDirty = 1;
  ws->projIsDirty = 1;
  ws->outputViewportIsDirty = 1;
  ws->isOrthoCamera = 0;
  camMainUpdate(device);
}

void ChangedCallback() {
  const camManChangedCallback_t callback = camManChangedCallback();
  if (callback != nullptr) {
    callback(0);
  }
}

// The camera a connected list node is: a camera is its own node.
camVirt_s* CameraOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<camVirt_s*>(node);
}

}  // namespace

// camManGetWorkspace(): the camera manager, made cleared on first use.
camManWorkspace_s* camManGetWorkspace() {
  static camManWorkspace_s* const workspace = New<camManWorkspace_s>();
  return workspace;
}

// camManChangedCallback(): the function called when the connected cameras change.
camManChangedCallback_t& camManChangedCallback() {
  static camManChangedCallback_t callback = nullptr;
  return callback;
}

// camManBeginDrawX(view): the view's camera, shaken, made the main camera. Returns 0 without one.
uint32_t camManBeginDrawX(uint32_t view) {
  camVirt_s* cam = camManGetWorkspace()->viewedCamera[view];
  gpu::D3DDevice* device = render::renderGetDevice();
  if (cam == nullptr) {
    return 0;
  }
  if ((cam->flags & kCamVirtEuler) != 0) {
    camShakeUpdateCam(&cam->pos, &cam->rot);
    ml::mlQuatFromRotPYR(&cam->quat, &cam->rot);
  } else {
    ml::mlRot_s rot;
    ml::mlQuat quat;
    math::mathQuatNormalize(&cam->quat, &quat);
    math::mathQuatToEuler(&quat, 0, &rot.p, &rot.y, &rot.r);
    camShakeUpdateCam(&cam->pos, &rot);
  }
  ViewThrough(cam, device);
  return camManUpdateAndCalculateViewX(view, cam, device);
}
DETIP_NATIVE(sub_821F0FE0, camManBeginDrawX);

// camManUpdateAndCalculateViewForActiveCameraX(): the first view's camera made the main camera, without a shake.
void camManUpdateAndCalculateViewForActiveCameraX() {
  gpu::D3DDevice* device = render::renderGetDevice();
  camVirt_s* cam = camManGetWorkspace()->viewedCamera[0];
  if (cam == nullptr) {
    return;
  }
  ViewThrough(cam, device);
  camManUpdateAndCalculateViewX(0, cam, device);
}
DETIP_NATIVE(sub_821F10E8, camManUpdateAndCalculateViewForActiveCameraX);

// camManUpdateAndCalculateViewX(view, cam, device): the camera's near and far planes fitted to the view and copied to
// the main camera's; leaving the orthographic camera recalculates. Returns 1.
uint32_t camManUpdateAndCalculateViewX([[maybe_unused]] uint32_t view, camVirt_s* cam, gpu::D3DDevice* device) {
  camMainWorkspace_s* ws = camMainGetWorkspace();
  support::supportCamCalculateNearFarFromView(ws, &cam->nearDist, &cam->farDist);
  const float nearDist = cam->nearDist;
  const float farDist = cam->farDist;
  camVirt_s* viewed = ws->virtCam;
  if (!(nearDist == viewed->nearDist) || !(farDist == viewed->farDist)) {
    viewed->nearDist = nearDist;
    ws->virtCam->farDist = farDist;
    ws->projIsDirty = 1;
  }
  if (ws->isOrthoCamera != 0) {
    ws->isOrthoCamera = 0;
    ws->outputViewportIsDirty = 1;
    ws->viewIsDirty = 1;
    ws->projIsDirty = 1;
    camMainUpdate(device);
  }
  return 1;
}
DETIP_NATIVE(sub_821F1190, camManUpdateAndCalculateViewX);

// camManConnect(view, cam): the camera added to the connected list, linked after the node the sentinel's prevPtr walk
// ends on (the sentinel itself while its prevPtr is null); a view without a camera takes it.
void camManConnect([[maybe_unused]] uint32_t view, camVirt_s* cam) {
  camManWorkspace_s* man = camManGetWorkspace();
  ds::dsLinkedListNode_s* last = &man->connectedListSentinel;
  while (last->prevPtr != nullptr) {
    last = last->prevPtr;
  }
  ds::dsLinkedListNode_s* node = &cam->node;
  ds::dsLinkedListNode_s* after = last->nextPtr;
  last->nextPtr = node;
  node->prevPtr = last;
  node->nextPtr = after;
  if (after != nullptr) {
    after->prevPtr = node;
  }
  if (man->viewedCamera[0] == nullptr) {
    camManSetCameraViewX(0, cam->name);
  }
  ChangedCallback();
}
DETIP_NATIVE(sub_821F1240, camManConnect);

// camManDisconnect(cam): the camera taken off the connected list; a view looking through it moves to the first
// connected camera, or to none (resetting the main camera).
void camManDisconnect(camVirt_s* cam) {
  ds::dsLinkedListNode_s* node = &cam->node;
  ds::dsLinkedListNode_s* prev = node->prevPtr;
  if (prev != nullptr) {
    prev->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
  camManWorkspace_s* man = camManGetWorkspace();
  for (uint32_t view = 0; view < kCamManNumViews; ++view) {
    if (man->viewedCamera[view] != cam) {
      continue;
    }
    // The original reads the sentinel of the view (8 bytes per view); the game has one view.
    ds::dsLinkedListNode_s* first = man->connectedListSentinel.nextPtr;
    if (first != nullptr) {
      camManSetCameraViewX(view, CameraOfNode(first)->name);
    } else {
      man->viewedCamera[view] = nullptr;
      camMainReset();
    }
    break;
  }
  ChangedCallback();
}
DETIP_NATIVE(sub_821F12E0, camManDisconnect);

// camManSetCameraViewX(view, name): the connected camera of that name (any case) viewed. An inheriting camera takes the
// position and rotation of the camera it replaces (unless that one keeps them). Returns 0 when there is no such camera.
uint32_t camManSetCameraViewX(uint32_t view, const char* name) {
  camManWorkspace_s* man = camManGetWorkspace();
  // The original reads the sentinel of the view (8 bytes per view); the game has one view.
  ds::dsLinkedListNode_s* found = man->connectedListSentinel.nextPtr;
  while (found != nullptr && gl::glStringCompareI(CameraOfNode(found)->name, name) != 0) {
    found = found->nextPtr;
  }
  if (found == nullptr) {
    return 0;
  }
  camVirt_s* cam = CameraOfNode(found);
  const camVirt_s* current = man->viewedCamera[view];
  if ((cam->flags & kCamVirtInherit) != 0 && current != nullptr && (current->flags & kCamVirtNoHandOver) == 0) {
    cam->pos = current->pos;
    if ((cam->flags & kCamVirtEuler) != 0) {
      ml::mlVec back;
      camVirtGetDirVec(man->viewedCamera[view], &back);
      back = -back;
      ml::mlVecGetPitchYaw(&back, &cam->rot.p, &cam->rot.y);
      cam->rot.r = 0.0f;
    } else {
      const camVirt_s* source = man->viewedCamera[view];
      if ((source->flags & kCamVirtEuler) != 0) {
        math::mathEulerToQuat(0, source->rot.p, source->rot.y, source->rot.r, &cam->quat);
      } else {
        cam->quat = source->quat;
      }
    }
  }
  man->viewedCamera[view] = cam;
  gpu::D3DDevice* device = render::renderGetDevice();
  ViewThrough(cam, device);
  camManUpdateAndCalculateViewX(view, cam, device);
  return 1;
}
DETIP_NATIVE(sub_821F13D0, camManSetCameraViewX);

// camManGetNumberOfActiveCameras(): 1 when the view has a camera, else 0.
uint32_t camManGetNumberOfActiveCameras() {
  return camManGetWorkspace()->viewedCamera[0] != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_821F15A0, camManGetNumberOfActiveCameras);

// camManWorkspace_Serialise(stream, ws): the connected list's sentinel and the viewed camera pointer, the pointer in a
// sub structure of its own. Returns 1.
int32_t camManWorkspace_Serialise(serialise::serialiseStream_s* stream, camManWorkspace_s* ws) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camManWorkspace_s));
  RWStructure(stream, &ws->connectedListSentinel, "connectedListSentinel", kListNodeNodeType, 1, ds::dsLinkedListNode_Serialise);
  Ptr<camVirt_s>* const viewed = &ws->viewedCamera[0];
  if (serialiseStreamRW_BeginStructureX(stream, viewed, "viewedCamera", kNodeSubStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(*viewed));
    RWPointer(stream, viewed, "cam");
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  serialiseStreamRW_Failed(stream, viewed, sizeof(*viewed));
  return 1;
}
DETIP_NATIVE(sub_821F15C0, camManWorkspace_Serialise);

}  // namespace detip::native::cam
