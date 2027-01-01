#pragma once

// scenegraph, native: the functions of the scene graph code that have native versions, by the source file they mirror.
// Each is marked with its guest symbol where it is defined.
//
// The guest keeps a draw workspace per bounded thread in one global array (Me_5). Natively the array is one object in
// the native arena, made cleared on first use, as the guest's start cleared; each thread reaches its own through
// scenegraphDrawGetWorkspace.

#include <cstdint>

#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_isect.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"
#include "render/models/coat_look.h"
#include "render/models/glow_rule.h"
#include "render/models/pattern_look.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::anim {
struct animPose_s;
}  // namespace detip::native::anim

namespace detip::native::gpu {
struct D3DDevice;
}  // namespace detip::native::gpu

namespace detip::native::rendermanager {
struct rendermanagerGlobalState_s;
}  // namespace detip::native::rendermanager

namespace detip::native::scenegraph {

using ml::mlFrustum_s;

// The calling thread's draw workspace (Me_5[mlThreadId()], the guest's 0x82BEBC78, 2552 bytes per thread).
scenegraphDrawStaticWorkspace_s* scenegraphDrawGetWorkspace();
// The draw workspace of a given bounded thread (appMainInit copies the first into the others).
scenegraphDrawStaticWorkspace_s* scenegraphDrawGetWorkspaceOfThread(uint32_t thread);

// scenegraph_draw.cpp
void scenegraphDrawTraversalStateInitialise(scenegraphDrawTraversalState_s* state);
void scenegraphDrawInvalidateState();
int32_t scenegraphFindTessellationParamsRegister(const dbScenegraph_s* sg);
void scenegraphDrawPushViewMtx();
void scenegraphDrawPopViewMtx();
void scenegraphDrawPushProjMtx();
void scenegraphDrawPopProjMtx();
scenegraphBuffer_s* scenegraphDrawGetVertexBuffer(uint32_t index);
scenegraphBuffer_s* scenegraphDrawGetIndexBuffer(uint32_t index);
int32_t scenegraphDrawGetDoesDrawModeUseShaderParams(const ndShaderParams_s* node);
int32_t scenegraphDrawModeUsesShadowBuffer();
uint32_t scenegraphDrawGetHwCullBits();
float scenegraphDrawGetBasisMtxScale();
int32_t scenegraphDrawIsFurEnabled();
void scenegraphDrawSetCameraPosition(const mlVec* position);
void scenegraphDrawSetBasisMtx(const mlMtx44* mtx, const mlMtx44* inverse);
void scenegraphDrawSetViewMtx(const mlMtx44* mtx);
void scenegraphDrawSetProjectionMtx(const mlMtx44* mtx);
void scenegraphDrawSetProjectionDrawModeMtx(const mlMtx44* mtx);
void scenegraphDrawSetCullMode(int32_t cullMode);
void scenegraphDrawSetDrawMode(int32_t drawMode);
void scenegraphDrawSetEnableViewProjection(int32_t enable);
void scenegraphDrawSetShadowBufferIndex(int32_t index);
void scenegraphDrawSetShadowReceivingStrength(float strength);
void scenegraphFillNodeTable(ndGroup_s* node, Ptr<ndGroup_s>* table);
void scenegraphLayoutUserPointerVertexData(ndGroup_s* node, uint32_t* offsets, uint32_t* size);
void scenegraphCopyUserPointerVertexData(ndGroup_s* node, uint8_t* destination, const uint32_t* offsets);
void scenegraphDrawInitModel(dbScenegraph_s* sg);
void meRecursiveInit(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context);
void meRecursiveRelease(ndGroup_s* node);

// scenegraph_nodes.cpp: the draw node function table (0x820E9040, read inline by the console), by node type.
const scenegraphDrawNodeFuncTable* scenegraphDrawGetNodeFuncTable(uint8_t type);

// scenegraph_inst.cpp
int32_t scenegraphInstGetTextureMappingIndex(const scenegraphInst_s* inst, const char* name);
uint32_t scenegraphInstGetSolidColour(const scenegraphInst_s* inst);
void scenegraphInstGetBitPositionWorldSpace(const scenegraphInst_s* inst, int32_t bit, const mlMtx44* mtx, mlVec* out);
void scenegraphInstSetBitPositionWorldSpace(scenegraphInst_s* inst, int32_t bit, const mlMtx44* mtx, const mlVec* position);
float scenegraphInstGetTotalColourDisplacementBlendValue(const scenegraphInst_s* inst);
void scenegraphInstUpdateBit(scenegraphInst_s* inst, int32_t bit, mlMtx44* matrices);
int32_t meBlendShapeQsortComparison(const void* a, const void* b);
void scenegraphInstCullAndEnable(ndVisGroupAABB_s* node, scenegraphInst_s* inst, const uint8_t* switches, const mlFrustum_s* frustum);
void scenegraphInstConstructor(scenegraphInst_s* inst, const dbScenegraph_s* sg);
void meSetupGlobals(const dbScenegraph_s* sg);
void scenegraphInstDestructor(scenegraphInst_s* inst);
void scenegraphInstSortBlendshapes(scenegraphInst_s* inst, int32_t tick);
int32_t scenegraphInstColourDisplacement_Serialise(serialise::serialiseStream_s* stream, scenegraphInstColourDisplacement_s* displacement);
int32_t scenegraphInstBitParams_Serialise(serialise::serialiseStream_s* stream, scenegraphInstBitParams_s* bit);
int32_t scenegraphInstTextureTable_Serialise(serialise::serialiseStream_s* stream, scenegraphInstTextureTable_s* mapping);
int32_t scenegraphInst_Serialise(serialise::serialiseStream_s* stream, scenegraphInst_s* inst);

// scenegraph_visibility.cpp
void scenegraphInstEnableVisibleNodes(ndVisGroup_s* cullNode, scenegraphInst_s* inst, const uint8_t* switches);
void scenegraphInstCullTreeEnable(ndVisGroup_s* root, scenegraphInst_s* inst, const uint8_t* switches, const mlFrustum_s* frustum);
void scenegraphInstEnableShadowCasterNodes(ndVisGroup_s* root, scenegraphInst_s* inst, const uint8_t* switches, const mlFrustum_s* lightFrustum, const mlVec* lightDir, const mlFrustum_s* viewFrustum);
int32_t scenegraphVisibilityFindSwitchForNodeWithAABB(const dbScenegraph_s* sg, const scenegraphInst_s* inst, const mlVec* aabbMin, const mlVec* aabbMax);

// scenegraph_render.cpp: the fur physics prepass of a furry instance (sub_82273CF0, docs/re/fur.md 6): this tick's
// simulated hair tips, as compute work added with the device's records. `state` is the job's captured state; the
// original's viewer passes none, then the tick count and the active scene's clock stand in.
void scenegraphDrawFurPhysicsPrepass(const dbScenegraph_s* sg, scenegraphInst_s* inst, const anim::animPose_s* pose, const mlMtx44* basis, gpu::D3DDevice* device, const rendermanager::rendermanagerGlobalState_s* state);

// Native only (docs/native_deferred.md 11.10): a light of the deferred renderer's improved lighting the next model this
// thread draws brings with it (the cursor's wedges, each lighting the ground in its top's colour): at `position`,
// reaching `reach`, in `colour` (0 to 1). Nothing while Garden Lights is off; nothing reaches the simulation.
// `night_only`: it lights only the night's glow, not the day's scene.
void scenegraphDrawAddLight(const float (&position)[3], float reach, const float (&colour)[3], bool night_only);

// Native only (docs/native_deferred.md 11.15): whether the models this thread draws, until it is set again, are a
// pinata's (an animal's): the only ones that take Paper Light, and whose glow is their own colour. The garden's skinned
// props (paving, plants) skin like a pinata, so the renderer cannot tell them apart by their draws. The avatar draw sets it
// around an animal's model; nothing reaches the simulation.
void scenegraphDrawSetPinata(bool pinata);

// Native only (docs/native_deferred.md 11.25): the avatar the models this thread draws, until it is set again, belong to: a
// number of its own that stays the same from frame to frame, 0 for none. A glowing model's light is remembered by it while
// the model is off the view. The avatar draw sets it round its model; nothing reaches the simulation.
void scenegraphDrawSetInstanceKey(uint32_t key);

// Native only (docs/native_deferred.md 11.24): which emissive textures of the models this thread draws, until it is set
// again, are a glow (render/models/model_work.h GlowRule). The avatar draw sets it round a character's model; nothing
// reaches the simulation.
void scenegraphDrawSetGlowRule(render::models::GlowRule rule);

// Native only (docs/native_fabric_variants.md 4.6): the mod's look the models this thread draws, until it is set again,
// wear; an empty one for their own colours. The avatar draw sets it round a pinata's model; nothing reaches the simulation.
void scenegraphDrawSetLook(render::models::WornLook worn);

// Native only (docs/native_fabric_variants.md 16.3): the coats of a mod's material the models this thread draws, until it is
// set again, wear; null for none. Gives the ones worn until now, for the caller to put back. Nothing reaches the simulation.
render::models::WornCoats scenegraphDrawSetCoats(render::models::WornCoats coats);

// Native only (docs/native_sdl_raytracing.md 19): whether the models this thread draws, until it is set again, glow in
// their own colour (the cursor's tops): with Ray Traced Lights they are drawn glowing and light their surroundings as
// emitters. The cursor's draw sets it around its tops while Cursor Colour Glow is on; nothing reaches the simulation.
void scenegraphDrawSetGlow(bool glow);

}  // namespace detip::native::scenegraph
