// entity_scenecontrol_pinata_headcamera, native: the pinata head camera scene controller: the "Head Camera" pans to
// the followed avatar's head and looks the way it looks, and the avatar stops drawing when it is in the way.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_headcamera.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/scene/scene_obj_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The avatar's joints that make its head and the point it looks from.
constexpr uint32_t kJointEyeLeft = 7;
constexpr uint32_t kJointEyeRight = 6;
constexpr uint32_t kJointNeck = 4;

constexpr float kNearDistance = 20.0f;                           // 0x8215C718: closer than this the camera pans at its own blend
constexpr float kHitRadius = 6.0f;                               // 0x821319B0
constexpr float kPanBlend = std::bit_cast<float>(0x3DA3D70Au);   // 0x821611E4, 0.08

// The class's getSize: bifPartPerchPath_meGetSize (0x822BB1B8) on the guest, a bif getter whose sizes (176 and 208
// bytes) are this class's. Natively the class reports its own structs' sizes, so this stands for no function.
void HeadCameraGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataHeadCameraInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}

// meInstConstruct(inst): the head camera's pan speed. Always 1.
int32_t meInstConstruct(entitySceneControlPinataHeadCameraInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->blendScale = kPanBlend;
  return 1;
}
DETIP_NATIVE(sub_823D87E8, meInstConstruct);

// meGetAvatarHeadAndLookVector(avatar, head, look): the avatar's head (between its eye joints) and the way it looks
// on the ground (away from the neck, normalised, no height). 0 when there is no avatar or a joint is missing.
int32_t meGetAvatarHeadAndLookVector(avatar::avatarInst_s* avatar, ml::mlVec* head, ml::mlVec* look) {
  if (avatar == nullptr) {
    return 0;
  }
  ml::mlVec left;
  ml::mlVec right;
  ml::mlVec neck;
  const int32_t hasLeft = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointEyeLeft, &left, 0);
  const int32_t hasRight = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointEyeRight, &right, 0);
  const int32_t hasNeck = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointNeck, &neck, 0);
  if (hasLeft == 0 || hasRight == 0 || hasNeck == 0) {
    return 0;
  }
  const ml::mlVec scaled = (left + right) * 0.5f;
  *head = scaled;
  const float dx = (scaled.x - neck.x) * -1.0f;
  const float dz = (scaled.z - neck.z) * -1.0f;
  const float scale = ml::mlFastInvSqrt(dx * dx + dz * dz);
  *look = {dx * scale, scale * 0.0f, dz * scale};
  return 1;
}
DETIP_NATIVE(sub_823D8850, meGetAvatarHeadAndLookVector);

// meCheckCameraHits(inst, offset): a sphere (radius 6) swept from the camera by `offset`; the followed avatar stops
// drawing when the sweep hits it.
void meCheckCameraHits(entitySceneControlPinataHeadCameraInst_s* inst, const ml::mlVec* offset) {
  const cam::camVirt_s* const camera = inst->headCamera;
  ml::mlVec from = camera->pos;
  ml::mlVec to = *offset + from;
  scene::sceneObjHitWorkspace_s* const hit = scene::sceneObjHitLock(app::appSceneGetObjHits(inst->base.scene));
  if (scene::sceneObjHitTestMovingSphereVol(hit, &from, &to, kHitRadius, 0xFFFFFFFFu) != 0) {
    const uint8_t count = static_cast<uint8_t>(hit->numContacts);
    for (uint8_t i = 0; i < count; i = static_cast<uint8_t>(i + 1)) {
      avatar::avatarInst_s* const avatar = inst->avatar;
      if (hit->contacts[i].avatar.get() == avatar) {
        avatar::avatarDrawRemoveFromLists(avatar, 0);
      }
    }
  }
  scene::sceneObjHitUnlock(hit);
}
DETIP_NATIVE(sub_823D8B90, meCheckCameraHits);

// mePanToPosition(inst, head, look): the "Head Camera" in view moves toward the head and turns toward the look. Far
// away (over 20) it closes the scene step's share of the gap each frame, close up its own blend; the followed avatar
// stops drawing when it is in the way of the move.
void mePanToPosition(entitySceneControlPinataHeadCameraInst_s* inst, const ml::mlVec* head, const ml::mlVec* look) {
  ds::dsLinkedListNode_s* node = cam::camManGetWorkspace()->connectedListSentinel.nextPtr;
  if (node == nullptr) {
    return;
  }
  while (gl::glStringCompareI(reinterpret_cast<cam::camVirt_s*>(node)->name, "Head Camera") != 0) {
    node = node->nextPtr;
    if (node == nullptr) {
      return;
    }
  }
  cam::camVirt_s* const camera = reinterpret_cast<cam::camVirt_s*>(node);
  ml::mlVec facing{};
  ml::mlVecFromPitchYawRad(&facing, camera->rot.p, camera->rot.y, 1.0f);
  facing *= ml::mlFastInvSqrt(LengthSq(facing));
  const float distance = Distance(*head, camera->pos);
  float blend;
  if (!(distance <= kNearDistance)) {
    blend = SceneStepWhileRunning(inst->base.scene);
  } else {
    // Frame rate fix: the original closes the whole blend every frame, so above 30 fps the camera followed more stiffly.
    blend = frame_rate::ShareOver(inst->blendScale, frame_rate::FrameSeconds());
  }
  const ml::mlVec turned = Lerp(facing, *look, blend);
  const ml::mlVec moved = Lerp(camera->pos, *head, blend);
  ml::mlRot_s rot = camera->rot;
  ml::mlVecGetPitchYaw(&turned, &rot.p, &rot.y);
  ml::mlVec step = moved - camera->pos;
  meCheckCameraHits(inst, &step);
  camera->pos = moved;
  camera->rot = {rot.p, rot.y, 0.0f};
}
DETIP_NATIVE(sub_823D8990, mePanToPosition);

// meInstTick(inst): the camera pans to the followed avatar's head, looking where it looks.
void meInstTick(entitySceneControlPinataHeadCameraInst_s* inst) {
  ml::mlVec head;
  ml::mlVec look;
  if (meGetAvatarHeadAndLookVector(inst->avatar, &head, &look) == 0) {
    return;
  }
  mePanToPosition(inst, &head, &look);
}
DETIP_NATIVE(sub_823D8800, meInstTick);

}  // namespace

// entitySceneControlPinataHeadCameraClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataHeadCameraClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = HeadCameraGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823D8750, entitySceneControlPinataHeadCameraClassFuncGet);

// entitySceneControlPinataHeadCameraInst_Serialise(stream, inst): the inst (176 bytes on the guest): headCamera,
// avatar, tBlend, blendScale.
int32_t entitySceneControlPinataHeadCameraInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHeadCameraInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHeadCameraInst_s));
  RWPointer(stream, &inst->headCamera, "headCamera");
  RWPointer(stream, &inst->avatar, "avatar");
  RWFloat(stream, &inst->tBlend, "tBlend");
  RWFloat(stream, &inst->blendScale, "blendScale");
  return 1;
}
DETIP_NATIVE(sub_823D8C90, entitySceneControlPinataHeadCameraInst_Serialise);

void entitySceneControlPinataHeadCameraInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataHeadCamera, entitySceneControlPinataHeadCameraClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataHeadCamera), serialise::SerialiseFuncOf<entitySceneControlPinataHeadCameraInst_s, entitySceneControlPinataHeadCameraInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
