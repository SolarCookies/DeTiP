#pragma once

// pinatascript_callback, native: what the script command files share (constants of the original and the inlined
// reads of the script's scene, garden and cursor). Native only.

#include <cstdint>

#include "game/pinatascript/pinatascript_types.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_types.h"

namespace detip::native::pinatascript::callback {

// The tag class of no class, and the object type of the actor classes (support's class table).
inline constexpr int32_t kTagClassNone = 46;
inline constexpr int32_t kObjTypeActor = 1;

// An "aid_" name, as the original tests its first word.
inline constexpr char kAidPrefix[] = "aid_";
inline constexpr uint32_t kAidPrefixSize = 4;

// The UI's scenes the commands open or look at: the video (the first of its handle list says whether one is open),
// the remote camera of an animal, the one the loc video waits for, and the one UI_CloseScene closes.
inline constexpr uint32_t kSceneVideo = 140;
inline constexpr uint32_t kSceneAnimalCamera = 32;
inline constexpr uint32_t kSceneLocVideoWait = 125;
inline constexpr uint32_t kSceneClosed = 32;

// No handle, for the scenes the commands open.
inline constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The tag a few commands test the usability of.
inline constexpr int32_t kTag73 = 73;

// The script's garden workspace and garden.
inline scene::sceneMainPinataWorkspace_s* GameOf(pinatascriptInst_s* inst) {
  return inst->scene->game;
}

inline garden::gardenMain_s* GardenOf(pinatascriptInst_s* inst) {
  return GameOf(inst)->garden;
}

// The cursor of a scene: the scene's garden cursor (the first of its cursor block), null for none.
inline cursor::cursorInst_s* SceneCursor(app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  return scene->game->cursorTargets.cursorShown;
}

inline cursor::cursorInst_s* Cursor(pinatascriptInst_s* inst) {
  return SceneCursor(inst->scene);
}

// The first handle of a scene id's handle list, -1 without one.
inline int32_t FirstHandle(const ui::uiXuiHandleList_s* holder) {
  const ds::dsList_s* list = holder->list;
  if (list == nullptr || !(list->listSize > 0)) {
    return -1;
  }
  return static_cast<int32_t>(reinterpret_cast<const ui::uiXuiHandleNode_s*>(list->base.get())->handle);
}

// A yaw in whole degrees as a pitch, yaw, roll rotation in radians.
inline ml::mlRot_s YawRotation(int32_t degrees) {
  ml::mlRot_s rot{};
  rot = {0.0f, static_cast<float>(degrees) * ml::kDegreesToRadians, 0.0f};
  return rot;
}

// The low word of a pointer, for the definitions that still take an address as a word.
inline uint32_t AddressWord(const void* pointer) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

}  // namespace detip::native::pinatascript::callback
