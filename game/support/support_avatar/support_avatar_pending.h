#pragma once

// support_avatar, native: what the native support_avatar files (clone, explode, fx, hide, opcode, trail, velocity and
// volume) call that has no native version yet. Declared only, with the guest symbol each stands for; they get their
// definitions when their modules go native. Declarations other pending headers already have are repeated here word for
// word.
//
// Fields the original reads inline from structures that have no native layout yet (the drawn model, glModel_s) are
// declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::db {

struct dbLocator_s;
struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::scenegraph {

struct dbScenegraph_s;
struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// A model's model asset (+8) and its scenegraph instance (+324). Read inline. (As in avatar_pending.h.)
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

// A model's flag byte at +219, whose top two bits mark it exploded (the explode keeps the low six). Read and written
// inline.
uint8_t* glModelGetExplodeFlags(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::db {

// A model asset's scene graph (+48) and locators (+44) in its data at +16. Read inline. (As in avatar_pending.h.)
const scenegraph::dbScenegraph_s* dbModelGetScenegraph(const dbModel_s* model);
const dbLocator_s* dbModelGetLocators(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. Stage 1 has no decompiled
// version of it. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// The scene's diggable surface control (its +1644 points 2400 bytes into it; null when the word is 0). Read inline. (As
// in avatar_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::garden {

// The garden's scene (+0). Read inline. (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::ml {

// mlIntersectStaticSphereWithCylinder(sphCentre, sphRadius, cylBase, cylRadius, cylHeight) (sub_82244578): whether the
// sphere touches the upright cylinder standing on cylBase. The cylinder's axis the callers pass is not read in retail
// and is left out.
int32_t mlIntersectStaticSphereWithCylinder(const ml::mlVec* sphCentre, float sphRadius, const ml::mlVec* cylBase, float cylRadius, float cylHeight);

}  // namespace detip::native::ml

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

