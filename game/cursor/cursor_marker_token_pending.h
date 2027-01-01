#pragma once

// cursor_marker_token, native: what the marker's tokens file (cursor_marker_token.cpp) calls that has no native version
// yet, beyond what cursor_inst_tick_pending.h, cursor_pending.h and cursor_marker/cursor_marker_crate_pending.h declare.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Signatures repeat the ones other pending headers already have, word for word (the header each is copied from is
// named).
//
// Fields the original writes inline in structures of modules that are not native (a drawn model's colours) are declared
// as accessors with the offset they stand for.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::model {

struct modelInst_s;

// A drawn model's own colour set: its flag (+192), the colour (+196 and +580) and the byte at +577. Written inline. (As
// in entity_avatar_pinata_cursor_pending.h.)
void modelInstSetOwnColour(modelInst_s* model, uint32_t colour);

// The two words at +588 and +592 of a drawn model a lit paving slab (or a cursor marker's tint) sets, set (+592 first)
// with the colour at +584 after them. Written inline. (As in entity_avatar_pinata_paving_pending.h.)
void modelInstSetPavingLight(modelInst_s* model, uint32_t colour);

// The same two words cleared. Written inline. (As in cursor_marker_tick_pending.h.)
void modelInstClearPavingLight(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelMake(aid, a) (sub_822245A0). (As in avatar_pending.h.)
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0). (As in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

// glModelSetAllVisible(model, mtx, a, view) (sub_82224E18): every part of the model shown, from the eye at view. (As in
// fx_pending.h.)
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);

// glModelDrawPYR(model, pos, rot, alpha, pass, a) (sub_82225058): the model drawn into the pass at pos turned by rot.
// (As in scene_sfx_pending.h.)
void glModelDrawPYR(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, float alpha, uint32_t pass, uint32_t a);

}  // namespace detip::native::gl

namespace detip::native::garden {

// gardenMainGetGardenScene() (rex_gardenMainGetGardenScene_824E1120): the scene of the garden. (As in
// garden_items_pending.h.)
app::appScene_s* gardenMainGetGardenScene();

}  // namespace detip::native::garden

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in cursor_marker_place_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn
