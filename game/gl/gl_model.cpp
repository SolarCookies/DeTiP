// gl_model, native: model instances: making, copying and killing them, their poses, switches and colour displacements,
// their point lights, and drawing them through the scene graph.

#include <algorithm>
#include <bit>
#include <cstring>
#include <vector>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_model_pending.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/light/light_types.h"
#include "game/render/render_device_draw.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core.h"
#include "game/video/video_main_ida.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::gl {

namespace {

using model::kModelLightRefCount;
using model::kModelSwitchBytes;
using model::modelInst_s;

constexpr float kOrthoDepth = -50.0f;                                    // 0x82161194: the z of an orthographic model
constexpr float kOrthoScalePerLine = std::bit_cast<float>(0x3AB60B61u);  // 0x82161AD8: 1 / 720

constexpr uint64_t kAssetTypeModelExtras = 69;  // the asset type of a model's extras, in the top 7 bits of its id
constexpr uint64_t kAssetIdTypeMask = 0xFE00000000000000ull;
constexpr uint32_t kDefaultSolidColour = 0xFFFFFFFFu;  // 0x820E8FF8

// Opaque dithering: the alpha to mask offsets the device gets (the top byte of RB_COLORCONTROL) and the alpha a
// dithered solid colour draws with.
constexpr uint32_t kDitherAlphaToMaskOffsets = 135;
constexpr uint32_t kDitherAlpha = 180;

// The furLayerJump and isFurEnabled a model without fur leaves the thread's draw workspace with.
constexpr int32_t kNoFurLayerJump = 16;

constexpr uint32_t kAxisX = 'x';
constexpr uint32_t kAxisY = 'y';
constexpr uint32_t kAxisZ = 'z';

// The switch overlay a draw opens on its thread (native only, glModelSwitchOverlayBegin): one model's camera 0 switch
// bytes, copied when it opens. While it is open, glModelSetSwitchState on that model writes the copy and the visibility
// walks read it, so a draw's own switches never reach the model, whose switch bytes the game thread owns and saves.
struct SwitchOverlay {
  const modelInst_s* model = nullptr;
  uint8_t bytes[kModelSwitchBytes] = {};
};
thread_local SwitchOverlay t_switchOverlay;

// The camera 0 switch bytes a visibility walk on this thread reads for model.
const uint8_t* SwitchStatesForDraw(const modelInst_s* model) {
  return t_switchOverlay.model == model ? t_switchOverlay.bytes : model->switchStateArray[0];
}

// The calling thread's target device (glModelWorkspace_s.device[thread slot] on the guest).
thread_local gpu::D3DDevice* tTargetDevice = nullptr;

// The active scene's pose buffer index. The guest reads it through the active scene unit without a check (a low guest
// address without one, which holds 0); natively no scene is buffer 0.
uint32_t ActivePoseBuffer() {
  const app::appScene_s* const scene = app::appSceneGetActiveScene();
  return scene != nullptr ? static_cast<uint32_t>(scene->poseIndex) : 0u;
}

// The scene graph of a model unit (dbModel_s +0x10, then +0x30).
scenegraph::dbScenegraph_s* ModelScenegraph(const db::dbModel_s* model) {
  return model->runtime->scenegraph;
}

// The asset id of a model's extras: the model's id with the type changed.
void ExtrasAssetId(const uint8_t* modelAid, uint8_t* extrasAid) {
  asset::StoreAid(extrasAid, (asset::LoadAid(modelAid) & ~kAssetIdTypeMask) | (kAssetTypeModelExtras << 57));
}

// The extras unit of a model asset, or null when the database has none.
db::dbModel_s* OpenModelExtras(const uint8_t* modelAid) {
  uint8_t extrasAid[8];
  ExtrasAssetId(modelAid, extrasAid);
  if (asset::assetDbExists(extrasAid) == 0) {
    return nullptr;
  }
  return static_cast<db::dbModel_s*>(asset::assetManOpen_821D1CD0(extrasAid));
}

// A loading step: the loading screen gets a frame and the garden keeps ticking under the active scene.
void LoadingStep() {
  video::videoMainUpdateUILoadingScreen();
  app::appSceneKeepGardenTicking(app::appSceneGetActiveScene());
}

// One more reference to the unit holding data (its count in bits 1 to 15, bit 0 kept). The guest writes through a
// null unit without a check; natively a unit that is not found is skipped.
void AddUnitReference(const void* data) {
  asset::assetManUnit_s* const unit = asset::meFindUnitByData(data);
  if (unit == nullptr) {
    return;
  }
  const uint32_t value = unit->refCount;
  unit->refCount = static_cast<uint16_t>((((value & ~1u) + 2) & ~1u) | (value & 1u));
}

// The pose of buffer index: its override when set, else its standard pose.
anim::animPose_s* IndexedPose(const modelInst_s* draw, uint32_t index) {
  const model::glModelPose_s& pose = draw->pose[index];
  return pose.override != nullptr ? pose.override.get() : pose.standard.get();
}

// The node table of a new instance: all 255, then filled from the scene graph.
void FillNodeTable(modelInst_s* draw, const scenegraph::dbScenegraph_s* sg) {
  Ptr<scenegraph::ndGroup_s>* const table = draw->sgInst.nodeArray;
  std::memset(table, 255, static_cast<size_t>(sg->visArraySize) * sizeof(Ptr<scenegraph::ndGroup_s>));
  scenegraph::scenegraphFillNodeTable(sg->sgRoot, table);
}

ml::mlMtx44* MatStackTop() {
  return ml::mlMtxStackGetThread()->top;
}

// mlMtxStackRotRad about y, then x, then z: every glModel draw applies a pitch, yaw, roll rotation.
void MatStackRotatePYR(float pitch, float yaw, float roll) {
  ml::mlMtxStackRotRad(kAxisY, yaw);
  ml::mlMtxStackRotRad(kAxisX, pitch);
  ml::mlMtxStackRotRad(kAxisZ, roll);
}

// An orthographic position: x and y scaled from 0..1 to the output viewport, at a fixed depth.
void MatStackTranslateOrtho(const ml::mlVec2* xy) {
  float x = 0.0f;
  float y = 0.0f;
  if (xy != nullptr) {
    cam::meUpdateOutputViewport();
    const int32_t height = cam::camMainGetWorkspace()->outputViewport.h;
    cam::meUpdateOutputViewport();
    const int32_t width = cam::camMainGetWorkspace()->outputViewport.w;
    y = xy->y * static_cast<float>(height);
    x = static_cast<float>(width) * xy->x;
  }
  ml::mlMtxStackTranslate(x, y, kOrthoDepth);
}

void NegatePlaneDistances(ml::mlFrustum_s* frustum) {
  for (ml::mlVec4& plane : frustum->planes) {
    plane.w = -plane.w;
  }
}

// A camera's clip frustum moved into model space by inverse: copied, its plane distances negated around the transform
// and back.
void CameraFrustumInModelSpace(ml::mlFrustum_s* frustum, const ml::mlFrustum_s& camera, const ml::mlMtx44* inverse) {
  *frustum = camera;
  NegatePlaneDistances(frustum);
  support::supportFrustumTransformFrustum(frustum, frustum, inverse);
  NegatePlaneDistances(frustum);
}

// The visible node words of an instance cleared, as each visibility function starts.
void ClearVisibleNodes(scenegraph::scenegraphInst_s* inst) {
  if (inst->nodeCount != 0) {
    std::memset(inst->visArray, 0, static_cast<size_t>(static_cast<uint32_t>(inst->nodeCount)) * sizeof(int32_t));
  }
}

}  // namespace

