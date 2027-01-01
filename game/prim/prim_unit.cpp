// prim_unit, native: the header every primitive shape starts with, and the shadow buffer's texture space transform.

#include "game/prim/prim.h"

#include <cstdint>

#include "game/ml/ml_mtx.h"
#include "game/prim/prim_pending.h"
#include "game/prim/prim_support.h"
#include "core/native.h"

namespace detip::native::prim {

namespace {

// In the render manager's global state (no native struct yet): the shadow buffer's view and projection matrices.
constexpr uint32_t kShadowView = 256;
constexpr uint32_t kShadowProjection = 320;

const mlMtx44* StateMatrix(const void* state, uint32_t offset) {
  return reinterpret_cast<const mlMtx44*>(static_cast<const uint8_t*>(state) + offset);
}

}  // namespace

// PrimUnit_Serialise(stream, unit): type, size and valid as bytes. Returns 1.
int32_t PrimUnit_Serialise(serialise::serialiseStream_s* stream, PrimUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimUnit_s));
  RWByte(stream, &unit->type, "type");
  RWByte(stream, &unit->size, "size");
  RWByte(stream, &unit->valid, "valid");
  return 1;
}
DETIP_NATIVE(sub_82255BE0, PrimUnit_Serialise);

// render_rendermanagerGlobalStateGetShadowbufferUVTransformMtx(state, out): the shadow buffer's view times projection,
// then mapped from clip space to texture space: x and y scaled by (0.5, -0.5) and moved by (0.5, 0.5).
void render_rendermanagerGlobalStateGetShadowbufferUVTransformMtx(const void* state, mlMtx44* out) {
  mlMtx44 bias;
  mlMtx44 scale;
  ml::mlMtxIdentity(&scale);
  ml::mlMtxIdentity(&bias);
  scale.m[0][0] = 0.5f;
  scale.m[1][1] = -0.5f;
  bias.m[3][0] = 0.5f;
  bias.m[3][1] = 0.5f;
  render::render_D3DXMatrixMultiply(out, StateMatrix(state, kShadowView), StateMatrix(state, kShadowProjection));
  render::render_D3DXMatrixMultiply(out, out, &scale);
  render::render_D3DXMatrixMultiply(out, out, &bias);
}
DETIP_NATIVE(sub_82255D10, render_rendermanagerGlobalStateGetShadowbufferUVTransformMtx);

}  // namespace detip::native::prim
