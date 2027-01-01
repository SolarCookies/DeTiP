#pragma once

// obj, native: the parameters of classes the retail game's class table does not have (its editors and test objects).
// No object of these classes is ever made (objDefGetIdFromClassName finds no class), but their objparams assets ship
// with the game, so the objparams loader still gives each a native record (docs/native_install.md 10.4, Objparams).
// Each holds its base's parameters and then what its asset holds past them; the members are named by the values the
// assets hold, the beta PDB having no struct for these classes.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::obj {

// entitySceneControlPinataGardenFeatureEditorParams_s: the garden feature editor's parameters
// (aid_objparams_pinata_scenecontrol_gardenfeatureeditor, 248 bytes on the guest): ten floats after the controller's.
struct entitySceneControlPinataGardenFeatureEditorParams_s {
  scene::sceneControlObjParams_s base;
  float values[10];  // +0xD0
};

// entitySceneControlPinataMateMiniGameEditorParams_s: the romance maze editor's parameters
// (aid_objparams_pinata_scenecontrol_mateminigame_editor, 216 bytes on the guest): an aid after the controller's.
struct entitySceneControlPinataMateMiniGameEditorParams_s {
  scene::sceneControlObjParams_s base;
  uint8_t aid[kAidSize];  // +0xD0
};

// entityAvatarTestMoveDataParams_s: the move data test avatar's own part (aid_objparams_pinata_avatar_test_movedata,
// 464 bytes on the guest), after the avatar's parameters: an aid.
struct entityAvatarTestMoveDataParams_s {
  uint8_t aid[kAidSize];  // +0x1C8
};

}  // namespace detip::native::obj