glModelWorkspace_s* glModelGetWorkspace() {
  static glModelWorkspace_s* workspace = New<glModelWorkspace_s>();
  return workspace;
}

gpu::D3DDevice* glModelGetTargetDevice() {
  return tTargetDevice;
}

// glModelSetTargetDevice(targetDevice): the device the calling thread's model draws go to.
void glModelSetTargetDevice(gpu::D3DDevice* targetDevice) {
  tTargetDevice = targetDevice;
}
DETIP_NATIVE(sub_82224558, glModelSetTargetDevice);

// glModelMake(aid, a): opens a model asset (and its extras when the database has them) and makes an instance of it
// with a pose, giving the loading screen a frame between the steps. Null when the asset does not open. a is not read
// in retail (callers pass 1).
model::modelInst_s* glModelMake(const uint8_t* aid, [[maybe_unused]] uint32_t a) {
  LoadingStep();
  db::dbModel_s* const model = static_cast<db::dbModel_s*>(asset::assetManOpen_821D1CD0(aid));
  if (model == nullptr) {
    return nullptr;
  }
  uint8_t extrasAid[8];
  ExtrasAssetId(aid, extrasAid);
  LoadingStep();
  db::dbModel_s* extras = nullptr;
  if (asset::assetDbExists(extrasAid) != 0) {
    extras = static_cast<db::dbModel_s*>(asset::assetManOpen_821D1CD0(extrasAid));
  }
  LoadingStep();
  modelInst_s* const draw = meMakeModel(aid, model, extras, 1);
  glModel_meConstructModel(draw, 1, 1);
  LoadingStep();
  return draw;
}
DETIP_NATIVE(sub_822245A0, glModelMake);

// glModelMakeFromDbModel(aid, model, createMtxBuffer): an instance of a model unit already loaded, taking a reference to
// it (before the null check, as the original). createMtxBuffer is not read: retail always makes one.
model::modelInst_s* glModelMakeFromDbModel(const uint8_t* aid, db::dbModel_s* model, [[maybe_unused]] uint32_t createMtxBuffer) {
  AddUnitReference(model);
  if (model == nullptr) {
    return nullptr;
  }
  db::dbModel_s* const extras = OpenModelExtras(aid);
  modelInst_s* const draw = meMakeModel(aid, model, extras, 1);
  glModel_meConstructModel(draw, 1, 1);
  return draw;
}
DETIP_NATIVE(sub_822246D8, glModelMakeFromDbModel);

// glModelMakeCopy(src): a copy of an instance: the same units (referenced again), copies of both standard poses, the
// switch states, and a scene graph instance of its own.
model::modelInst_s* glModelMakeCopy(model::modelInst_s* src) {
  db::dbModel_s* const model = src->model;
  modelInst_s* const draw = static_cast<modelInst_s*>(glMemAlloc(static_cast<uint32_t>(sizeof(modelInst_s))));
  glMemClear1(draw, 0, static_cast<uint32_t>(sizeof(modelInst_s)));
  if (draw != src) {
    std::memcpy(static_cast<void*>(draw), src, sizeof(modelInst_s));
  }
  draw->mtxBufferOverride = 0;
  AddUnitReference(draw->model);
  if (draw->modelExtras != nullptr) {
    AddUnitReference(draw->modelExtras);
  }
  for (int32_t& word : draw->volume) {
    word = -1;
  }
  if (src->pose[0].standard != nullptr) {
    draw->pose[0].standard = anim::animPoseAllocCopy(src->pose[0].standard);
    draw->pose[1].standard = anim::animPoseAllocCopy(src->pose[1].standard);
  } else {
    draw->pose[0].standard = nullptr;
    draw->pose[1].standard = nullptr;
  }
  draw->pose[0].override = nullptr;
  draw->pose[1].override = nullptr;
  draw->visQuery = 0;
  draw->visQueryTimer = 0;
  draw->visQueryNumConsecutiveTestSuccesses = 0;
  if (+draw->switchStateArray != +src->switchStateArray) {
    std::memcpy(draw->switchStateArray, src->switchStateArray, sizeof(draw->switchStateArray));
  }
  scenegraph::scenegraphInstConstructor(&draw->sgInst, ModelScenegraph(model));
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model);
  FillNodeTable(draw, sg);
  draw->sgInst.vsConstBase = ModelScenegraph(model)->vsConstBase;
  return draw;
}
DETIP_NATIVE(sub_82224788, glModelMakeCopy);

// glModelMakeCopyDifferentModel(src, aid): an instance of another model asset to stand in for src. src is not read, so
// the copy starts in the identity pose glModelMake gives it; the pose of the active buffer is made valid, and the copy's
// scene graph instance is made again with no scene graph. Null when the asset does not exist. No caller in the game
// names another model, so this never runs in play.
model::modelInst_s* glModelMakeCopyDifferentModel([[maybe_unused]] const model::modelInst_s* src, const uint8_t* aid) {
  if (asset::assetDbExists(aid) == 0) {
    return nullptr;
  }
  modelInst_s* const draw = glModelMake(aid, 1);
  if (IndexedPose(draw, ActivePoseBuffer()) != nullptr) {
    IndexedPose(draw, ActivePoseBuffer())->valid = 1;
  }
  scenegraph::scenegraphInstConstructor(&draw->sgInst, nullptr);
  return draw;
}
DETIP_NATIVE(sub_82224910, glModelMakeCopyDifferentModel);

