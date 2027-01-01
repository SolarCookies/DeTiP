// scenegraph_nodes, native: the draw node function table (scenegraphDrawNodeFuncTable_820E9040, 16 bytes a type on the
// console: relocate, init, release, render) and the node inits that keep the scene graph's game side books.
//
// On the console a node's init made its GPU side (a vertex buffer node's stream headers, a geometry node's index buffer
// headers, a vertex shader node's declaration and registered shaders) in the tables scenegraphDrawInitModel lays out,
// numbering each in the context as it went. Natively the GPU side is the renderer's (docs/native_renderer.md 3.5: init
// binds a node to its model's primitive, material and texture slots), so the inits here only number what they number
// on the console, in the same order, which the records keep (a stream's bufferIndex, a geometry node's index buffers, a
// vertex shader node's declaration). Every release is the console's nullsub, but for the nodes whose meshes the model
// walk made (scenegraph_render.cpp), which let them go. The renders are that walk, which goes down the nodes itself, so
// each here is one that does nothing.

#include <iterator>

#include "core/native.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_draw_nodes.h"

namespace detip::native::scenegraph {

namespace {

// ndVertexShader_s.flags: the node has no declaration of its own (its init only counts one).
constexpr uint16_t kVertexShaderFlagNoDeclaration = 0x4000;

// The console's nullsub_1 (0x8249E9D0), the relocate, init, release or render of a type that has none.
void NoRelocate(ndGroup_s*, int32_t, void*) {}
void NoInit(ndGroup_s*, const dbScenegraph_s*, dbScenegraphInitStruct_s*) {}
void NoRelease(ndGroup_s*) {}

// A render the model walk does itself (scenegraph_render.cpp, scenegraphDrawRender).
void RendererRender(ndGroup_s*, scenegraphInst_s*, scenegraphDrawTraversalState_s*) {}

// The group node's relocation (0x822717C0): its header's pointers moved by delta.
void GroupRelocate(ndGroup_s* node, int32_t delta, [[maybe_unused]] void* table) {
  RelocatePointer(node->parent, delta);
  RelocatePointer(node->sibling, delta);
  RelocatePointer(node->child, delta);
}

// The first vertex buffer node above a node (its parent, the parent's parent and so on), null for none.
const ndVertexBuffer_s* VertexBufferAbove(const ndGroup_s* node) {
  for (const ndGroup_s* parent = node->parent; parent != nullptr; parent = parent->parent) {
    if (parent->type == kNodeVertexBuffer) {
      return reinterpret_cast<const ndVertexBuffer_s*>(parent);
    }
  }
  return nullptr;
}

// The table as the image holds it (0x820E9040), by node type.
const scenegraphDrawNodeFuncTable kNodeFuncTable[kNodeTypeCount] = {
    {&GroupRelocate, &NoInit, &NoRelease, &RendererRender},                                                                          // group
    {&NoRelocate, &scenegraphDrawNodes_ndVertexShader_Init, &NoRelease, &RendererRender},                                           // vertex shader
    {&scenegraphDrawNodes_ndVertexBuffer_Relocate, &scenegraphDrawNodes_ndVertexBuffer_Init, &scenegraphDrawNodes_ReleaseMeshes, &RendererRender},         // vertex buffer
    {&NoRelocate, &scenegraphDrawNodes_ndPixelShader_Init, &NoRelease, &scenegraphDrawNodes_ndPixelShader_Render},                  // pixel shader
    {&scenegraphDrawNodes_ndShaderParams_Relocate, &NoInit, &NoRelease, &RendererRender},                                           // shader params
    {&scenegraphDrawNodes_ndRigidIndex_Relocate, &NoInit, &NoRelease, &RendererRender},                                             // rigid index
    {&scenegraphDrawNodes_ndGeometry_Relocate, &scenegraphDrawNodes_ndGeometry_Init, &scenegraphDrawNodes_ReleaseMeshes, &RendererRender},                  // geometry
    {&scenegraphDrawNodes_ndFurGeometry_Relocate, &scenegraphDrawNodes_ndGeometry_Init, &scenegraphDrawNodes_ReleaseMeshes, &RendererRender},               // fur geometry
};

static_assert(std::size(kNodeFuncTable) == kNodeTypeCount);

}  // namespace

// scenegraphDrawGetNodeFuncTable(type): the functions of a draw node type (the console read the table inline).
const scenegraphDrawNodeFuncTable* scenegraphDrawGetNodeFuncTable(uint8_t type) {
  return &kNodeFuncTable[type];
}

// scenegraphDrawNodes_ndVertexShader_Init(node, sg, context): the node's vertex declaration numbered. A node with flag
// 0x4000 has none and only counts one; any other is given the next (the console built it from the node's flags and
// counts and bound each technique's shader to it, which natively is the renderer's from the technique's fetches).
void scenegraphDrawNodes_ndVertexShader_Init(ndGroup_s* node, [[maybe_unused]] const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context) {
  ndVertexShader_s* shader = reinterpret_cast<ndVertexShader_s*>(node);
  if ((shader->flags & kVertexShaderFlagNoDeclaration) == 0) {
    shader->declarationIndex = static_cast<uint16_t>(context->vertexDeclarationListSize);
  }
  ++context->vertexDeclarationListSize;
}
DETIP_NATIVE(sub_82272728, scenegraphDrawNodes_ndVertexShader_Init);

// scenegraphDrawNodes_ndVertexBuffer_Init(node, sg, context): each stream of the node given the next vertex buffer
// (the console filled that buffer's header over the stream's data).
void scenegraphDrawNodes_ndVertexBuffer_Init(ndGroup_s* node, [[maybe_unused]] const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context) {
  ndVertexBuffer_s* buffer = reinterpret_cast<ndVertexBuffer_s*>(node);
  for (uint32_t i = 0; i < buffer->numStreamLists; ++i) {
    buffer->streamLists[i].bufferIndex = static_cast<uint16_t>(context->vertexBufferListSize++);
  }
}
DETIP_NATIVE(sub_82272478, scenegraphDrawNodes_ndVertexBuffer_Init);

// scenegraphDrawNodes_ndGeometry_Init(node, sg, context): the next index buffer for the node's own list (given even
// when it has none, as the console does), then one for each level of detail with indices (kNoIndexBuffer for the
// others), and the stride and node index of the first vertex buffer node above it. The console read a null node there
// when there was none; natively both stay 0.
void scenegraphDrawNodes_ndGeometry_Init(ndGroup_s* node, [[maybe_unused]] const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context) {
  ndGeometry_s* geometry = reinterpret_cast<ndGeometry_s*>(node);
  geometry->indexBufferIndex = static_cast<uint16_t>(context->indexBufferListSize++);
  for (ndGeometryLod_s& lod : geometry->lods) {
    lod.indexBufferIndex = lod.numIndices != 0 ? static_cast<uint16_t>(context->indexBufferListSize++) : kNoIndexBuffer;
  }
  const ndVertexBuffer_s* buffer = VertexBufferAbove(node);
  if (buffer != nullptr && buffer->numStreamLists != 0) {
    geometry->vertexStride = buffer->streamLists[0].stride;
    geometry->vertexBufferNodeId = buffer->grp.id;
  }
}
DETIP_NATIVE(sub_822708B0, scenegraphDrawNodes_ndGeometry_Init);

}  // namespace detip::native::scenegraph
