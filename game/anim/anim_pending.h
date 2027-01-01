#pragma once

// anim, native: the asset manager functions the native anim code calls that have no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when the asset manager goes native.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "platform/platform_win32.h"

namespace detip::native::assetman {

struct assetManUnit_s;  // an open asset (stage 1 game/asset/asset_man.cpp)

inline void assetManCloseData(const void* data) {
}

}  // namespace detip::native::assetman

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelBlendShapeGetWeightPtrFromName(model, name) (sub_82224140): the model's weight of the blend shape, null when it
// has none. glModelGetSwitchStates(model): the model's switch states (glModel_s +0xD4, two bits per switch). (As in
// avatar_pending.h.)
float* glModelBlendShapeGetWeightPtrFromName(model::modelInst_s* model, const char* name);
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.) And whether the model's scenegraph (its dbModel_s +0x10, then +0x30) is there with its word at
// +0x1C set, as animCtrlBuild reads it inline.
anim::animPose_s* glModelGetPose(model::modelInst_s* model);
int32_t glModelHasSkinnedScenegraph(const model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::skeleton {

struct skeletonBuild_s;

// skeletonJointKeepRotationUpdate(build, ctrl) (sub_822843D8): the build's kept joint rotations updated from the
// controller. (As in game/skeleton/skeleton.h, which cannot be included beside the anim headers yet.)
void skeletonJointKeepRotationUpdate(skeletonBuild_s* build, anim::animCtrl_s* ctrl);

}  // namespace detip::native::skeleton

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::anim {

// The frame count a load balanced mixer's owner keys its rebuilds on: its scene's pinata workspace's scene, that one's
// elapsed ticks (guest +0xF8, +0x4A00, +0x1C, +0xC38). Read inline; natively in app_access.cpp.
uint32_t animMixerGetOwnerFrame(const avatar::avatarInst_s* owner);

}  // namespace detip::native::anim

namespace detip::native::gl {

// glModelGetNumberOfJoints(model) (sub_822259B0) and glModelSetDoubleBufferedPoseDirty(model) (sub_82226C98). (The
// second as in bifplant_pending.h.)
int32_t glModelGetNumberOfJoints(model::modelInst_s* model);
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::app {

// The game's launch data, set when another title (a demo launcher) started it (0x82C33D34): the data, its size, and the
// image to go back to at the data's +12. Read inline.
struct launchReturn_s {
  Ptr<uint8_t> data;
  uint32_t size;
};
launchReturn_s* appGetLaunchReturn();

}  // namespace detip::native::app

