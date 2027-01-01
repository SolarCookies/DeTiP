#pragma once

// ui xui class pinata avatar viewer (from the IDB), native (stage 2): the avatar viewer's tick and its lighting step
// (retail 0x825B87C8 and 0x825B9910, never decompiled in stage 1
// game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_avatarviewer.cpp, converted straight from the
// IDB), and the drawing calls they make that are not native yet.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::scene {

struct sceneObjDrawView_s;

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct scenegraphInst_s;
struct dbScenegraph_s;

}  // namespace detip::native::scenegraph

namespace detip::native::support {

struct supportPinataLabelRect_s;

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiMessage_s;

// The IDB names the second _MeTickRotation, but it sets the viewer's lights (its name in the callers' pending headers
// is kept).
int32_t XuiClassPinataAvatarViewer_c___MeOnGhouliesTick(uiXuiAvatarViewer_s* self, uiXuiMessage_s* msg, uint32_t* handled);
void XuiClassPinataAvatarViewer_c___MeTickRotation(uiXuiAvatarViewer_s* self);

// uiOffscreenBegin(rect) (sub_82204E50) and uiOffscreenResolve(header) (sub_82205068), as in
// support_pinata_label_pending.h (game/draw/draw_offscreen_texture.cpp): the viewer's draws an offscreen pass resolved
// into its render target.
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect);
void uiOffscreenResolve(render::TextureRef header);

}  // namespace detip::native::ui

// ---------------------------------------------------------------------------------------------------------------------
// Pending: the model and draw calls (stage 1 game/gl, game/draw and the render device), as other pending headers
// declare them (avatar_pending.h, cursor_marker_token_pending.h).
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::gl {

void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);
anim::animPose_s* glModelGetPose(model::modelInst_s* model);
void glModelDrawWithInvBasisMtx(model::modelInst_s* model, const ml::mlMtx44* basis, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);
uint32_t* glModelGetSolidColourEnabled(model::modelInst_s* model);
uint32_t* glModelGetSolidColour(model::modelInst_s* model);
uint32_t* glModelGetUseOpaqueDithering(model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

// glModelCalcOrthoMtxWithOffsetFromOrigin(offsetCorrection, offset, rotation, scale) (sub_82225658): the matrix an
// ortho viewed model is drawn with, in a buffer of the gl module's.
const ml::mlMtx44* glModelCalcOrthoMtxWithOffsetFromOrigin(const ml::mlVec2* offsetCorrection, const ml::mlVec* offset, const ml::mlVec* rotation, float scale);

}  // namespace detip::native::gl

namespace detip::native::d3dx {

// D3DXMatrixInverse(out, determinant, m) (sub_82711658). (As in avatar_pending.h.)
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::gpu {

struct D3DDevice;  // the render device

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in cam_pending.h.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render
