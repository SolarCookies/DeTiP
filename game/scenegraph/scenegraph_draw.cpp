// scenegraph_draw, native: the scene graph draw workspace's state: one per bounded thread, holding the draw mode, the
// cull mode, the basis, view and projection matrices with their push stacks, the camera position, the shadow buffer
// settings and the vertex and index buffer tables a model's draw nodes index; the walks that lay out and copy a model's
// user pointer vertex data; and a model's set up, which lays out its buffer tables, runs each node's init and finds
// each shader constant's semantic by its name.
//
// The vertex buffer node's relocation (scenegraphDrawNodes_ndVertexBuffer_Relocate, declared in
// scenegraph_draw_nodes.h) moves a node's pointers by a load delta. The draw nodes' own functions (their init, release
// and render) are in the node function table (scenegraph_nodes.cpp), which meRecursiveInit and meRecursiveRelease
// reach through scenegraphDrawGetNodeFuncTable.

#include <bit>
#include <cmath>
#include <cstring>
#include <iterator>

#include "game/cam/cam_types.h"
#include "game/db/db.h"
#include "game/fx/fx.h"
#include "game/gl/gl_model_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_draw_nodes.h"
#include "game/scenegraph/scenegraph_pending.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "ml/ml_vec_ops.h"
#include "render/render_quality.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scenegraph {

namespace {

// The fur's level of detail (scenegraphDrawCalculateFurLOD): the view depth a model is behind the camera from, the share
// of the screen that takes every shell, the shells a whole screen stands for, the most, the fewest and those of a near
// model, and the square of how near that is.
constexpr float kFurBehindCamera = -0.0000099999997f;
constexpr float kFurFullShare = 0.19047619f;
constexpr float kFurShellsPerScreen = 84.0f;
constexpr int32_t kFurMostShells = 16;
constexpr int32_t kFurFewestShells = 4;
constexpr int32_t kFurNearShells = 8;
constexpr float kFurNearDistanceSq = 16900.0f;

constexpr float kOneThird = std::bit_cast<float>(0x3EAAAAABu);  // 0x821612D0

// The traversal's fur layer step a new traversal starts with.
constexpr int32_t kInitialFurLayerJump = 1;

// The cull modes (scenegraphDrawStaticWorkspace_s.cullMode) and the hardware cull bits each gives.
constexpr int32_t kCullModeBack = 0;
constexpr int32_t kCullModeFront = 1;
constexpr uint32_t kHwCullBitsBack = 2;
constexpr uint32_t kHwCullBitsFront = 6;

// The tessellation parameters' semantic (dbCustomShaderConst_s.semantic).
constexpr int32_t kSemanticTessellationParams = 16;

// A matrix copied as the original copies it: the CRT memcpy, skipped when both are the same.
void CopyMtx(mlMtx44* dst, const mlMtx44* src) {
  *dst = *src;
}

// The current matrix pushed on its stack (kMtxStackDepth deep; a full stack pushes nothing).
void PushMtx(const mlMtx44* mtx, mlMtx44* stack, uint32_t* depth) {
  const uint32_t count = *depth;
  if (count >= kMtxStackDepth) {
    return;
  }
  CopyMtx(&stack[count], mtx);
  ++*depth;
}

// The current matrix popped off its stack (an empty stack leaves it).
void PopMtx(mlMtx44* mtx, const mlMtx44* stack, uint32_t* depth) {
  if (*depth == 0) {
    return;
  }
  --*depth;
  CopyMtx(mtx, &stack[*depth]);
}

// A vertex buffer node drawn from CPU vertex data, which each instance keeps a copy of.
ndVertexBuffer_s* UserPointerVertexBuffer(ndGroup_s* node) {
  if (node->type != kNodeVertexBuffer) {
    return nullptr;
  }
  ndVertexBuffer_s* buffer = reinterpret_cast<ndVertexBuffer_s*>(node);
  return buffer->isDynamic != 0 ? buffer : nullptr;
}

// The bytes of a vertex buffer node's CPU vertices. The console's were its first stream (streamLists->size); natively
// they are the record's vertices, the installed elements interleaved as floats (ndVertexBuffer_s).
uint32_t CpuVertexBytes(const ndVertexBuffer_s* buffer) {
  return static_cast<uint32_t>(buffer->numVerticesPerStream) * buffer->vertexStride;
}

}  // namespace

