// draw_volumetriclightshafts, native: the volumetric light shafts (the points along their frustum's edges, the corner
// where three planes meet, and their draw on the game's device, docs/native_device_draw.md), and the binary tree
// construction stage 1 keeps in this file.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/ds/ds_types.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/support/support_core.h"
#include "ml/ml_d3dx.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native {

namespace {

constexpr float kOneFifteenth = std::bit_cast<float>(0x3D888889u);    // 0x821614D8
constexpr uint32_t kPointsPerEdge = 16;

// The shafts' draw.
constexpr float kShaftBrightness = 0.0625f;         // PS c0, each component: sixteen slices deep at most
constexpr uint32_t kShaftTextureRow = 8;           // VS c8..c11
constexpr uint32_t kBlendOne = 1;                  // D3DBLEND_ONE
constexpr uint32_t kBlendSrcAlpha = 6;             // D3DBLEND_SRCALPHA
constexpr uint32_t kBlendInvSrcAlpha = 7;          // D3DBLEND_INVSRCALPHA
constexpr uint32_t kBlendOpAdd = 0;
constexpr uint64_t kSampler0 = 0x80000000u;        // the dirty bit of sampler 0

// The shaft frustum's six planes, in the order the corners are found from.
enum FrustumPlane : uint32_t { kPlaneA = 0, kPlaneB = 1, kPlaneC = 2, kPlaneD = 3, kPlaneNear = 4, kPlaneFar = 5 };

// A plane's normal, normalised when it is not zero (a NaN counts as not zero).
ml::mlVec NormalOf(const ml::mlVec4* plane) {
  ml::mlVec normal{plane->x, plane->y, plane->z};
  if (!(normal.x == 0.0f) || !(normal.y == 0.0f) || !(normal.z == 0.0f)) {
    ml::mlVecMeNormalize(&normal);
  }
  return normal;
}

// One shaft point: origin + edge * t per component (the products' operand order as the original's), and w.
void PutShaftPoint(ml::mlVec4* point, const ml::mlVec& origin, const ml::mlVec& edgeTimesT, float w) {
  *point = {origin.x + edgeTimesT.x, origin.y + edgeTimesT.y, origin.z + edgeTimesT.z, w};
}

}  // namespace