// glModelProcessVisibility(model, visibilityFrustum, basisMatrix, cam, camPosition): culls the model's scene graph
// against visibilityFrustum (the main camera's when null), moved into model space by the inverse of basisMatrix, and
// enables the nodes inside it. cam is not read.
void glModelProcessVisibility(model::modelInst_s* model, ml::mlFrustum_s* visibilityFrustum, const ml::mlMtx44* basisMatrix, [[maybe_unused]] uint32_t cam, const ml::mlVec* camPosition) {
  ml::mlMtx44 inverse;
  d3dx::D3DXMatrixInverse(&inverse, nullptr, basisMatrix);
  ml::mlFrustum_s frustum;
  if (visibilityFrustum != nullptr) {
    // The caller's frustum has its plane distances negated for the transform and put back after it.
    NegatePlaneDistances(visibilityFrustum);
    support::supportFrustumTransformFrustum(&frustum, visibilityFrustum, &inverse);
    NegatePlaneDistances(visibilityFrustum);
    NegatePlaneDistances(&frustum);
  } else {
    CameraFrustumInModelSpace(&frustum, cam::camMainGetWorkspace()->clipFrustum, &inverse);
  }
  if (model->model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  if (sg == nullptr) {
    return;
  }
  scenegraph::scenegraphDrawSetBasisMtx(basisMatrix, nullptr);
  scenegraph::scenegraphDrawSetCameraPosition(camPosition);
  if (sg->visRoot == nullptr) {
    return;
  }
  ClearVisibleNodes(&model->sgInst);
  scenegraph::scenegraphInstCullTreeEnable(sg->visRoot, &model->sgInst, SwitchStatesForDraw(model), &frustum);
}
DETIP_NATIVE(sub_82224A30, glModelProcessVisibility);

// glModelEnableShadowCasterNodesCulled(model, lightFrustum, basisMatrix, viewFrustum, camPosition, lightDir): enables the
// model's shadow casting nodes whose shadow reaches viewFrustum (moved by the inverse of basisMatrix, as in
// glModelProcessVisibility). lightFrustum and lightDir go to scenegraphInstEnableShadowCasterNodes as they are.
//
// The original reads the main camera's frustum here and leaves its fourth argument alone. Natively that argument is the
// frustum: the caller is the render thread's shadow job, and the main camera it would read is the game thread's, which
// may be moving on to the next tick's view (or drawing another scene's) at that moment.
void glModelEnableShadowCasterNodesCulled(model::modelInst_s* model, const ml::mlFrustum_s* lightFrustum, const ml::mlMtx44* basisMatrix, const ml::mlFrustum_s* viewFrustum, const ml::mlVec* camPosition, const ml::mlVec* lightDir) {
  ml::mlMtx44 inverse;
  d3dx::D3DXMatrixInverse(&inverse, nullptr, basisMatrix);
  ml::mlFrustum_s frustum;
  CameraFrustumInModelSpace(&frustum, *viewFrustum, &inverse);
  if (model->model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  if (sg == nullptr) {
    return;
  }
  scenegraph::scenegraphDrawSetBasisMtx(basisMatrix, nullptr);
  scenegraph::scenegraphDrawSetCameraPosition(camPosition);
  if (sg->visRoot == nullptr) {
    return;
  }
  ClearVisibleNodes(&model->sgInst);
  scenegraph::scenegraphInstEnableShadowCasterNodes(sg->visRoot, &model->sgInst, SwitchStatesForDraw(model), lightFrustum, lightDir, &frustum);
}
DETIP_NATIVE(sub_82224C98, glModelEnableShadowCasterNodesCulled);

// glModelSetAllVisible(model, basisMatrix, cam, camPosition): marks every node of the model visible that its switch
// states for cam allow, walking the cull tree depth first. A null basis is the identity.
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view) {
  static const ml::mlMtx44 kIdentity = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};  // 0x82BF78D0
  if (model->model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  if (sg == nullptr) {
    return;
  }
  scenegraph::scenegraphDrawSetBasisMtx(mtx != nullptr ? mtx : &kIdentity, nullptr);
  scenegraph::scenegraphDrawSetCameraPosition(view);
  // The switch bytes of camera a, counted on from the first camera's as the guest does (+212 + a * 16); camera 0's are
  // the thread's switch overlay while one is open for the model.
  const uint8_t* const switchState = a == 0 ? SwitchStatesForDraw(model) : &model->switchStateArray[0][0] + static_cast<size_t>(a) * kModelSwitchBytes;
  scenegraph::scenegraphInst_s* const inst = &model->sgInst;
  if (sg->visRoot == nullptr) {
    return;
  }
  ClearVisibleNodes(inst);
  // Siblings still to visit. As the original's stack array, the root sits below the first entry and is what an emptied
  // stack pops; the tree ends at a node of type 0 before that happens.
  scenegraph::ndVisGroup_s* node = sg->visRoot;
  std::vector<scenegraph::ndVisGroup_s*> pending{node};
  do {
    if (node->type == scenegraph::kVisAlways || node->type == scenegraph::kVisAABB) {
      scenegraph::scenegraphInstEnableVisibleNodes(node, inst, switchState);
    }
    scenegraph::ndVisGroup_s* const child = node->child;
    if (child != nullptr) {
      scenegraph::ndVisGroup_s* const sibling = node->sibling;
      if (sibling != nullptr) {
        pending.push_back(sibling);
      }
      node = child;
    } else {
      node = node->sibling;
      if (node == nullptr) {
        node = pending.back();
        if (pending.size() > 1) {
          pending.pop_back();
        }
      }
    }
  } while (node->type != scenegraph::kVisRoot);
}
DETIP_NATIVE(sub_82224E18, glModelSetAllVisible);

// glModelKill(model): queues the model on the dump list (freed a few frames later), destroys its scene graph instance
// and gives back its visibility query.
void glModelKill(model::modelInst_s* model) {
  glModelWorkspace_s* const workspace = glModelGetWorkspace();
  glModelDumpEntry_s* const entry = static_cast<glModelDumpEntry_s*>(ds::dsListInsert(&workspace->dumpList));
  entry->model = model;
  entry->unknown_04 = workspace->counter;
  scenegraph::scenegraphInstDestructor(&model->sgInst);
  if (model->visQuery != 0) {
    render::WaitIdle();
    render::ReleaseQuery(model->visQuery);
    model->visQueryTimer = 0;
    model->visQuery = model::kVisQueryReleased;
    model->visQueryNumConsecutiveTestSuccesses = 0;
  }
}
DETIP_NATIVE(sub_82224F30, glModelKill);

// meModelDestruct(model): frees the poses, destroys the scene graph instance and closes the model's units.
void meModelDestruct(model::modelInst_s* model) {
  if (model->pose[0].standard != nullptr) {
    glMemFree(model->pose[0].standard);
    model->pose[0].standard = nullptr;
    glMemFree(model->pose[1].standard);
    model->pose[1].standard = nullptr;
  }
  scenegraph::scenegraphInstDestructor(&model->sgInst);
  if (model->modelExtras != nullptr) {
    asset::assetManCloseData(model->modelExtras);
  }
  if (model->model != nullptr) {
    asset::assetManCloseData(model->model);
  }
  model->modelExtras = nullptr;
  model->model = nullptr;
}
DETIP_NATIVE(sub_82224FC0, meModelDestruct);

// glModelDrawPYR(model, pos, rot, scale, pass, globalState): draws at pos, rotated by pitch, yaw and roll, scaled evenly
// (a scale of exactly 1 is skipped; a NaN is applied). globalState is not passed on.
void glModelDrawPYR(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, float alpha, uint32_t pass, [[maybe_unused]] uint32_t a) {
  ml::mlMtxStackReset();
  if (pos != nullptr) {
    ml::mlMtxStackTranslate(pos->x, pos->y, pos->z);
  }
  if (rot != nullptr) {
    MatStackRotatePYR(rot->p, rot->y, rot->r);
  }
  if (!(alpha == 1.0f)) {
    ml::mlMtxStackScale(alpha, alpha, alpha);
  }
  glModelDrawWithInvBasisMtx(model, MatStackTop(), nullptr, pass, nullptr);
}
DETIP_NATIVE(sub_82225058, glModelDrawPYR);

// glModelDrawPYRScaleVec(model, pos, rot, scale, pass, view): as glModelDrawPYR with a scale per axis (none when scale is
// null), and the view passed on.
void glModelDrawPYRScaleVec(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* scale, uint32_t pass, const scene::sceneObjDrawView_s* view) {
  ml::mlMtxStackReset();
  if (pos != nullptr) {
    ml::mlMtxStackTranslate(pos->x, pos->y, pos->z);
  }
  if (rot != nullptr) {
    MatStackRotatePYR(rot->p, rot->y, rot->r);
  }
  if (scale != nullptr) {
    ml::mlMtxStackScale(scale->x, scale->y, scale->z);
  }
  glModelDrawWithInvBasisMtx(model, MatStackTop(), nullptr, pass, view);
}
DETIP_NATIVE(sub_82225140, glModelDrawPYRScaleVec);

// glModelDrawWithInvBasisMtx(model, basis, invBasis, pass, view): draws the model's scene graph with the given basis. A
// translucent solid colour model draws in the passes its dithering allows (with the device's alpha to mask set up for
// it); any other model only when its scene graph's root runs in the pass. The joint matrices come from the pose of the
// view's buffer, or from glModelGetPose without one.
void glModelDrawWithInvBasisMtx(model::modelInst_s* model, const ml::mlMtx44* basis, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view) {
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  if (sg == nullptr) {
    return;
  }
  if (model->solidColourEnabled != 0 && (model->solidColour & 0xFFu) < 255) {
    if (model->useOpaqueDithering != 0) {
      render::renderDeviceEnableAlphaToMask(tTargetDevice, kDitherAlphaToMaskOffsets);
      if ((pass & 1) != 0) {
        const uint32_t colour = model->solidColour;
        model->sgInst.solidColour = (colour & 0xFFFFFF00u) | kDitherAlpha;
      }
    } else {
      if ((pass & 1) != 0 && (pass & 2) == 0) {
        return;
      }
      if ((pass & 2) != 0) {
        pass |= 1;
      }
    }
  } else {
    const scenegraph::ndGroup_s* const root = sg->sgRoot;
    if (root == nullptr || (root->passMask & pass) == 0) {
      return;
    }
  }
  anim::animPose_s* const pose = view != nullptr ? glModelGetPoseOfView(model, view) : glModelGetPose(model);
  model->sgInst.posePtr = pose != nullptr && pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
  scenegraph::scenegraphDrawSetBasisMtx(basis, invBasis);
  scenegraph::scenegraphDrawRender(sg, &model->sgInst, pass, tTargetDevice, view);
}
DETIP_NATIVE(sub_82225218, glModelDrawWithInvBasisMtx);

// glModelDrawBegin(pass): scenegraphDrawBegin on the calling thread's device.
void glModelDrawBegin(uint32_t pass) {
  scenegraph::scenegraphDrawBegin(pass, tTargetDevice);
}
DETIP_NATIVE(sub_82225400, glModelDrawBegin);

// glModelDrawEnd(): scenegraphDrawEnd on the calling thread's device.
void glModelDrawEnd() {
  scenegraph::scenegraphDrawEnd(tTargetDevice);
}
DETIP_NATIVE(sub_82225450, glModelDrawEnd);

// glModelDrawOrtho(model, xy, rot, scale, pass): draws through the orthographic camera at xy (0..1 across the output
// viewport), scaled with the viewport height (720 lines is 1) and flipped in y. Afterwards the main camera, if the draw
// left it orthographic, is made perspective again and updated.
void glModelDrawOrtho(model::modelInst_s* model, const ml::mlVec2* xy, const ml::mlRot_s* rot, float scale, uint32_t pass) {
  cam::meOrthoCameraEnable(tTargetDevice);
  ml::mlMtxStackReset();
  MatStackTranslateOrtho(xy);
  if (rot != nullptr) {
    MatStackRotatePYR(rot->p, rot->y, rot->r);
  }
  cam::meUpdateOutputViewport();
  const int32_t height = cam::camMainGetWorkspace()->outputViewport.h;
  const float size = static_cast<float>(height) * kOrthoScalePerLine * scale;
  ml::mlMtxStackScale(size, -size, size);
  glModelDrawWithInvBasisMtx(model, MatStackTop(), nullptr, pass, nullptr);
  cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  if (camera->isOrthoCamera != 0) {
    camera->isOrthoCamera = 0;
    camera->outputViewportIsDirty = 1;
    camera->viewIsDirty = 1;
    camera->projIsDirty = 1;
    cam::camMainUpdate(tTargetDevice);
  }
}
DETIP_NATIVE(sub_82225490, glModelDrawOrtho);

// glModelCalcOrthoMtxWithOffsetFromOrigin(xy, offset, rotation, scale): the matrix glModelDrawOrtho would draw with, plus
// an offset before the rotation and an even scale (flipped in y). Returns the calling thread's matrix stack top.
const ml::mlMtx44* glModelCalcOrthoMtxWithOffsetFromOrigin(const ml::mlVec2* offsetCorrection, const ml::mlVec* offset, const ml::mlVec* rotation, float scale) {
  ml::mlMtxStackReset();
  MatStackTranslateOrtho(offsetCorrection);
  if (offset != nullptr) {
    ml::mlMtxStackTranslate(offset->x, offset->y, offset->z);
  }
  if (rotation != nullptr) {
    MatStackRotatePYR(rotation->x, rotation->y, rotation->z);
  }
  ml::mlMtxStackScale(scale, -scale, scale);
  return MatStackTop();
}
DETIP_NATIVE(sub_82225658, glModelCalcOrthoMtxWithOffsetFromOrigin);

// meMakePose(model, createMtxBuffer): both standard poses for the model's joints. A scene graph with extended joints
// makes them with animPoseAllocExtended (its joints first, its extended joints second, as the original passes them);
// otherwise each is a glMemAlloc block of a pose header and, with createMtxBuffer, a matrix per joint.
void meMakePose(model::modelInst_s* model, int32_t createMtxBuffer) {
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  model->pose[0].standard = nullptr;
  model->pose[1].standard = nullptr;
  if (sg == nullptr) {
    return;
  }
  if (sg->numExtendedJoints != 0) {
    model->pose[0].standard = anim::animPoseAllocExtended(static_cast<uint32_t>(sg->numJoints), static_cast<uint32_t>(sg->numExtendedJoints), createMtxBuffer);
    model->pose[1].standard = anim::animPoseAllocExtended(static_cast<uint32_t>(sg->numJoints), static_cast<uint32_t>(sg->numExtendedJoints), createMtxBuffer);
    return;
  }
  if (sg->numJoints == 0) {
    return;
  }
  const uint32_t noMtxBuffer = createMtxBuffer == 0 ? 1 : 0;
  for (model::glModelPose_s& buffer : model->pose) {
    const uint32_t joints = static_cast<uint32_t>(sg->numJoints);
    const uint32_t matrices = createMtxBuffer != 0 ? joints * static_cast<uint32_t>(sizeof(ml::mlMtx44)) : 0;
    anim::animPose_s* const pose = static_cast<anim::animPose_s*>(glMemAlloc(matrices + static_cast<uint32_t>(sizeof(anim::animPose_s))));
    pose->numExtendedJoints = static_cast<uint16_t>(joints);
    pose->numJoints = static_cast<uint16_t>(joints);
    pose->noMtxBuffer = noMtxBuffer;
    anim::animPoseReset(pose);
    buffer.standard = pose;
  }
}
DETIP_NATIVE(sub_82225790, meMakePose);

// glModelGetPose(model): the pose of the active scene's buffer, its override when set.
anim::animPose_s* glModelGetPose(model::modelInst_s* model) {
  return IndexedPose(model, ActivePoseBuffer());
}
DETIP_NATIVE(sub_82225890, glModelGetPose);

anim::animPose_s* glModelGetPoseOfView(model::modelInst_s* model, const scene::sceneObjDrawView_s* view) {
  return IndexedPose(model, scene::sceneObjDrawViewGetPoseBuffer(view));
}

namespace {

// A vertex path unit of a model, when it has one tagged 1.01.
const db::dbVertexPath_s* TaggedVertexPath(const db::dbModel_s* model) {
  const db::dbVertexPath_s* const unit = static_cast<const db::dbVertexPath_s*>(db::meGetUnit(model, db::kUnitTypeVertexPath));
  if (unit == nullptr) {
    return nullptr;
  }
  // The original compares with the float at 0x821614DC, 1.01.
  return unit->versionId == db::kVertexPathVersion ? unit : nullptr;
}

}  // namespace

// glModelGetDbVertexPath(model): the model's vertex path unit (type 21, tagged 1.01), from its extras first, or null.
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model) {
  if (model->modelExtras != nullptr) {
    if (const db::dbVertexPath_s* const unit = TaggedVertexPath(model->modelExtras)) {
      return unit;
    }
  }
  return TaggedVertexPath(model->model);
}
DETIP_NATIVE(sub_822258E8, glModelGetDbVertexPath);