// The bounded threads' draw workspaces (Me_5, 0x82BEBC78, one of 2552 bytes per thread).
scenegraphDrawStaticWorkspace_s* scenegraphDrawGetWorkspaceOfThread(uint32_t thread) {
  static scenegraphDrawStaticWorkspace_s* const workspaces = NewArray<scenegraphDrawStaticWorkspace_s>(kDrawWorkspaceCount);
  return &workspaces[thread];
}

scenegraphDrawStaticWorkspace_s* scenegraphDrawGetWorkspace() {
  return scenegraphDrawGetWorkspaceOfThread(ml::mlThreadId());
}

// scenegraphDrawTraversalStateInitialise(state): a traversal state cleared, its fur layer step 1 and its time 0.
void scenegraphDrawTraversalStateInitialise(scenegraphDrawTraversalState_s* state) {
  state->passMask = 0;
  state->frameCounter = 0;
  state->shaderContextIndex = 0;
  state->elapsedSecs = 0.0f;
  state->furLayerJump = kInitialFurLayerJump;
  state->maxExportIndex = 0;
  state->curVertexShaderTargetPtr = nullptr;
  state->curVertexShaderSourcePtr = nullptr;
  state->exportStreamIndex = 0;
  state->skipChildrenFlag = 0;
  state->enableTessellation = 0;
  state->curDoubleBufferRenderableIdx = 0;
}
DETIP_NATIVE(sub_82272F48, scenegraphDrawTraversalStateInitialise);

// scenegraphDrawInvalidateState(): the thread's cached draw state marked as no longer valid.
void scenegraphDrawInvalidateState() {
  scenegraphDrawGetWorkspace()->isStateValid = 0;
}
DETIP_NATIVE(sub_82273EC0, scenegraphDrawInvalidateState);

