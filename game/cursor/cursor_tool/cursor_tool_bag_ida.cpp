// cursor_tool_bag_ida, native: the camera tool's init and kill. Retail 0x822E7DF0 and 0x822E82C0, still generated code
// in stage 1 game/cursor/cursor_tool/cursor_tool_bag.cpp, so converted straight from the IDB.
//
// On the box that owns the cursor the init widens the view camera's limits for the shot (outside a sub garden), hides
// the marker, holds the ui game's sets, opens the reticule, drops the cursor's target and takes the basic controls;
// the kill puts each back. Both inline cursorMarkerHide (hide and show), which is called here instead.

#include "game/cursor/cursor_tool/cursor_tool_bag_ida.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_pincam_types.h"
#include "game/render/render_photo.h"
#include "game/support/support_pinata_shop.h"

namespace detip::native::cursor {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The shot's limits: the least distance (0x82161204) and the most height (0x82161D18) of the view camera while the
// camera tool is open outside a sub garden.
constexpr float kShotDistanceMin = std::bit_cast<float>(0xC2AA0000u);  // -85
constexpr float kShotHeightMax = std::bit_cast<float>(0x43660000u);    // 230

// The reticule scene, and the controls type kept when the cursor has no controls.
constexpr uint32_t kReticuleSceneId = 25;
constexpr uint32_t kNoControlsType = 4;

// The ui game's can do counts the camera holds: the camera open (44), the reticule (48) and every hold (244).
constexpr uint32_t kCanDoCamera = 44;
constexpr uint32_t kCanDoReticule = 48;
constexpr uint32_t kCanDoAny = 244;

// The target's talking mode, whose hold on the cursor the init lets go.
constexpr int32_t kTargetModeTalk = 3;

// The camera a cursor's view uses: its own, or for a couch cursor that of the cursor it partners.
cursorCamera_s* ViewCamera(cursorInst_s* cursor) {
  return cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
}

// The view camera's least distance kept while the camera tool is open (its first word at +0x5C, which
// cursorCamera_s leaves unnamed). The most height is kept in heightSaved.
float SavedDistanceMin(const cursorCamera_s* camera) {
  float value;
  std::memcpy(&value, camera->unknown_5C, sizeof(value));
  return value;
}

void SetSavedDistanceMin(cursorCamera_s* camera, float value) {
  std::memcpy(camera->unknown_5C, &value, sizeof(value));
}

// The pincam body of the cursor's own camera avatar.
entity::entityBodyPincamInst_s* CameraBody(const cursorInst_s* cursor) {
  return entity::EntityPincamBodyOf(actor::ActorOf(cursor->camera->avatar.get())->body);
}

// Whether the counts of a scene's set are kept: outside a sub garden the first set, inside one only while the set in
// use is the first.
bool CanDoKept(int32_t sub) {
  return sub == 0 || ui::uiGameCanDoGetCurrentSet() == 1;
}

// A can do count of a scene's set raised with the set's hold count, and lowered (each only while above 0).
void RaiseCanDo(app::appScene_s* scene, uint32_t offset) {
  const int32_t sub = support::supportSceneIsThisASubGardenScene(scene);
  if (CanDoKept(sub)) {
    *ui::uiGameCanDoGetCount(sub, offset) += 1;
    *ui::uiGameCanDoGetCount(sub, kCanDoAny) += 1;
  }
}

void LowerCanDo(app::appScene_s* scene, uint32_t offset) {
  const int32_t sub = support::supportSceneIsThisASubGardenScene(scene);
  if (!CanDoKept(sub)) {
    return;
  }
  for (const uint32_t which : {offset, kCanDoAny}) {
    int32_t* count = ui::uiGameCanDoGetCount(sub, which);
    if (*count > 0) {
      *count -= 1;
    }
  }
}

// The ui scene of a handle played back out of its transition, when it is there, and the handle cleared.
void CloseScene(ui::uiXuiSystem_s* system, uint32_t* handle) {
  if (*handle == kNoHandle) {
    return;
  }
  ui::uiXuiObject_s* scene = ui::uiXuiSystemGetObj(system, *handle);
  if (scene != nullptr) {
    ui::XuiSceneInterruptTransitions(scene);
    ui::XuiScenePlayBackFromTransition(scene);
  }
  *handle = kNoHandle;
}

}  // namespace