namespace draw {

ml::mlVec4* drawGetShaftPoints() {
  static ml::mlVec4 points[kShaftPointCount] = {};
  return points;
}

// meGetThreePlaneIntersection(a, b, c, point): the point where three planes meet, from their normalised normals and
// distances (Cramer's rule); the origin when the planes do not meet in one point.
void meGetThreePlaneIntersection(const ml::mlVec4* a, const ml::mlVec4* b, const ml::mlVec4* c, ml::mlVec* point) {
  const ml::mlVec n1 = NormalOf(a);
  const ml::mlVec n2 = NormalOf(b);
  const ml::mlVec n3 = NormalOf(c);
  const ml::mlVec c23 = Cross(n2, n3);
  const ml::mlVec c31 = Cross(n3, n1);
  const ml::mlVec c12 = Cross(n1, n2);
  const float determinant = Dot(c23, n1);
  if (determinant == 0.0f) {
    *point = {};
    return;
  }
  *point = (c23 * a->w + c31 * b->w + c12 * c->w) * (-1.0f / determinant);
}
DETIP_NATIVE(sub_82208EE8, meGetThreePlaneIntersection);

// meCreateFrustumPlanes(frustum, maxPoints, points, count): the frustum's eight corners from its six planes, then 16
// points along each edge of its near and far faces into the shaft points (drawGetShaftPoints; the maxPoints and points
// arguments are not read), w 1 on the far face and 0 on the near one. The count goes to 0, then 64 and 128 as the two
// halves of the edges are written.
void meCreateFrustumPlanes(const ml::mlFrustum_s* frustum, [[maybe_unused]] uint32_t maxPoints, [[maybe_unused]] ml::mlVec4* points, uint32_t* count) {
  const ml::mlVec4* planes = frustum->planes;
  ml::mlVec acFar;
  ml::mlVec acNear;
  ml::mlVec cbFar;
  ml::mlVec cbNear;
  ml::mlVec bdFar;
  ml::mlVec bdNear;
  ml::mlVec daFar;
  ml::mlVec daNear;
  meGetThreePlaneIntersection(&planes[kPlaneA], &planes[kPlaneC], &planes[kPlaneFar], &acFar);
  meGetThreePlaneIntersection(&planes[kPlaneA], &planes[kPlaneC], &planes[kPlaneNear], &acNear);
  meGetThreePlaneIntersection(&planes[kPlaneC], &planes[kPlaneB], &planes[kPlaneFar], &cbFar);
  meGetThreePlaneIntersection(&planes[kPlaneC], &planes[kPlaneB], &planes[kPlaneNear], &cbNear);
  meGetThreePlaneIntersection(&planes[kPlaneB], &planes[kPlaneD], &planes[kPlaneFar], &bdFar);
  meGetThreePlaneIntersection(&planes[kPlaneB], &planes[kPlaneD], &planes[kPlaneNear], &bdNear);
  meGetThreePlaneIntersection(&planes[kPlaneD], &planes[kPlaneA], &planes[kPlaneFar], &daFar);
  meGetThreePlaneIntersection(&planes[kPlaneD], &planes[kPlaneA], &planes[kPlaneNear], &daNear);
  *count = 0;

  // The edges from the a and c corners to the d and a ones, and from the c and b corners to the b and d ones.
  const ml::mlVec acToDaFar = daFar - acFar;
  const ml::mlVec acToDaNear = daNear - acNear;
  const ml::mlVec cbToBdNear = bdNear - cbNear;
  const ml::mlVec cbToBdFar = bdFar - cbFar;
  ml::mlVec4* point = drawGetShaftPoints();
  uint32_t written = 0;
  for (int32_t i = 0; i < static_cast<int32_t>(kPointsPerEdge); ++i) {
    const float t = static_cast<float>(i) * kOneFifteenth;
    written += 4;
    PutShaftPoint(point++, acFar, acToDaFar * t, 1.0f);
    PutShaftPoint(point++, acNear, acToDaNear * t, 0.0f);
    PutShaftPoint(point++, cbNear, cbToBdNear * t, 0.0f);
    PutShaftPoint(point++, cbFar, cbToBdFar * t, 1.0f);
  }
  *count = written;

  // The edges from the a and c corners to the c and b ones, and from the d and a corners to the b and d ones.
  const ml::mlVec acToCbFar = cbFar - acFar;
  const ml::mlVec acToCbNear = cbNear - acNear;
  const ml::mlVec daToBdNear = bdNear - daNear;
  const ml::mlVec daToBdFar = bdFar - daFar;
  point = drawGetShaftPoints() + written;
  for (int32_t i = 0; i < static_cast<int32_t>(kPointsPerEdge); ++i) {
    const float t = static_cast<float>(i) * kOneFifteenth;
    written += 4;
    PutShaftPoint(point++, acFar, acToCbFar * t, 1.0f);
    PutShaftPoint(point++, acNear, acToCbNear * t, 0.0f);
    PutShaftPoint(point++, daNear, daToBdNear * t, 0.0f);
    PutShaftPoint(point++, daFar, daToBdFar * t, 1.0f);
  }
  *count = written;
}
DETIP_NATIVE(sub_822089B0, meCreateFrustumPlanes);

// drawVolumetricLightShaftsDraw(view, projection, colour) (sub_82208510): a spot light's shafts. The slices through its
// frustum (view times projection, meCreateFrustumPlanes) drawn as one quad list through the main camera, each lighting
// the scene additively (one and one) with the light's colour texture projected onto it (clamped both ways), brighter
// towards the far face and a sixteenth at most a slice; Z tested, not written, no alpha test, both faces. The texture
// projection is the light's view and projection scaled by a half (y flipped) and moved by a half. After the draw the
// blend goes back to source alpha over the scene and the Z mode to tested and written.
void drawVolumetricLightShaftsDraw(const ml::mlMtx44* view, const ml::mlMtx44* projection, const render::TextureRef* colour) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  ml::mlMtx44 lightViewProjection;
  ml::mlFrustum_s frustum;
  uint32_t count = 0;
  d3dx::D3DXMatrixMultiply(&lightViewProjection, view, projection);
  support::supportFrustumConstructFrustum(&lightViewProjection, &frustum);
  meCreateFrustumPlanes(&frustum, kShaftPointCount, drawGetShaftPoints(), &count);

