#pragma once

// ml_mtx_stack, native: the D3DX matrix helpers the matrix stack calls, which have no native version yet (the XDK's
// arithmetic is for ml to carry over, docs/native_renderer.md 3.14).

#include "ml/ml_types.h"

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0), D3DXMatrixTranslation(out, x, y, z) (sub_82711A10) and
// D3DXMatrixScaling(out, x, y, z) (sub_827118F8). (The first two as in light_pending.h and weather_pending.h.)
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float x, float y, float z);

}  // namespace detip::native::d3dx