// cursorToolCameraInit(tool, classParams, instParams, data): the camera's token (the marker's active one) and its
// capture size (the back buffer's, the photo a quarter of it). On the owning box: outside a sub garden the view
// camera's least distance and most height kept and widened for the shot, the marker hidden, the reticule's hold taken
// and the reticule opened, the cursor's target dropped (letting go of a talking target's hold) and its candidates
// cleared, the camera avatar's line of sight cleared, the controls type kept and the basic controls taken, the
// candidates and subjects lists made, the zoom last seen taken from the view camera and the camera's hold taken. Then
// the state, saving, content and photo fields cleared, the field of view and clip distances set (the far one no farther
// than the main camera's), the cue names, stats and pip texts copied, the reticule updated and the photo writes kept.
void cursorToolCameraInit(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data) {
  cursorToolCamera_s* camera = CameraOf(tool);
  const auto* params = static_cast<const cursorToolCameraParamsRecord_s*>(instParams);
  cursorInst_s* cursor = tool->cursor;
  cursorMarker_s* marker = cursor->marker;
  tool->avatar = cursorMarkerGetActiveToken(marker);
  camera->captureWidth = static_cast<uint32_t>(render::renderGetBackBufferWidth());
  const int32_t width = static_cast<int32_t>(camera->captureWidth);
  const int32_t height = render::renderGetBackBufferHeight();
  camera->captureHeight = static_cast<uint32_t>(height);
  const uint32_t one = 1;
  std::memcpy(camera->unknown_088, &one, sizeof(one));
  camera->reticule = kNoHandle;
  camera->photoWidth = static_cast<uint32_t>(width / 4);
  camera->photoHeight = static_cast<uint32_t>(height / 4);
  if (util::IsLocal(cursor)) {
    app::appScene_s* scene = cursor->base.scene;
    if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
      cursorCamera_s* view = ViewCamera(cursor);
      SetSavedDistanceMin(view, view->limits.distanceMin);
      view->limits.distanceMin = kShotDistanceMin;
      view = ViewCamera(tool->cursor);
      view->heightSaved = view->limits.heightMax;
      view->limits.heightMax = kShotHeightMax;
    }
    if (marker->hidden != 1) {
      cursorMarkerHide(marker, 1, 1, 0);
    }
    RaiseCanDo(scene, kCanDoReticule);
    camera->reticule = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kReticuleSceneId, nullptr, ui::uiSystemInstGetUserIndex(), tool->avatar.get(), 0, kNoHandle, 0, 0, 0, 0);
    camera->captureTexture = nullptr;
    meFillTargetInfoStructureEx(tool->cursor->target, nullptr, nullptr, 1, 0);
    cursorTarget_s* target = tool->cursor->target;
    if (target->mode == kTargetModeTalk) {
      cursorInst_s* owner = target->cursor;
      if (owner->locks.targetTalk != 0) {
        const int32_t count = owner->holdCount;
        owner->locks.targetTalk = 0;
        owner->holdCount = count - 1;
      }
    }
    const int32_t mode = target->mode;
    target->mode = 0;
    target->previousMode = mode;
    cursorTargetListClear(target->candidates);
    CameraBody(tool->cursor)->lineOfSight.unknown_678 = 0;
    cursorInst_s* owner = tool->cursor;
    const uint32_t type = owner->controls != nullptr ? owner->controls->type : kNoControlsType;
    std::memcpy(camera->unknown_088, &type, sizeof(type));
    cursorInstSetControlType(owner, 1);
    ds::dsList2ConstructX(&camera->candidates, static_cast<int32_t>(sizeof(cursorToolCameraSubject_s)), 3, 0);
    ds::dsList2ConstructX(&camera->subjects, static_cast<int32_t>(sizeof(cursorToolCameraSubject_s)), 3, 0);
    camera->lastZoom = ViewCamera(tool->cursor)->height;
    RaiseCanDo(scene, kCanDoCamera);
  }
  const uint32_t opened = 1;
  std::memcpy(camera->unknown_094, &opened, sizeof(opened));
  camera->contentUnit = nullptr;
  camera->resultScene = kNoHandle;
  camera->photoPending = nullptr;
  camera->photoWritten = 0;
  camera->photoTarget = nullptr;
  camera->state = kCameraStarting;
  camera->saving = kNoHandle;
  camera->contentFile = nullptr;
  camera->fov = params->fov;
  const cam::camVirt_s* main = cam::camMainGetWorkspace()->virtCam;
  camera->nearDist = main->nearDist;
  float farDist = cam::camMainGetWorkspace()->virtCam->farDist;
  camera->farDist = farDist;
  farDist = std::min(params->farDist, farDist);
  camera->farDist = farDist;
  libcmt::strncpy_s(camera->shutterCue, kCameraCueSize, params->shutterCue.c_str(), kCameraCueSize - 1);
  libcmt::strncpy_s(camera->zoomCue, kCameraCueSize, params->zoomCue.c_str(), kCameraCueSize - 1);
  for (int32_t& slot : camera->newTags) {
    slot = 1;
  }
  camera->newSlot = -1;
  camera->allUnlocked = 0;
  camera->statExtra = 1;
  camera->statNeeded = params->statNeeded;
  camera->card = nullptr;
  camera->cardAvatar = nullptr;
  camera->zoomEffects = 0;
  camera->blur = nullptr;
  camera->statChance = params->statChance;
  camera->shotVariant = 1;
  camera->reticuleShown = 0;
  cursorToolCameraUpdateReticule(camera);
  camera->holdsGarden = 0;
  camera->pip = kNoHandle;
  camera->pipAnswered = 0;
  camera->keptDevice = 0;
  std::memcpy(camera->pipTextFull, params->pipTextFull, sizeof(camera->pipTextFull));
  std::memcpy(camera->pipTextNoDevice, params->pipTextNoDevice, sizeof(camera->pipTextNoDevice));
  *ui::uiSystemInstGetDropPhotoWrites() = 0;
}
DETIP_NATIVE(sub_822E7DF0, cursorToolCameraInit);