// glModelSetSwitchState(model, switchId, switchState): sets the two bits of a switch for camera 0, in the thread's
// switch overlay while one is open for the model (native only; the guest always wrote the model).
void glModelSetSwitchState(model::modelInst_s* model, uint32_t switchId, uint32_t switchState) {
  const uint32_t bitIndex = (switchId << 1) & 0x1FE;
  const uint32_t shift = bitIndex & 7;
  uint8_t* const bytes = t_switchOverlay.model == model ? t_switchOverlay.bytes : model->switchStateArray[0];
  uint8_t& bits = bytes[bitIndex >> 3];
  bits = static_cast<uint8_t>((bits & ~(3u << shift)) | ((switchState & 0xFF) << shift));
}
DETIP_NATIVE(sub_82225960, glModelSetSwitchState);

void glModelSwitchOverlayBegin(const model::modelInst_s* model) {
  t_switchOverlay.model = model;
  std::memcpy(t_switchOverlay.bytes, model->switchStateArray[0], kModelSwitchBytes);
}

void glModelSwitchOverlayEnd() {
  t_switchOverlay.model = nullptr;
}

// glModelGetNumberOfJoints(model): the joints of the model's scene graph, 0 without one.
int32_t glModelGetNumberOfJoints(model::modelInst_s* model) {
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  return sg != nullptr ? sg->numJoints : 0;
}
DETIP_NATIVE(sub_822259B0, glModelGetNumberOfJoints);

