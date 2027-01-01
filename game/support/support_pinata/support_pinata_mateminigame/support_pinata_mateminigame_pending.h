#pragma once

// support_pinata_mateminigame, native: what the native mate mini game files (loather, readwrite and surface) call that
// has no native version yet. Declared only, with the guest symbol each stands for; they get their definitions when
// their modules go native. Declarations other pending headers already have are repeated here word for word.
//
// The functions of these files themselves are declared in support_pinata_sweet.h, their structures in
// support_pinata_sweet_types.h (support B's), as that group laid them out first.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320). (As in avatar_pending.h.)
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

}  // namespace detip::native::gl

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either. (As in
// avatar_pending.h.)
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixScaling(out, x, y, z) (sub_827118F8, render_D3DXMatrixScaling). (As in avatar_pending.h.)
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float x, float y, float z);

}  // namespace detip::native::d3dx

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

namespace detip::native::diggablesurface {

// diggableSurfaceBuildFinBuffers(surface) (sub_822FD2A8). (As in diggablesurface_pending.h.)
void diggableSurfaceBuildFinBuffers(diggablesurfaceInst_s* surface);

}  // namespace detip::native::diggablesurface

namespace detip::native::frame_rate {

// stage 1 support/frame_rate.h: whether the frame rate fixes are on, the console frames a step of seconds is, and a
// share of a gap closed each console frame made a share closed over the step. (As in support_pinata_sweet_pending.h.)
bool Enabled();
float ConsoleFrames(float seconds);
float ShareOver(float share, float seconds);

}  // namespace detip::native::frame_rate
