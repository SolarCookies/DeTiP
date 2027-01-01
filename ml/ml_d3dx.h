#pragma once

// ml_d3dx, native: the XDK's D3DX matrix and quaternion functions the game calls, with the XDK's conventions: a matrix
// is row vector (a point is a row multiplied on the left, the translation in the fourth row), left handed where a name
// says so, angles in radians. Every `out` may be one of the arguments and is given back.
//
// They keep the namespaces the game's modules declare them in (d3dx, and render for the one the renderer wrapped).

#include "ml/ml_types.h"

namespace detip::native::d3dx {

ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);
ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m);
// Null, `out` left as it was, for a matrix that has no inverse; the determinant when one is asked for.
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float sx, float sy, float sz);
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixRotationAxis(ml::mlMtx44* out, const ml::mlVec* axis, float angle);
ml::mlMtx44* D3DXMatrixRotationQuaternion(ml::mlMtx44* out, const ml::mlQuat* q);
ml::mlMtx44* D3DXMatrixLookAtLH(ml::mlMtx44* out, const ml::mlVec* eye, const ml::mlVec* at, const ml::mlVec* up);
ml::mlMtx44* D3DXMatrixOrthoLH(ml::mlMtx44* out, float width, float height, float nearZ, float farZ);
ml::mlMtx44* D3DXMatrixPerspectiveFovLH(ml::mlMtx44* out, float fovY, float aspect, float nearZ, float farZ);
// The view volume's sides at the near plane (left, right, bottom, top), right handed.
ml::mlMtx44* D3DXMatrixPerspectiveOffCenterRH(ml::mlMtx44* out, float left, float right, float bottom, float top, float nearZ, float farZ);

ml::mlQuat* D3DXQuaternionRotationAxis(ml::mlQuat* out, const ml::mlVec* axis, float angle);
// Roll about z first, then pitch about x, then yaw about y.
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);
// The axis is the quaternion's vector part, not normalised.
void D3DXQuaternionToAxisAngle(const ml::mlQuat* quaternion, ml::mlVec* axis, float* angle);

ml::mlVec4* D3DXVec4Transform(ml::mlVec4* out, const ml::mlVec4* v, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::render {

ml::mlMtx44* render_D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

}  // namespace detip::native::render
