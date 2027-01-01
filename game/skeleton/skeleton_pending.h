#pragma once

// skeleton, native: what the native skeleton layer calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.

#include <cstdint>

#include "game/anim/anim_pending.h"  // asset::assetManOpen_821D1CD0, asset::assetManCloseData
#include "game/asset/asset.h"
#include "ml/ml_types.h"

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse).
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

// D3DXMatrixScaling(out, sx, sy, sz) (sub_827118F8, render_D3DXMatrixScaling).
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float sx, float sy, float sz);

}  // namespace detip::native::d3dx
