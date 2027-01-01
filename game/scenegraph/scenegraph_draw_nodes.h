#pragma once

// scenegraph, native: the draw node callbacks (stage 1 game/scene/scene_visibility.cpp, game/scenegraph/scenegraph_draw.cpp
// and the node function table, scenegraph_nodes.cpp): a node's pointers moved by a load delta, and each node type's
// init, release and render. Their signatures are the node function table's (scenegraphDrawNodeFuncTable). The nodes
// are the native records of scenegraph_types.h.

#include <cstdint>
#include <type_traits>

#include "game/scenegraph/scenegraph_types.h"
#include "core/native_ptr.h"

namespace detip::native::scenegraph {

// A pointer moved by the load delta (in bytes), unless it is null.
template <typename T>
void RelocatePointer(Ptr<T>& pointer, int32_t delta) {
  if (pointer == nullptr) {
    return;
  }
  pointer = reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(const_cast<std::remove_const_t<T>*>(pointer.get())) + delta);
}

// scene_visibility.cpp
void scenegraphDrawNodes_ndFurGeometry_Relocate(ndGroup_s* node, int32_t delta, void* table);
void scenegraphDrawNodes_ndGeometry_Relocate(ndGroup_s* node, int32_t delta, void* table);
void scenegraphDrawNodes_ndPixelShader_Init(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context);
void scenegraphDrawNodes_ndPixelShader_Render(ndGroup_s* node, scenegraphInst_s* inst, scenegraphDrawTraversalState_s* state);
void scenegraphDrawNodes_ndRigidIndex_Relocate(ndGroup_s* node, int32_t delta, void* table);
void scenegraphDrawNodes_ndShaderParams_Relocate(ndGroup_s* node, int32_t delta, void* table);

// scenegraph_draw.cpp
void scenegraphDrawNodes_ndVertexBuffer_Relocate(ndGroup_s* node, int32_t delta, void* table);

// scenegraph_nodes.cpp
void scenegraphDrawNodes_ndVertexShader_Init(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context);
void scenegraphDrawNodes_ndVertexBuffer_Init(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context);
void scenegraphDrawNodes_ndGeometry_Init(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context);

// scenegraph_render.cpp: the release of a node the model walk made GPU meshes for, and of an instance whose membranes
// moved vertices it made GPU meshes for.
void scenegraphDrawNodes_ReleaseMeshes(ndGroup_s* node);
void scenegraphDrawInst_ReleaseMovedMeshes(const scenegraphInst_s* inst);

}  // namespace detip::native::scenegraph