// cursorToolCameraKill(tool, explode): on the owning box, the view camera's least distance and most height put back
// (outside a sub garden), the marker shown again, the reticule's hold given back, the reticule and result scenes
// closed, the capture texture, the saving box and the content files let go, the thumbnail freed, the subject lists
// destroyed, the vision card freed, the controls type put back (the advanced controls when the kept type was the
// first), the camera avatar's line of sight restored, the blur released, the camera's hold and the garden's given back,
// the pip closed and the pending photo write dropped.
void cursorToolCameraKill(cursorTool_s* tool, uint32_t explode) {
  cursorToolCamera_s* camera = CameraOf(tool);
  cursorInst_s* cursor = tool->cursor;
  if (!util::IsLocal(cursor)) {
    return;
  }
  app::appScene_s* scene = cursor->base.scene;
  if (scene != nullptr && support::supportSceneIsThisASubGardenScene(scene) == 0) {
    cursorCamera_s* view = ViewCamera(cursor);
    view->limits.distanceMin = SavedDistanceMin(view);
    SetSavedDistanceMin(view, 0.0f);
    view = ViewCamera(tool->cursor);
    view->limits.heightMax = view->heightSaved;
    view->heightSaved = 0.0f;
  }
  cursorMarker_s* marker = tool->cursor->marker;
  if (marker != nullptr && marker->hidden != 0) {
    cursorMarkerHide(marker, 0, 1, 0);
  }
  if (scene != nullptr) {
    LowerCanDo(scene, kCanDoReticule);
  }
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  CloseScene(system, &camera->reticule);
  CloseScene(system, &camera->resultScene);
  if (render::renderTexture_s* texture = camera->captureTexture; texture != nullptr) {
    render::renderTextureRelease(texture);
    camera->captureTexture = nullptr;
  }
  if (camera->saving != kNoHandle) {
    ui::uiGameCloseSaving(camera->saving);
    camera->saving = kNoHandle;
  }
  if (app::appMainFileUnit_s* unit = camera->contentUnit; unit != nullptr) {
    const uint32_t users = app::appMainFileUnitCounter(unit) - 1;
    app::appMainFileUnitCounter(unit) = users;
    if (users == 0) {
      app::appMainFileUnitFlagForClose(unit) = 1;
    }
    camera->contentUnit = nullptr;
  }
  if (app::appMainFileSubUnit_s* file = camera->contentFile; file != nullptr) {
    app::appMainFileSubUnitFlagForClose(file) = 1;
    camera->contentFile = nullptr;
  }
  support::supportPinataPhoto_meFreeThumbnailData();
  ds::dsList2Destruct(&camera->candidates);
  ds::dsList2Destruct(&camera->subjects);
  if (camera->card != nullptr) {
    ui::meVisionFreeCards();
    camera->card = nullptr;
  }
  camera->cardAvatar = nullptr;
  if (tool->cursor->controls != nullptr) {
    uint32_t kept;
    std::memcpy(&kept, camera->unknown_088, sizeof(kept));
    cursorInstSetControlType(tool->cursor, kept == 0 ? 1u : 0u);
  }
  CameraBody(tool->cursor)->lineOfSight.unknown_678 = 1;
  cursorToolCameraRelease(camera);
  if (scene != nullptr) {
    LowerCanDo(scene, kCanDoCamera);
    if (camera->holdsGarden != 0) {
      ui::uiGameCanDoReleaseForScene28(scene);
      camera->holdsGarden = 0;
      cursorInst_s* owner = tool->cursor;
      if (owner->locks.unknown_3828 != 0) {
        const int32_t count = owner->holdCount;
        owner->locks.unknown_3828 = 0;
        owner->holdCount = count - 1;
      }
    }
  }
  CloseScene(system, &camera->pip);
  Ptr<support::supportPinataContentOpenSlot_s>& open = support::supportPinataSaveGameContentCurrentOpen();
  if (support::supportPinataContentOpenSlot_s* slot = open; slot != nullptr) {
    slot->inUse = 0;
    slot->value = 0;
    open = nullptr;
  }
}
DETIP_NATIVE(sub_822E82C0, cursorToolCameraKill);

}  // namespace detip::native::cursor