// meMakeModel(aid, model, modelExtras, createMtxBuffer): a new cleared instance of model, all switches off, no solid
// colour (white), no texture blend. Null when model is null (the block is then not freed, as in the original).
model::modelInst_s* meMakeModel(const uint8_t* aid, db::dbModel_s* model, db::dbModel_s* modelExtras, int32_t createMtxBuffer) {
  modelInst_s* const draw = static_cast<modelInst_s*>(glMemAlloc(static_cast<uint32_t>(sizeof(modelInst_s))));
  glMemClear1(draw, 0, static_cast<uint32_t>(sizeof(modelInst_s)));
  draw->modelExtras = modelExtras;
  draw->model = model;
  draw->lightObj = nullptr;
  draw->noMtxBuffer = createMtxBuffer == 0 ? 1 : 0;
  if (draw->modelAid != aid) {
    std::memcpy(draw->modelAid, aid, sizeof(draw->modelAid));
  }
  if (draw->model == nullptr) {
    return nullptr;
  }
  glMemClear1(draw->switchStateArray, 0, kModelSwitchBytes);
  glMemClear1(draw->switchHitsStateArray, 0, kModelSwitchBytes);
  for (int32_t& word : draw->volume) {
    word = -1;
  }
  draw->disableJointWeighting = 0;
  draw->solidColourEnabled = 0;
  draw->useOpaqueDithering = 0;
  draw->visQuery = 0;
  draw->visQueryTimer = 0;
  draw->textureBlend = {};
  draw->solidColour = kDefaultSolidColour;
  return draw;
}
DETIP_NATIVE(sub_82225AA0, meMakeModel);