  render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kLightShaft));
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kLightShaftVertexShader));
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kLightShaftPixelShader));
  render::renderDeviceSetTexture(device, 0, colour->texture, colour->frame, kSampler0);
  render::renderDeviceSetSampling(device, 0, render::kLinearClamp);
  const float brightness[4] = {kShaftBrightness, kShaftBrightness, kShaftBrightness, kShaftBrightness};
  render::renderDeviceSetPixelShaderConstantF(device, 0, brightness, 1);

  ml::mlMtx44 scale;
  ml::mlMtx44 offset;
  ml::mlMtxIdentity(&scale);
  scale.m[0][0] = 0.5f;
  scale.m[1][1] = -0.5f;
  ml::mlMtxIdentity(&offset);
  offset.m[3][0] = 0.5f;
  offset.m[3][1] = 0.5f;
  ml::mlMtx44 texture;
  d3dx::D3DXMatrixMultiply(&texture, &lightViewProjection, &scale);
  d3dx::D3DXMatrixMultiply(&texture, &texture, &offset);
  d3dx::D3DXMatrixTranspose(&texture, &texture);
  render::renderDeviceSetVertexShaderConstantF(device, kShaftTextureRow, &texture.m[0][0], 4);
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  ml::mlMtx44 viewProjection;
  d3dx::D3DXMatrixMultiply(&viewProjection, &camera->viewMtx, &camera->projMtx);
  d3dx::D3DXMatrixTranspose(&viewProjection, &viewProjection);
  render::renderDeviceSetVertexShaderConstantF(device, 0, &viewProjection.m[0][0], 4);

  render::renderDeviceSetSrcBlend(device, kBlendOne);
  render::renderDeviceSetDestBlend(device, kBlendOne);
  render::renderDeviceSetBlendOp(device, kBlendOpAdd);
  render::renderDeviceSetAlphaTestEnable(device, 0);
  render::renderDeviceSetAlphaBlendEnable(device, 1);
  render::drawCommonSetZMode(device, render::kZModeTestOnly);
  const uint32_t vertices = count / 4 * 4;
  void* const space = render::renderDeviceBeginVertices(device, render::kPrimitiveQuadList, vertices, sizeof(render::renderLightShaftVertex_s));
  std::memcpy(space, drawGetShaftPoints(), size_t{vertices} * sizeof(render::renderLightShaftVertex_s));
  render::renderDeviceEndVertices(device);

  render::renderDeviceSetSrcBlend(device, kBlendSrcAlpha);
  render::renderDeviceSetDestBlend(device, kBlendInvSrcAlpha);
  render::drawCommonSetZMode(device, render::kZModeTestWrite);
}
DETIP_NATIVE(sub_82208510, drawVolumetricLightShaftsDraw);

}  // namespace draw

namespace ds {

// dsBinaryTreeConstruct(tree, maxNodes): the tree cleared, room for maxNodes 16 byte nodes, and a search stack twice as
// deep as the nodes' bit count (at least 16). (The page list construction inlined, as dsBinaryTree64Construct has it.)
void dsBinaryTreeConstruct(dsBinaryTree_s* tree, uint32_t maxNodes) {
  constexpr uint32_t kGuestNodeBytes = 16;
  constexpr int32_t kMinStack = 16;
  std::memset(tree, 0, sizeof(dsBinaryTree_s));
  dsMemoryContainerConstruct(&tree->nodeMemory.memoryContainer, maxNodes * static_cast<uint32_t>(sizeof(dsBinaryTreeNode_s)));
  const uint32_t bits = 32u - static_cast<uint32_t>(maxNodes == 0 ? 32 : __builtin_clz(maxNodes));
  tree->nodeMemory.freeListSentinel.first = nullptr;
  tree->nodeMemory.freeListSentinel.last = nullptr;
  tree->nodeMemory.blockSize = static_cast<uint32_t>(sizeof(dsBinaryTreeNode_s));
  tree->nodeMemory.numFreeBlocks = 0;
  tree->rootNode = nullptr;
  static_assert(DETIP_NATIVE_POINTER_BITS == 64 || sizeof(dsBinaryTreeNode_s) == kGuestNodeBytes);
  const int32_t depth = static_cast<int32_t>(bits << 1);
  dsList2ConstructX(&tree->nodeStack, static_cast<int32_t>(sizeof(Ptr<dsBinaryTreeNode_s>)), std::max(depth, kMinStack), 0);
}
DETIP_NATIVE(sub_822090E0, dsBinaryTreeConstruct);

}  // namespace ds

}  // namespace detip::native