// scenegraphFindTessellationParamsRegister(sg): the register of the scene graph's vertex shader constant whose
// semantic is the tessellation parameters, -1 without one.
int32_t scenegraphFindTessellationParamsRegister(const dbScenegraph_s* sg) {
  const int32_t count = sg->customVsConstListSize;
  if (!(count > 0)) {
    return -1;
  }
  const dbCustomShaderConst_s* constants = sg->customVsConstList;
  for (int32_t i = 0; i < count; ++i) {
    if (constants[i].semantic == kSemanticTessellationParams) {
      return constants[i].reg;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_82273F00, scenegraphFindTessellationParamsRegister);

// scenegraphDrawPushViewMtx(): the view matrix pushed.
void scenegraphDrawPushViewMtx() {
  scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  PushMtx(&ws->view, ws->viewMtxStack, &ws->viewMtxStackSize);
}
DETIP_NATIVE(sub_82273F50, scenegraphDrawPushViewMtx);

// scenegraphDrawPopViewMtx(): the view matrix popped.
void scenegraphDrawPopViewMtx() {
  scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  PopMtx(&ws->view, ws->viewMtxStack, &ws->viewMtxStackSize);
}
DETIP_NATIVE(sub_82274010, scenegraphDrawPopViewMtx);

// scenegraphDrawPushProjMtx(): the projection matrix pushed.
void scenegraphDrawPushProjMtx() {
  scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  PushMtx(&ws->projection, ws->projMtxStack, &ws->projMtxStackSize);
}
DETIP_NATIVE(sub_822740D0, scenegraphDrawPushProjMtx);

// scenegraphDrawPopProjMtx(): the projection matrix popped.
void scenegraphDrawPopProjMtx() {
  scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  PopMtx(&ws->projection, ws->projMtxStack, &ws->projMtxStackSize);
}
DETIP_NATIVE(sub_82274190, scenegraphDrawPopProjMtx);

// scenegraphDrawGetVertexBuffer(index): the thread's vertex buffer index.
scenegraphBuffer_s* scenegraphDrawGetVertexBuffer(uint32_t index) {
  return scenegraphDrawGetWorkspace()->vertexBufferList + index;
}
DETIP_NATIVE(sub_822745C0, scenegraphDrawGetVertexBuffer);

// scenegraphDrawGetIndexBuffer(index): the thread's index buffer index, null without an index buffer table.
scenegraphBuffer_s* scenegraphDrawGetIndexBuffer(uint32_t index) {
  scenegraphBuffer_s* buffers = scenegraphDrawGetWorkspace()->indexBufferList;
  if (buffers == nullptr) {
    return nullptr;
  }
  return buffers + index;
}
DETIP_NATIVE(sub_82274610, scenegraphDrawGetIndexBuffer);

// scenegraphDrawGetDoesDrawModeUseShaderParams(node): whether a shader params node runs in the thread's draw mode: in
// every mode up to the shadow pass but the last pass, and in the shadow pass only for a node with flag 1 or 8.
int32_t scenegraphDrawGetDoesDrawModeUseShaderParams(const ndShaderParams_s* node) {
  const uint32_t mode = static_cast<uint32_t>(scenegraphDrawGetWorkspace()->drawMode);
  if (mode > kDrawModeShadow || mode == kDrawModeLastPass) {
    return 0;
  }
  if (mode != kDrawModeShadow) {
    return 1;
  }
  return (node->flags & kShaderParamsShadowFlags) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82274678, scenegraphDrawGetDoesDrawModeUseShaderParams);

// scenegraphDrawModeUsesShadowBuffer(): whether the thread's draw mode receives shadows (modes 1, 2, 5 and 6).
int32_t scenegraphDrawModeUsesShadowBuffer() {
  switch (scenegraphDrawGetWorkspace()->drawMode) {
    case 1:
    case 2:
    case 5:
    case 6:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82274750, scenegraphDrawModeUsesShadowBuffer);

// scenegraphDrawGetHwCullBits(): the cull bits of the thread's cull mode: 2 for back faces, 6 for front faces, else 0.
uint32_t scenegraphDrawGetHwCullBits() {
  const int32_t cullMode = scenegraphDrawGetWorkspace()->cullMode;
  if (cullMode == kCullModeBack) {
    return kHwCullBitsBack;
  }
  return cullMode == kCullModeFront ? kHwCullBitsFront : 0;
}
DETIP_NATIVE(sub_822747E0, scenegraphDrawGetHwCullBits);

// scenegraphDrawGetBasisMtxScale(): the mean length of the basis matrix's three columns.
float scenegraphDrawGetBasisMtxScale() {
  const mlMtx44& m = scenegraphDrawGetWorkspace()->basis;
  const auto length = [&m](int column) { return ml::Length({m.m[0][column], m.m[1][column], m.m[2][column]}); };
  return (length(0) + length(1) + length(2)) * kOneThird;
}
DETIP_NATIVE(sub_82274858, scenegraphDrawGetBasisMtxScale);

// scenegraphDrawIsFurEnabled(): whether fur is on for the thread with at least one shell.
int32_t scenegraphDrawIsFurEnabled() {
  const scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  if (ws->isFurEnabled == 0) {
    return 0;
  }
  return ws->isFurEnabledCount > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82274900, scenegraphDrawIsFurEnabled);

// scenegraphDrawCalculateFurLOD(sg, pos, eye, camera, viewport, distance, aspect, fov): how much fur a model shows,
// left in the thread's workspace. None (isFurEnabled 0) for a model whose draw nodes have none, one behind the camera or
// off the screen; else the shells by the share of the screen the sphere of its proximity radius (distance) covers: 16
// from 16/84 of it, 84 times the share below, none under 4. A model within 130 units of the eye keeps at least 8.
void scenegraphDrawCalculateFurLOD(const dbScenegraph_s* sg, const ml::mlVec* pos, const ml::mlVec* eye, const void* camera, const void* viewport, float distance, float aspect, float fov) {
  scenegraphDrawStaticWorkspace_s& workspace = *scenegraphDrawGetWorkspace();
  if (sg->sgRoot == nullptr || (sg->sgRoot->passMask & kPassMaskFur) == 0) {
    workspace.isFurEnabled = 0;
    return;
  }
  workspace.isFurEnabled = 1;
  const mlMtx44& view = *static_cast<const mlMtx44*>(camera);
  const mlVec centre = TransformPoint(*pos, view);
  ml::mlVec2 max;
  ml::mlVec2 min;
  int32_t shells = 0;
  if (!(centre.z > kFurBehindCamera) && fx::supportProjectSphereToScreenRect(static_cast<const cam::camViewport_s*>(viewport), &max, &min, &centre, distance, aspect, fov) != 0) {
    const video::videoParams_s& params = *video::videoMainGetParams();
    float share = ((max.y - min.y) * (max.x - min.x)) / static_cast<float>(params.width * params.height);
    // The Fur LOD Distance option (render_quality.h): a model keeps its shells as far as that many times the distance,
    // the share of the screen growing as the square; 0 gives every model on the screen all of its shells.
    if (const float furLod = render::quality::FurLodDistance(); furLod <= 0.0f) {
      share = kFurFullShare;
    } else if (furLod != 1.0f) {
      share *= furLod * furLod;
    }
    shells = share >= kFurFullShare ? kFurMostShells : static_cast<int32_t>(share * kFurShellsPerScreen);
    workspace.furLayerJump = shells;
  }
  if (shells < kFurFewestShells) {
    workspace.isFurEnabled = 0;
  }
  if (workspace.isFurEnabled == 0 || workspace.furLayerJump < kFurNearShells) {
    if (DistanceSq(*pos, *eye) < kFurNearDistanceSq) {
      workspace.isFurEnabled = 1;
      workspace.furLayerJump = kFurNearShells;
    }
  }
}
DETIP_NATIVE(sub_822742F8, scenegraphDrawCalculateFurLOD);

// scenegraphDrawSetCameraPosition(position): the thread's camera position.
void scenegraphDrawSetCameraPosition(const mlVec* position) {
  scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  ws->cameraPosition = *position;
}
DETIP_NATIVE(sub_82274978, scenegraphDrawSetCameraPosition);

// scenegraphDrawSetBasisMtx(mtx, inverse): the thread's basis matrix and its inverse (worked out when not given).
void scenegraphDrawSetBasisMtx(const mlMtx44* mtx, const mlMtx44* inverse) {
  scenegraphDrawStaticWorkspace_s* ws = scenegraphDrawGetWorkspace();
  CopyMtx(&ws->basis, mtx);
  if (inverse != nullptr) {
    CopyMtx(&ws->invBasis, inverse);
    return;
  }
  d3dx::D3DXMatrixInverse(&ws->invBasis, nullptr, &ws->basis);
}
DETIP_NATIVE(sub_822749D8, scenegraphDrawSetBasisMtx);

// scenegraphDrawSetViewMtx(mtx): the thread's view matrix.
void scenegraphDrawSetViewMtx(const mlMtx44* mtx) {
  CopyMtx(&scenegraphDrawGetWorkspace()->view, mtx);
}
DETIP_NATIVE(sub_82274A98, scenegraphDrawSetViewMtx);

// scenegraphDrawSetProjectionMtx(mtx): the thread's projection matrix.
void scenegraphDrawSetProjectionMtx(const mlMtx44* mtx) {
  CopyMtx(&scenegraphDrawGetWorkspace()->projection, mtx);
}
DETIP_NATIVE(sub_82274AF8, scenegraphDrawSetProjectionMtx);

// scenegraphDrawSetProjectionDrawModeMtx(mtx): the thread's projection matrix of the draw mode.
void scenegraphDrawSetProjectionDrawModeMtx(const mlMtx44* mtx) {
  CopyMtx(&scenegraphDrawGetWorkspace()->projDrawModeMtx, mtx);
}
DETIP_NATIVE(sub_82274C30, scenegraphDrawSetProjectionDrawModeMtx);

// scenegraphDrawSetCullMode(cullMode): the thread's cull mode.
void scenegraphDrawSetCullMode(int32_t cullMode) {
  scenegraphDrawGetWorkspace()->cullMode = cullMode;
}
DETIP_NATIVE(sub_82274B58, scenegraphDrawSetCullMode);

// scenegraphDrawSetDrawMode(drawMode): the thread's draw mode.
void scenegraphDrawSetDrawMode(int32_t drawMode) {
  scenegraphDrawGetWorkspace()->drawMode = drawMode;
}
DETIP_NATIVE(sub_82274BA0, scenegraphDrawSetDrawMode);

// scenegraphDrawSetEnableViewProjection(enable): whether the thread's draws set the view projection.
void scenegraphDrawSetEnableViewProjection(int32_t enable) {
  scenegraphDrawGetWorkspace()->enableViewProjectionSetting = enable;
}
DETIP_NATIVE(sub_82274BE8, scenegraphDrawSetEnableViewProjection);

// scenegraphDrawSetShadowBufferIndex(index): the shadow buffer the thread's draws receive from.
void scenegraphDrawSetShadowBufferIndex(int32_t index) {
  scenegraphDrawGetWorkspace()->curShadowBuffer = index;
}
DETIP_NATIVE(sub_82274D60, scenegraphDrawSetShadowBufferIndex);

// scenegraphDrawSetShadowReceivingStrength(strength): how strongly the thread's draws receive shadows.
void scenegraphDrawSetShadowReceivingStrength(float strength) {
  scenegraphDrawGetWorkspace()->shadowReceivingStrength = strength;
}
DETIP_NATIVE(sub_82274DA8, scenegraphDrawSetShadowReceivingStrength);

// scenegraphFillNodeTable(node, table): every node of the tree, children first, entered in the table at its index.
void scenegraphFillNodeTable(ndGroup_s* node, Ptr<ndGroup_s>* table) {
  for (; node != nullptr; node = node->sibling) {
    if (node->child != nullptr) {
      scenegraphFillNodeTable(node->child, table);
    }
    table[node->id] = node;
  }
}
DETIP_NATIVE(sub_82274DF0, scenegraphFillNodeTable);

// scenegraphLayoutUserPointerVertexData(node, offsets, size): each vertex buffer node with CPU vertex data given the
// next offset (entered in offsets at its index when there is a table), the running size grown by its CPU vertices.
void scenegraphLayoutUserPointerVertexData(ndGroup_s* node, uint32_t* offsets, uint32_t* size) {
  for (; node != nullptr; node = node->sibling) {
    if (const ndVertexBuffer_s* buffer = UserPointerVertexBuffer(node)) {
      if (offsets != nullptr) {
        offsets[node->id] = *size;
      }
      *size += CpuVertexBytes(buffer);
    }
    if (node->child != nullptr) {
      scenegraphLayoutUserPointerVertexData(node->child, offsets, size);
    }
  }
}
DETIP_NATIVE(sub_82274E50, scenegraphLayoutUserPointerVertexData);

// scenegraphCopyUserPointerVertexData(node, destination, offsets): each vertex buffer node's CPU vertex data copied to
// its offset in destination.
void scenegraphCopyUserPointerVertexData(ndGroup_s* node, uint8_t* destination, const uint32_t* offsets) {
  for (; node != nullptr; node = node->sibling) {
    if (const ndVertexBuffer_s* buffer = UserPointerVertexBuffer(node)) {
      const uint32_t size = CpuVertexBytes(buffer);
      const uint8_t* data = reinterpret_cast<const uint8_t*>(buffer->vertices.get());
      uint8_t* dst = destination + offsets[node->id];
      if (size != 0 && dst != data) {
        std::memcpy(dst, data, size);
      }
    }
    if (node->child != nullptr) {
      scenegraphCopyUserPointerVertexData(node->child, destination, offsets);
    }
  }
}
DETIP_NATIVE(sub_82274ED8, scenegraphCopyUserPointerVertexData);

namespace {

// A shader constant semantic by its name (72 byte entries in the guest: the name in 64 bytes, then the semantic).
struct SemanticName {
  const char* name;
  int32_t semantic;
};

// The vertex shader constants' semantics (0x820E90C0).
constexpr SemanticName kVertexSemantics[] = {
    {"viewposition", 0}, {"directionallightdir", 1}, {"textureprojectionmtx", 2}, {"normalisedtime", 3}, {"viewmtx", 4}, {"projmtx", 5},
    {"grassparams", 6}, {"modeldiffusecolour", 7}, {"modelbasismatrix", 8}, {"outerfrustumprojmtx", 9}, {"innerfrustumprojmtx", 10},
    {"invmodelbasismatrix", 11}, {"pointlight1positionws", 12}, {"pointlight2positionws", 13}, {"pointlight3positionws", 14},
    {"pointlight4positionws", 15}, {"tessellationparams", 16},
};

// The pixel shader constants' semantics (0x820E9588).
constexpr SemanticName kPixelSemantics[] = {
    {"solidcolour", 0}, {"textureblend", 1}, {"unitlightposition", 2}, {"unitlightdiffuse", 3}, {"unitgloballightdirection", 4},
    {"unitgloballightdirectionws", 5}, {"modeldiffusecolour", 6}, {"unitviewdirection", 7}, {"unitviewdirectionws", 8}, {"viewpositionws", 9},
    {"pointlight1colour", 10}, {"pointlight1position", 11}, {"pointlight1positionws", 12}, {"pointlight2colour", 13}, {"pointlight2position", 14},
    {"pointlight2positionws", 15}, {"pointlight3colour", 27}, {"pointlight3position", 28}, {"pointlight3positionws", 29}, {"pointlight4colour", 30},
    {"pointlight4position", 31}, {"pointlight4positionws", 32}, {"shadowmappingparams", 16}, {"coldispoffset", 17}, {"coldispgain", 18},
    {"coldispvelvetgain", 19}, {"outershadowbufferfocusptws", 20}, {"parallaxscalebias", 21}, {"grayscaleremappingparams", 22},
    {"shadowbufferztrans", 23}, {"innershadowbufferztrans", 24}, {"outershadowbufferztrans", 25}, {"cubeztransformarray", 26},
    {"perturbationscale", 33}, {"uvscaleoffset", 34}, {"spotcubesecondarymtx", 35}, {"extradirectional", 36}, {"grayscalesolidcutoff", 37},
    {"dualspotshadowbufferztrans1", 38}, {"dualspotshadowbufferztrans2", 39},
};

static_assert(std::size(kVertexSemantics) == 17 && std::size(kPixelSemantics) == 40);

// Each constant of a table whose name is in the semantic table takes that entry's semantic (every entry is compared; a
// later match wins). The count is read again each time round, as the original reads it.
template <size_t N>
void FindSemantics(const Ptr<dbCustomShaderConst_s>& table, const int32_t& count, const SemanticName (&semantics)[N]) {
  for (int32_t i = 0; i < count; ++i) {
    for (const SemanticName& entry : semantics) {
      dbCustomShaderConst_s& constant = table[i];
      if (gl::glStringCompare(constant.name, entry.name) == 0) {
        constant.semantic = entry.semantic;
      }
    }
  }
}

}  // namespace

// scenegraphDrawInitModel(sg): the scene graph's vertex buffer, index buffer and vertex declaration tables laid out in
// one allocation, every node's init run, and each shader constant's semantic found by its name. A scene graph with no
// tables gets no allocation and stops there.
void scenegraphDrawInitModel(dbScenegraph_s* sg) {
  dbScenegraphInitStruct_s context;
  gl::glMemClear1(&context, 0, sizeof(context));
  const uint32_t vertexBuffers = static_cast<uint32_t>(sg->vertexBufferListSize);
  const uint32_t indexBuffers = static_cast<uint32_t>(sg->indexBufferListSize);
  const uint32_t declarations = static_cast<uint32_t>(sg->vertexDeclarationListSize);
  const uint32_t size = (vertexBuffers + indexBuffers) * sizeof(scenegraphBuffer_s) + declarations * sizeof(Ptr<gpu::D3DVertexDeclaration>);
  if (size == 0) {
    sg->gamesideAllocationPtr = nullptr;
    return;
  }
  uint8_t* cursor = static_cast<uint8_t*>(gl::glMemAlloc(size));
  sg->gamesideAllocationPtr = cursor;
  if (sg->vertexBufferListSize != 0) {
    sg->vertexBufferList = reinterpret_cast<scenegraphBuffer_s*>(cursor);
    cursor += static_cast<uint32_t>(sg->vertexBufferListSize) * sizeof(scenegraphBuffer_s);
  }
  if (sg->indexBufferListSize != 0) {
    sg->indexBufferList = reinterpret_cast<scenegraphBuffer_s*>(cursor);
    cursor += static_cast<uint32_t>(sg->indexBufferListSize) * sizeof(scenegraphBuffer_s);
  }
  if (sg->vertexDeclarationListSize != 0) {
    sg->vertexDeclarationList = reinterpret_cast<Ptr<gpu::D3DVertexDeclaration>*>(cursor);
  }
  meRecursiveInit(sg->sgRoot, sg, &context);
  FindSemantics(sg->customVsConstList, sg->customVsConstListSize, kVertexSemantics);
  FindSemantics(sg->customPsConstList, sg->customPsConstListSize, kPixelSemantics);
}
DETIP_NATIVE(sub_82272F90, scenegraphDrawInitModel);

// meRecursiveInit(node, sg, context): each node of the tree has its type's init run, then its children's.
void meRecursiveInit(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context) {
  for (; node != nullptr; node = node->sibling) {
    scenegraphDrawGetNodeFuncTable(node->type)->init(node, sg, context);
    if (node->child != nullptr) {
      meRecursiveInit(node->child, sg, context);
    }
  }
}
DETIP_NATIVE(sub_82274F80, meRecursiveInit);

// meRecursiveRelease(node): each node of the tree has its type's release run, then its children's.
void meRecursiveRelease(ndGroup_s* node) {
  for (; node != nullptr; node = node->sibling) {
    scenegraphDrawGetNodeFuncTable(node->type)->release(node);
    if (node->child != nullptr) {
      meRecursiveRelease(node->child);
    }
  }
}
DETIP_NATIVE(sub_82274FF0, meRecursiveRelease);

// scenegraphDrawNodes_ndVertexBuffer_Relocate(node, delta, table): the vertex buffer node's header pointers (parent,
// sibling, child) moved by delta unless null and its stream list moved always. On the console each stream's data was
// then turned from a memory table lookup into its GPU data; natively the vertices are the record's own CPU elements
// and targets, moved with it, and the table is not read.
void scenegraphDrawNodes_ndVertexBuffer_Relocate(ndGroup_s* node, int32_t delta, [[maybe_unused]] void* table) {
  ndVertexBuffer_s* buffer = reinterpret_cast<ndVertexBuffer_s*>(node);
  RelocatePointer(node->parent, delta);
  RelocatePointer(node->sibling, delta);
  RelocatePointer(node->child, delta);
  buffer->streamLists = reinterpret_cast<ndVertexBufferStream_s*>(reinterpret_cast<uint8_t*>(buffer->streamLists.get()) + delta);
  RelocatePointer(buffer->elements, delta);
  RelocatePointer(buffer->vertices, delta);
  RelocatePointer(buffer->targets, delta);
}
DETIP_NATIVE(sub_822723D8, scenegraphDrawNodes_ndVertexBuffer_Relocate);

}  // namespace detip::native::scenegraph