// glModel_meConstructModel(model, createPose, makeLights): the poses (when asked), cleared overrides and the scene graph
// instance with its node table. makeLights is not read in retail.
void glModel_meConstructModel(model::modelInst_s* model, int32_t createPose, [[maybe_unused]] int32_t makeLights) {
  if (createPose != 0) {
    meMakePose(model, model->noMtxBuffer == 0 ? 1 : 0);
  } else {
    model->pose[0].standard = nullptr;
    model->pose[1].standard = nullptr;
  }
  const db::dbModel_s* const unit = model->model;
  model->pose[0].override = nullptr;
  model->pose[1].override = nullptr;
  model->volumeLightListSize = 0;
  model->isPoseDirty = 0;
  model->mtxBufferOverride = 0;
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(unit);
  if (sg == nullptr || sg->visArraySize == 0) {
    scenegraph::scenegraphInstConstructor(&model->sgInst, nullptr);
    return;
  }
  scenegraph::scenegraphInstConstructor(&model->sgInst, sg);
  FillNodeTable(model, sg);
  model->sgInst.vsConstBase = sg->vsConstBase;
}
DETIP_NATIVE(sub_82225BE0, glModel_meConstructModel);

namespace {

// The scene's point light of ref, or null: the search the original inlines before every field it sets, as
// sceneLightSetPointLightPosition does.
light::lightMainPointLight_s* FindScenePointLight(const scene::sceneLightWorkspace_s* lightWorkspace, int32_t ref) {
  if (lightWorkspace == nullptr) {
    return nullptr;
  }
  const ds::dsList_s* const list = lightWorkspace->pointLights;
  if (list == nullptr) {
    return nullptr;
  }
  for (uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
    light::lightMainPointLight_s* const light = reinterpret_cast<light::lightMainPointLight_s*>(block);
    if (light->ref == ref) {
      return light;
    }
  }
  return nullptr;
}

// An entry of the point lights' texture table, null when index is outside it.
db::dbTexture_s* PointLightTexture(const glModelPointLights_s* lights, int32_t index) {
  if (index < 0 || index >= static_cast<int32_t>(lights->textures.numTextures)) {
    return nullptr;
  }
  return lights->textures.textureHeaders[index];
}

}  // namespace

// glModelInsertPointLightsIntoScene(model, scene): once per model, a scene point light for each point light of its
// model unit, set up field by field from it (each field after its own search for the light, as the original), its
// reference kept in the model. The count goes to volumeLightListSize first; mtxBufferOverride becomes 1 when the lights
// are in. A model with no unit or no lights gets a count of 0.
void glModelInsertPointLightsIntoScene(model::modelInst_s* model, app::appScene_s* scene) {
  if (model->volumeLightListSize > 0) {
    return;
  }
  const db::dbModel_s* const unit = model->model;
  const glModelPointLights_s* const lights = unit != nullptr ? db::dbModelGetPointLights(unit) : nullptr;
  if (lights == nullptr) {
    model->volumeLightListSize = 0;
    return;
  }
  scene::sceneLightWorkspace_s* const workspace = &scene->light;
  model->volumeLightListSize = lights->numLights;
  for (int32_t i = 0; i < lights->numLights; ++i) {
    const int32_t ref = scene::sceneLightInsertPointLight(workspace);
    const glModelPointLight_s& source = lights->lights[i];
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->type = source.type;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->fov = source.fov;
    }
    scene::sceneLightSetPointLightPosition(workspace, ref, &source.position);
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->dir = source.direction;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->up = source.up;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->col = ml::mlVec4{source.colour[0], source.colour[1], source.colour[2], source.colour[3]};
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->radius = source.radius;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->attenuationDistance = source.attenuationDistance;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->jointIndex = source.joint;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->drawModel = model;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->colourTexture = PointLightTexture(lights, source.colourTexture);
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->noiseTexture = PointLightTexture(lights, source.noiseTexture);
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->animationDurationSecs = source.animationDurationSecs;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->animationTimestepSecs = source.animationTimestepSecs;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->keyframedIntensity = source.keyframedIntensity;
    }
    if (light::lightMainPointLight_s* const light = FindScenePointLight(workspace, ref)) {
      light->isMain = source.isMain;
    }
    // The guest does not bound this by the eight references a model keeps (a ninth would land on volumeLightListSize);
    // natively the references past eight are not kept.
    if (static_cast<uint32_t>(i) < kModelLightRefCount) {
      model->volumeLightList[i] = ref;
    }
  }
  model->mtxBufferOverride = 1;
}
DETIP_NATIVE(sub_82225CA0, glModelInsertPointLightsIntoScene);

// glModelGetDoesColourDisplacementNameExist(model, name): 1 when the model has a colour displacement of that name
// (ignoring case), else 0.
int32_t glModelGetDoesColourDisplacementNameExist(model::modelInst_s* model, const char* name) {
  const int32_t count = model->sgInst.colourDisplacementTableSize;
  const scenegraph::scenegraphInstColourDisplacement_s* entry = model->sgInst.colourDisplacementTable;
  for (int32_t index = 0; index < count; ++index, ++entry) {
    if (glStringCompareI(name, entry->name) == 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_822262B0, glModelGetDoesColourDisplacementNameExist);

namespace {

// A colour displacement blend clamped to 0..1: below 0 (or NaN) is 0, from 1 on is 1 (fsel, so a NaN never reaches 1).
float ClampBlend(float blend) {
  return std::min(std::max(0.0f, blend), 1.0f);
}

}  // namespace

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend): every colour displacement off, target at
// blend and origin at 1 - blend (blend clamped to 0..1; an index past the table is skipped).
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend) {
  const float clamped = ClampBlend(blend);
  scenegraph::scenegraphInst_s& inst = model->sgInst;
  for (int32_t index = 0; index < inst.colourDisplacementTableSize; ++index) {
    inst.colourDisplacementTable[index].blend = 0.0f;
  }
  const int32_t targetIndex = static_cast<int32_t>(target & 0xFF);
  if (targetIndex < inst.colourDisplacementTableSize) {
    inst.colourDisplacementTable[targetIndex].blend = clamped;
  }
  const int32_t originIndex = static_cast<int32_t>(origin & 0xFF);
  if (originIndex < inst.colourDisplacementTableSize) {
    inst.colourDisplacementTable[originIndex].blend = 1.0f - clamped;
  }
}
DETIP_NATIVE(sub_82226320, glModelSetColourDisplacementInBaseTargetFormat);

