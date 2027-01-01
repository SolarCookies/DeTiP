// scene_visibility, native: the scene's visibility tests (the table the pinata game fills with the A* checks) and its
// serialiser, and the scene graph draw node callbacks stage 1 keeps in this file (declared in
// game/scenegraph/scenegraph_draw_nodes.h): the geometry, fur geometry, rigid index and shader params nodes' relocation
// by the load delta, and the pixel shader node's init and render. The nodes are the model loader's native records
// (scenegraph_types.h); the GPU side of a node is the renderer's.

#include "game/db/db.h"
#include "game/scene/scene_misc.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_draw_nodes.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The names sceneVisibilityStaticWorkspace_Serialise gives the tests, in its order.
constexpr const char* kNameCheck = "checkFn";
constexpr const char* kNameCheckEx = "checkExFn";
constexpr const char* kNameCheckWithExclusions = "checkWithExclusionsFn";
constexpr const char* kNameCheckFromAvatar = "checkFromAvatarFn";
constexpr const char* kNameCheckFromNode = "checkFromNodeFn";
constexpr const char* kNameCheckCylinder = "checkCylinderVisibileFn";

}  // namespace

// sceneVisibilityGetStaticWorkspace(): the scene's visibility tests, made cleared on first use as the guest's table
// starts cleared.
sceneVisibilityStaticWorkspace_s* sceneVisibilityGetStaticWorkspace() {
  static sceneVisibilityStaticWorkspace_s* const workspace = New<sceneVisibilityStaticWorkspace_s>();
  return workspace;
}

// sceneVisibilityStaticWorkspace_Serialise(stream, workspace): the six tests, each a function pointer. Always 1.
//
// None of the tests is among the functions a save may point to (serialise_functionaddress.cpp), so a save never holds
// this structure: its serialiser is only in the structure type table. Writing one that holds a test stops the program,
// as every function pointer without a guest address does.
int32_t sceneVisibilityStaticWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneVisibilityStaticWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneVisibilityStaticWorkspace_s));
  serialise::RWFunction(stream, &workspace->checkFn, kNameCheck);
  serialise::RWFunction(stream, &workspace->checkExFn, kNameCheckEx);
  serialise::RWFunction(stream, &workspace->checkWithExclusionsFn, kNameCheckWithExclusions);
  serialise::RWFunction(stream, &workspace->checkFromAvatarFn, kNameCheckFromAvatar);
  serialise::RWFunction(stream, &workspace->checkFromNodeFn, kNameCheckFromNode);
  serialise::RWFunction(stream, &workspace->checkCylinderVisibileFn, kNameCheckCylinder);
  return 1;
}
DETIP_NATIVE(sub_82270718, sceneVisibilityStaticWorkspace_Serialise);

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

namespace {

// The node header's three pointers relocated, parent, sibling and child, as every draw node starts.
void RelocateHeader(ndGroup_s* node, int32_t delta) {
  RelocatePointer(node->parent, delta);
  RelocatePointer(node->sibling, delta);
  RelocatePointer(node->child, delta);
}

// A geometry node's index lists relocated: its own list and each level of detail's. On the console these were memory
// table lookups of the model's GPU data; natively they are the record's own CPU lists, so a block moved by delta moves
// them with it.
void RelocateIndexLists(ndGeometry_s* geometry, int32_t delta) {
  RelocatePointer(geometry->indices, delta);
  for (ndGeometryLod_s& lod : geometry->lods) {
    RelocatePointer(lod.indices, delta);
  }
}

}  // namespace

// scenegraphDrawNodes_ndFurGeometry_Relocate(node, delta, table): the fur geometry node's pointers relocated, its index
// lists with them. The table is not read natively (the index lists are the record's own).
void scenegraphDrawNodes_ndFurGeometry_Relocate(ndGroup_s* node, int32_t delta, [[maybe_unused]] void* table) {
  RelocateHeader(node, delta);
  RelocateIndexLists(&reinterpret_cast<ndFurGeometry_s*>(node)->geometry, delta);
}
DETIP_NATIVE(sub_82270818, scenegraphDrawNodes_ndFurGeometry_Relocate);

// scenegraphDrawNodes_ndGeometry_Relocate(node, delta, table): as the fur geometry's.
void scenegraphDrawNodes_ndGeometry_Relocate(ndGroup_s* node, int32_t delta, [[maybe_unused]] void* table) {
  RelocateHeader(node, delta);
  RelocateIndexLists(reinterpret_cast<ndGeometry_s*>(node), delta);
}
DETIP_NATIVE(sub_822712C8, scenegraphDrawNodes_ndGeometry_Relocate);

// scenegraphDrawNodes_ndPixelShader_Init(node, sg, context): on the console every shader of the node got a D3D header
// over its microcode. Natively a technique is the material table's hash (ndPixelShader_s.techniques), which the
// renderer looks its material up by (docs/native_renderer.md 3.3, Materials), so there is nothing to make.
void scenegraphDrawNodes_ndPixelShader_Init([[maybe_unused]] ndGroup_s* node, [[maybe_unused]] const dbScenegraph_s* sg, [[maybe_unused]] dbScenegraphInitStruct_s* context) {}
DETIP_NATIVE(sub_82271800, scenegraphDrawNodes_ndPixelShader_Init);

// scenegraphDrawNodes_ndPixelShader_Render(node, inst, state): on the console the shader of the traversal's shader
// context set on the device (none in the shadow pass unless the node draws into shadows, flag 1). Natively the
// renderer's model walk binds the technique's material (docs/native_renderer.md 3.5), so nothing is set here.
void scenegraphDrawNodes_ndPixelShader_Render([[maybe_unused]] ndGroup_s* node, [[maybe_unused]] scenegraphInst_s* inst, [[maybe_unused]] scenegraphDrawTraversalState_s* state) {}
DETIP_NATIVE(sub_82271880, scenegraphDrawNodes_ndPixelShader_Render);

// scenegraphDrawNodes_ndRigidIndex_Relocate(node, delta, table): the header and the bone palette (always) relocated.
// The table is not read.
void scenegraphDrawNodes_ndRigidIndex_Relocate(ndGroup_s* node, int32_t delta, [[maybe_unused]] void* table) {
  ndRigidIndex_s* rigid = reinterpret_cast<ndRigidIndex_s*>(node);
  RelocateHeader(node, delta);
  RelocatePointer(rigid->joints, delta);
}
DETIP_NATIVE(sub_82271908, scenegraphDrawNodes_ndRigidIndex_Relocate);

// scenegraphDrawNodes_ndShaderParams_Relocate(node, delta, table): the header, the layers and the colour
// displacement and, with flag 0x2, the unique UV sets relocated. The table is not read.
void scenegraphDrawNodes_ndShaderParams_Relocate(ndGroup_s* node, int32_t delta, [[maybe_unused]] void* table) {
  ndShaderParams_s* params = reinterpret_cast<ndShaderParams_s*>(node);
  RelocateHeader(node, delta);
  RelocatePointer(params->layer, delta);
  RelocatePointer(params->colourDisplacement, delta);
  if ((params->flags & 0x2) == 0) {
    return;
  }
  RelocatePointer(params->uniqueUVSetList, delta);
}
DETIP_NATIVE(sub_82271C80, scenegraphDrawNodes_ndShaderParams_Relocate);

}  // namespace detip::native::scenegraph
