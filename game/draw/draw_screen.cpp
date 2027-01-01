// draw_screen, native: the screen space rectangle the game draws with whatever shaders and textures its device holds
// (drawScreenRect 0x82203988, converted from the IDB). The device keeps what the caller set, and ending the vertices
// draws them (game/render/render_device_draw.h).

#include <cstdint>

#include "core/native.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/draw/draw_pending.h"
#include "game/render/render_device_draw.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "ml/ml_mtx.h"

namespace detip::native::render {

namespace {

constexpr float kFrontZ = 100.0f;     // 0x8215C72C: the z of a rectangle on the near side, the front of the range
constexpr float kBackZ = -100.0f;     // 0x8215C71C: on the far side, the back of it
constexpr uint32_t kWhite = 0xFFFFFFFFu;
constexpr uint32_t kStencilModeOff = 0;
constexpr uint32_t kStencilMode2 = 2;

}  // namespace

// drawScreenRect(a, b, nearSide, device, uScale, vScale): one quad from corner a to corner b in the frame's pixels,
// white, at the near side of a depth of -100 to 100 when nearSide is set and the far side when not (the far side is the
// back of the scene's depth: the right handed projection takes -100 to 1). Its uv is the corner's place in the frame
// (x over the frame's width, y over its height), times uScale and vScale at corner b. It is drawn as a quad list
// through g_declScreenPos3ColorUv with the device's shaders and textures, its vertex rows the frame's orthographic
// projection, with the stencil off and Z on (the test as the device has a depth buffer), then the stencil mode 2 and Z
// on again, as the original leaves them. The original multiplies the projection by the identity first.
void drawScreenRect(const ml::mlVec2* a, const ml::mlVec2* b, uint32_t nearSide, gpu::D3DDevice* device, float uScale, float vScale) {
  const video::videoParams_s& params = *video::videoMainGetParams();
  const float width = static_cast<float>(static_cast<int32_t>(params.width));
  const float height = static_cast<float>(static_cast<int32_t>(params.height));
  const float overWidth = 1.0f / width;
  const float overHeight = 1.0f / height;
  const float uA = a->x * overWidth;
  const float vA = overHeight * a->y;
  const float uB = b->x * overWidth * uScale;
  const float vB = b->y * overHeight * vScale;

  renderDeviceSetStencilMode(device, kStencilModeOff);
  renderDeviceSetDepthEnable(device, 1);
  renderDeviceSetDepthTest(device, renderDeviceHasDepthBuffer(device) != 0 ? 1u : 0u);
  renderDeviceSetVertexDeclaration(device, renderGetVertexDeclaration(renderDeclarationId::kScreenPos3ColourUv));
  ml::mlMtx44 projection;
  ml::mlMtxOrthoOffCenter(&projection, 0.0f, height, 0.0f, width, kBackZ, kFrontZ);
  ml::mlMtx44 rows;
  d3dx::D3DXMatrixTranspose(&rows, &projection);
  renderDeviceSetVertexShaderConstantF(device, 0, &rows.m[0][0], 4);

  void* space = nullptr;
  D3DDevice_BeginVertices_Wrapper(device, kPrimitiveQuadList, 4, sizeof(renderScreenPos3ColourUv_s), &space);
  if (space != nullptr) {
    const float z = nearSide != 0 ? kFrontZ : kBackZ;
    auto* const vertices = static_cast<renderScreenPos3ColourUv_s*>(space);
    vertices[0] = {a->x, b->y, z, kWhite, uA, vB};
    vertices[1] = {b->x, b->y, z, kWhite, uB, vB};
    vertices[2] = {b->x, a->y, z, kWhite, uB, vA};
    vertices[3] = {a->x, a->y, z, kWhite, uA, vA};
    renderDeviceEndVertices(device);
  }
  renderDeviceSetDepthEnable(device, 1);
  renderDeviceSetDepthTest(device, renderDeviceHasDepthBuffer(device) != 0 ? 1u : 0u);
  renderDeviceSetStencilMode(device, kStencilMode2);
}
DETIP_NATIVE(sub_82203988, drawScreenRect);

}  // namespace detip::native::render