// glModelSetColourDisplacementBlendByName(model, name, blend): sets the blend (clamped to 0..1) of the colour
// displacement of that name. The original returns 1 when found, else 0; no native caller reads it.
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend) {
  const float clamped = ClampBlend(blend);
  const int32_t count = model->sgInst.colourDisplacementTableSize;
  scenegraph::scenegraphInstColourDisplacement_s* const table = model->sgInst.colourDisplacementTable;
  for (int32_t index = 0; index < count; ++index) {
    if (glStringCompareI(name, table[index].name) == 0) {
      table[index].blend = clamped;
      return;
    }
  }
}
DETIP_NATIVE(sub_822263D0, glModelSetColourDisplacementBlendByName);

// glModelReleaseTextureOverides(model): every texture mapping that holds another texture than its own closes that
// texture's unit (when it has one) and is cleared.
void glModelReleaseTextureOverides(model::modelInst_s* model) {
  const uint32_t count = static_cast<uint32_t>(model->sgInst.textureTableSize);
  for (uint32_t index = 0; index < count; ++index) {
    scenegraph::scenegraphInstTextureTable_s& mapping = model->sgInst.textureTable[index];
    db::dbTexture_s* const texture = mapping.currentTexture;
    if (texture == mapping.originalTexture.get()) {
      continue;
    }
    if (asset::meFindUnitByData(texture) != nullptr) {
      asset::assetManCloseData(texture);
    }
    mapping.currentTexture = nullptr;
  }
}
DETIP_NATIVE(sub_82226478, glModelReleaseTextureOverides);

// glModelCalculateFurLOD(model, pos, eye, camera, viewport, distance, aspect, fov): a model whose cull tree has no root
// child or one of type 1 gets its fur level of detail worked out by scenegraphDrawCalculateFurLOD (the arguments after
// the model handed on untouched, as the original leaves them in their registers); any other has the calling thread's
// draw workspace set to 16 shells, fur on.
void glModelCalculateFurLOD(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlVec* eye, const void* camera, const void* viewport, float distance, float aspect, float fov) {
  if (model->model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  if (sg == nullptr) {
    return;
  }
  const scenegraph::ndVisGroup_s* const tree = sg->visRoot;
  const scenegraph::ndVisGroup_s* const root = tree != nullptr ? tree->child.get() : nullptr;
  if (root == nullptr || root->type == scenegraph::kVisAlways) {
    scenegraph::scenegraphDrawCalculateFurLOD(sg, pos, eye, camera, viewport, distance, aspect, fov);
    return;
  }
  scenegraph::scenegraphDrawGetWorkspace()->furLayerJump = kNoFurLayerJump;
  scenegraph::scenegraphDrawGetWorkspace()->isFurEnabled = 1;
}
DETIP_NATIVE(sub_82226500, glModelCalculateFurLOD);

namespace {

// What glModel_Serialise streams in place of the model (the original's frame +96): the model's settings, from which a
// read rebuilds it. 232 bytes.
struct glModelSerialise_s {
  uint8_t modelAid[8];             // +0x00
  uint32_t createPose;             // +0x08 the model has a pose
  int32_t masks[40];               // +0x0C modelInst_s::volume
  uint32_t disableJointWeighting;  // +0x0AC
  uint8_t switchStateArray[16];    // +0x0B0
  uint8_t switchHitsStateArray[16];  // +0x0C0
  ml::mlQuat textureBlend;         // +0x0D0
  uint32_t mtxBufferOverride;      // +0x0E0 modelInst_s::noMtxBuffer
  uint32_t makeLights;             // +0x0E4 the same as createPose
};
static_assert(sizeof(glModelSerialise_s) == 232);

constexpr uint32_t kTypeIdGlModelSerialise = 18;
constexpr uint32_t kTypeIdBlock = 19;
constexpr uint32_t kTypeIdScenegraphInst = 8006;

// A nested block (an asset id or a float quartet): Begin, its size and _Serialise, End (its result not checked). A
// failed Begin clears it on a read stream and fails the stream.
template <typename T>
void SerialiseBlock(serialise::serialiseStream_s* stream, T* member, const char* name, int32_t (*serialiseFunc)(serialise::serialiseStream_s*, T*), uint32_t size) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, kTypeIdBlock, 0) == 0) {
    serialise::serialiseStreamRW_Failed(stream, member, size);
    return;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, size);
  serialiseFunc(stream, member);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The settings of a model streamed (glModelSerialise): Begin, each field, End (its result not checked). A failed Begin
// clears them all on a read stream and fails the stream.
void SerialiseSettings(serialise::serialiseStream_s* stream, glModelSerialise_s* settings) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, settings, "glModelSerialise", kTypeIdGlModelSerialise, 0) == 0) {
    serialiseStreamRW_Failed(stream, settings, static_cast<uint32_t>(sizeof(glModelSerialise_s)));
    return;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(glModelSerialise_s)));
  SerialiseBlock<uint8_t>(stream, settings->modelAid, "modelAid", audio::assetId_Serialise, static_cast<uint32_t>(sizeof(settings->modelAid)));
  RWBool(stream, &settings->createPose, "createPose");
  RWBlockArray(stream, settings->masks, 40, "masks");
  RWBool(stream, &settings->disableJointWeighting, "disableJointWeighting");
  RWBlock(stream, settings->switchStateArray, 16, "switchStateArray");
  RWBlock(stream, settings->switchHitsStateArray, 16, "switchHitsStateArray");
  SerialiseBlock<ml::mlQuat>(stream, &settings->textureBlend, "textureBlend", ml::mlQuat_Serialise, static_cast<uint32_t>(sizeof(ml::mlQuat)));
  RWBool(stream, &settings->mtxBufferOverride, "mtxBufferOverride");
  RWBool(stream, &settings->makeLights, "makeLights");
  serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// glModel_Serialise(stream, model): a model through its settings (asset id, pose and lights flags, masks, joint
// weighting, switch states, texture blend, matrix buffer flag), then its units and its scene graph instance. A write
// fills the settings from the model; a read of another asset destructs the model and builds it again from the asset
// (its extras too, when the database has them) before the settings go back in. Always 1.
int32_t glModel_Serialise(serialise::serialiseStream_s* stream, model::modelInst_s* model) {
  glModelSerialise_s settings{};
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(modelInst_s)));
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamWrite || type == serialise::kStreamWriteStub) {
    std::memcpy(settings.modelAid, model->modelAid, sizeof(settings.modelAid));
    const uint32_t hasPose = model->pose[0].standard != nullptr ? 1u : 0u;
    settings.createPose = hasPose;
    settings.makeLights = hasPose;
    std::memcpy(settings.masks, model->volume, sizeof(settings.masks));
    settings.disableJointWeighting = static_cast<uint32_t>(model->disableJointWeighting);
    std::memcpy(settings.switchStateArray, model->switchStateArray, 16);
    std::memcpy(settings.switchHitsStateArray, model->switchHitsStateArray, 16);
    settings.textureBlend = model->textureBlend;
    settings.mtxBufferOverride = static_cast<uint32_t>(model->noMtxBuffer);
  }
  SerialiseSettings(stream, &settings);

  uint8_t extrasAid[8];
  if (stream->streamType == serialise::kStreamRead) {
    if (asset::LoadAid(settings.modelAid) != asset::LoadAid(model->modelAid)) {
      meModelDestruct(model);
      std::memcpy(model->modelAid, settings.modelAid, sizeof(model->modelAid));
      db::dbModel_s* const unit = static_cast<db::dbModel_s*>(asset::assetManOpen_821D1CD0(model->modelAid));
      ExtrasAssetId(model->modelAid, extrasAid);
      model->model = unit;
      if (asset::assetDbExists(extrasAid) != 0) {
        model->modelExtras = static_cast<db::dbModel_s*>(asset::assetManOpen_821D1CD0(extrasAid));
      }
      glModel_meConstructModel(model, static_cast<int32_t>(settings.createPose), static_cast<int32_t>(settings.makeLights));
    }
    std::memcpy(model->volume, settings.masks, sizeof(settings.masks));
    model->disableJointWeighting = static_cast<int32_t>(settings.disableJointWeighting);
    std::memcpy(model->switchStateArray, settings.switchStateArray, 16);
    std::memcpy(model->switchHitsStateArray, settings.switchHitsStateArray, 16);
    model->textureBlend = settings.textureBlend;
    model->noMtxBuffer = static_cast<int32_t>(settings.mtxBufferOverride);
  }

  if (db::dbModel_s* const unit = model->model) {
    asset::assetManAsset_Serialise(stream, unit, model->modelAid);
  }
  if (db::dbModel_s* const extras = model->modelExtras) {
    ExtrasAssetId(model->modelAid, extrasAid);
    asset::assetManAsset_Serialise(stream, extras, extrasAid);
  }
  serialise::RWStructure(stream, &model->sgInst, "sgInst", kTypeIdScenegraphInst, 1, scenegraph::scenegraphInst_Serialise);
  return 1;
}
DETIP_NATIVE(sub_822265B8, glModel_Serialise);

// glModelSetDoubleBufferedPoseDirty(model): copies the standard pose of the active buffer over the other one (its
// header and as many matrices as the destination's first count says).
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model) {
  const uint32_t index = ActivePoseBuffer();
  anim::animPose_s* const source = model->pose[index].standard;
  anim::animPose_s* const dest = model->pose[index == 0 ? 1u : 0u].standard;
  const uint32_t size = (static_cast<uint32_t>(dest->numExtendedJoints) << 6) + static_cast<uint32_t>(sizeof(anim::animPose_s));
  if (size == 0 || dest == source) {
    return;
  }
  std::memcpy(dest, source, size);
}
DETIP_NATIVE(sub_82226C98, glModelSetDoubleBufferedPoseDirty);

// The fields other modules read and write inline (native only).
const uint8_t* glModelGetAid(const model::modelInst_s* model) {
  return model->modelAid;
}

const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model) {
  return model->model;
}

anim::animPose_s* glModelGetPoseStandard(model::modelInst_s* model, uint32_t buffer) {
  return model->pose[buffer].standard;
}

anim::animPose_s* glModelGetPoseOverride(model::modelInst_s* model, uint32_t buffer) {
  return model->pose[buffer].override;
}

void glModelSetPoseOverride(model::modelInst_s* model, uint32_t buffer, anim::animPose_s* pose) {
  model->pose[buffer].override = pose;
}

uint32_t* glModelGetMaskWords(model::modelInst_s* model) {
  return reinterpret_cast<uint32_t*>(model->volume);
}

uint32_t* glModelGetSolidColourEnabled(model::modelInst_s* model) {
  return reinterpret_cast<uint32_t*>(&model->solidColourEnabled);
}

uint32_t* glModelGetSolidColour(model::modelInst_s* model) {
  return &model->solidColour;
}

uint32_t* glModelGetUseOpaqueDithering(model::modelInst_s* model) {
  return reinterpret_cast<uint32_t*>(&model->useOpaqueDithering);
}

uint8_t* glModelGetSwitchStates(model::modelInst_s* model) {
  return model->switchStateArray[0];
}

const int32_t* glModelGetLightIds(const model::modelInst_s* model) {
  return model->volumeLightList;
}

int32_t glModelGetLightCount(const model::modelInst_s* model) {
  return model->volumeLightListSize;
}

uint32_t glModelGetLightsUsed(const model::modelInst_s* model) {
  return static_cast<uint32_t>(model->mtxBufferOverride);
}

uint32_t* glModelGetLightsInScene(model::modelInst_s* model) {
  return reinterpret_cast<uint32_t*>(&model->mtxBufferOverride);
}

uint32_t* glModelGetDoubleBufferedPoseDirty(model::modelInst_s* model) {
  return reinterpret_cast<uint32_t*>(&model->isPoseDirty);
}

scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model) {
  return &model->sgInst;
}

// Whether the model's scene graph is there with joints, as animCtrlBuild reads it inline.
int32_t glModelHasSkinnedScenegraph(const model::modelInst_s* model) {
  const scenegraph::dbScenegraph_s* const sg = ModelScenegraph(model->model);
  return sg != nullptr && sg->numJoints != 0 ? 1 : 0;
}

uint32_t glModelInstSize() {
  return static_cast<uint32_t>(sizeof(modelInst_s));
}

Ptr<ds::dsList_s>* glModelGetDumpList() {
  return &glModelGetWorkspace()->dumpList;
}

Ptr<ds::dsList_s>* glModelDumpGetList() {
  return &glModelGetWorkspace()->dumpList;
}

uint32_t* glModelDumpGetWord04() {
  return &glModelGetWorkspace()->counter;
}

// Fields other modules read inline (native only): the surfaces a volume of the model stands for (its masks at +32, by
// switch; -1 reads the word before them, the second pose's override, which no model has), and its draw nodes (+328).
uint32_t glModelGetSwitchSurfaces(const model::modelInst_s* model, int32_t index) {
  if (index < 0) {
    return model->pose[1].override != nullptr ? 0xFFFFFFFFu : 0u;
  }
  return static_cast<uint32_t>(model->volume[index]);
}

int32_t glModelGetUnitCount(const model::modelInst_s* model) {
  return model->sgInst.nodeCount;
}

}  // namespace detip::native::gl

namespace detip::native::model {

// The bits an exploding model breaks into: its scene graph instance's bit params (sgInst.bitParamsSize, +0x264).
uint32_t modelInstGetExplodePieceCount(const modelInst_s* model) {
  return static_cast<uint32_t>(model->sgInst.bitParamsSize);
}

}  // namespace detip::native::model
