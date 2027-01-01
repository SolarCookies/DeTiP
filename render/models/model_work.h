#pragma once

// One model instance's draws in a pass (docs/native_renderer.md 3.5): the native scene graph's walk
// (game/scenegraph/scenegraph_render.cpp, scenegraphDrawRender) builds one ModelWork per instance it draws, as the old
// game's walker built its ModelWork (native/scene/model_work.h, ported here). Its draws name the model's meshes by
// BufferId (models/model_buffers.h) and its textures by TextureRef, so a record holds nothing of the game's memory and
// the render thread can record it a frame later.
//
// Every texture role and switch of the material table is drawn, in the opaque, the transparent and the shadow passes,
// lit by the sun with its dual shadow (draw mode 2) or by a room's point lights (draw modes 5 and 6, ModelRoomLights);
// not a tessellated surface's displacement (its control mesh draws).

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include "render/deferred/deferred_lighting.h"
#include "render/models/coat_look.h"
#include "render/models/glow_rule.h"
#include "render/models/model_materials.h"
#include "render/models/model_patterns.h"
#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::models {

// The faces a draw culls: the scene graph workspace's cull mode (0 counter clockwise faces are the front, 1 clockwise,
// the back faces culled either way), none for a double sided geometry node or any other mode.
enum class ModelCull : uint8_t { kNone, kBackCounterClockwiseFront, kBackClockwiseFront };

// How the vertex shader skins: not at all, by the palette's first bone, or by each vertex's bones and weights, whose
// indices are palette entries or the console's registers.
enum class ModelSkinning : uint32_t { kNone, kRigid, kWeighted, kWeightedDirect };

// The texture roles ModelPS reads, in its order (shaders/render_model.hlsl kRole*). Fur: the shell mask (slot 0), the
// root and tip colours, and the length map a second mask texture holds. Layers: up to two albedo layers, each with the
// other texture it is blended by.
enum class ModelRole : uint32_t { kAlbedo, kNormal, kRamp, kEnvCube, kUv1Multiply, kColourMultiply, kSpecularMask, kEmissive, kAlphaMask, kAlbedoMultiply, kAlbedoLayer, kRampMask, kFurMask, kFurRoot, kFurTip, kFurLength, kAlbedoLayer2, kLayerOther, kLayerOther2, kEnvMask, kCount };
constexpr uint32_t kModelRoles = uint32_t(ModelRole::kCount);

// The fragment slot of each role's texture, as shaders/render_model.hlsl names it (kRoleSlots): roles no material of the
// table has together share one (tests/model_slots_check.cpp). The environment cube has a slot of its own past these.
constexpr uint32_t kModelRoleSlots[kModelRoles] = {0, 1, 3, 10, 2, 2, 4, 2, 5, 6, 5, 5, 0, 1, 2, 4, 3, 7, 4, 5};

// The user clip planes a model draws with: the first four of the device's (the game uses one, the cursor ring's).
constexpr uint32_t kModelClipPlanes = 4;

// The bones of a palette the shader holds, the texture slots a shader params node fills, and the blend shape targets a
// draw is moved by at most.
constexpr uint32_t kMaxBones = 80;
constexpr uint32_t kModelTextures = 8;
constexpr uint32_t kMaxBlendTargets = 8;

// The colour displacement rows (docs/re/models.md 5.3): albedo * gain + offset, the velvet ramp times velvet_gain.
struct ColourDisplacement {
  float offset[4] = {};
  float gain[4] = {};
  float velvet_gain[4] = {};
  bool active = false;
};

// The blend shape targets a draw is moved by, the heaviest first: each target's deltas (a float3 a vertex) and weight.
struct BlendShapes {
  std::array<BufferId, kMaxBlendTargets> targets{};
  float weights[kMaxBlendTargets] = {};
  uint32_t count = 0;
};

// A draw's place in a fur (docs/re/fur.md 5): the offset along the normal, the base draw or a shell, the place from
// the root's to the tip's colour, and a shell's share of the way to the simulated tip (c5.y, k/16). Zero for other
// geometry.
struct FurDraw {
  float offset = 0.0f;
  float layer = 0.0f;  // -1 the base draw, 1 a shell
  float tip = 0.0f;
  float shell = 0.0f;
  // The Fur Style option's Masked (render_quality.h): a shell drawn opaque, each texel kept or cut by its alpha against
  // kFurMaskCutout, instead of blended over what is behind it.
  bool masked = false;
};

constexpr uint32_t kAlphaToMaskOn = 0x100;  // ModelDraw::alpha_to_mask, with the four pixels' offsets in the low byte

// A row that moves a UV set: u' (or v') = dot(uv, xy) + z.
struct UvRows {
  float u[4] = {1.0f, 0.0f, 0.0f, 0.0f};
  float v[4] = {0.0f, 1.0f, 0.0f, 0.0f};
};

// The device state a ModelWork may carry (ModelWork::device_state).
struct ModelDeviceState {
  bool on = false;
  StencilState stencil;
  uint8_t write_mask = kWriteAll;
  DepthState depth;
};

// One geometry node's draw: its mesh (the repacked vertices, a triangle list of 16 bit indices), its textures by the
// sampler slot its shader params node gave them, its pixel shader's material (the renderer's table outlives every
// record; null for a shadow caster without a pixel shader) and the state the nodes above it set.
// A glowing part of a draw's emissive geometry (docs/native_deferred.md 11.11): a separate piece of it, such as one bulb
// of a sign, where the improved lighting puts a light of its own. Its middle and size in the model's space, and samples
// of its vertices (their UV in the emissive texture's set and their normal), from which the light takes the colour the
// part shows in the texture's current frame.
struct GlowSample {
  float uv[2] = {};
  float normal[3] = {};
};
struct GlowPoint {
  float centre[3] = {};
  float radius = 0.0f;
  std::vector<GlowSample> samples;
};
using GlowPoints = std::vector<GlowPoint>;

struct ModelDraw {
  BufferId vertices;
  BufferId indices;
  uint32_t index_count = 0;
  ModelCull cull = ModelCull::kNone;
  const PixelMaterial* material = nullptr;
  std::array<TextureRef, kModelTextures> textures{};
  ModelSkinning skinning = ModelSkinning::kNone;
  uint32_t first_bone = 0;       // into ModelWork::bones, in bones
  uint32_t bone_count = 0;
  uint32_t bone_influences = 0;  // the weights the vertex shader sums, 0 for a group of 4
  bool billboard = false;        // turned to the camera
  FurDraw fur;
  // A shell's simulated tips (model_fur_physics.h), a float4 a vertex in the world, when the fur physics prepass ran
  // for the instance this tick (the game's VS b0); none: the shell stands along the normals.
  BufferId fur_tips;
  ColourDisplacement displacement;
  BlendShapes blend;
  // The grayscale remap (docs/re/shaders.md 5.10): on, the saturation kept and the solid cutoff.
  bool grayscale = false;
  float grayscale_kept = 0.0f;
  float grayscale_cutoff = 0.0f;
  uint32_t alpha_to_mask = 0;  // 0 off, else kAlphaToMaskOn and the offsets byte
  std::array<UvRows, 4> uv_animation{};
  // Its emissive texture is a glow, which lights what is around it and shines through the night (Emissive Lights, Moonlit
  // Nights, the ray traced emitters); false for a draw without one and for one that is only self lit: the game adds its
  // colour to the lit one, as always, but nothing glows (GlowRule).
  bool glows = false;
  // The draw's glowing parts, when its emissive geometry is several separate pieces (the improved lighting lights each);
  // none for every other draw.
  std::shared_ptr<const GlowPoints> glow_points;
  // The colour its vertex colours give its lit surface on average (white when they give none, and while the ray traced
  // bounce is off), which the bounce's surface colour takes (docs/native_sdl_raytracing.md 14.4).
  std::array<float, 3> lit_tint = {1.0f, 1.0f, 1.0f};
  // What it shows of the look its model wears (ModelWork::worn), over its colour texture; nothing for a draw in the
  // model's own colours.
  PatternDraw pattern;
  // The coat it wears, one of ModelWork::coats; null for a draw without one.
  const Coat* coat = nullptr;
};

// ModelConstants::flags and ::material bits (shaders/render_model.hlsl).
constexpr uint32_t kModelFlagToneMap = 1;        // PS b4: the game's tone curve
constexpr uint32_t kModelFlagShadowFade = 2;     // PS b3: the shadow fades out at the outer map's border
constexpr uint32_t kModelFlagReversedDepth = 4;  // the pass' depth is reversed
constexpr uint32_t kModelFlagDualShadow = 8;     // the sun's dual shadow is received (draw mode 2)
constexpr uint32_t kModelFlagSpot = 16;          // lit by a room's spot light and a second point light (draw mode 5)
constexpr uint32_t kModelFlagDualSpot = 32;      // lit by a room's two spot lights (draw mode 6)
constexpr uint32_t kModelFlagSecondLight = 64;   // mode 5: the second point light shines (PS b2)
constexpr uint32_t kModelFlagSpotShadow = 128;   // the spot lights' shadow maps were drawn
constexpr uint32_t kModelFlagProjector0 = 256;   // the first light's projected texture is bound
constexpr uint32_t kModelFlagProjector1 = 512;   // the second light's
constexpr uint32_t kModelFlagSingleShadow = 1024;  // the sun's shadow in one map is received (draw mode 1)
constexpr uint32_t kModelFlagPinata = 2048;        // native: a pinata's model (ModelWork::pinata), for Paper Light
constexpr uint32_t kModelFlagCubeShadow = 4096;    // mode 5: the second point light's cube shadow map is read
constexpr uint32_t kModelFlagGoboCube = 8192;      // mode 5: the second light's gobo is a cube texture, read at its own slot
constexpr uint32_t kModelFlagEmitsAlbedo = 16384;  // native: the white light test's emitter (ModelWork::emits_albedo)
constexpr uint32_t kModelFlagGlowsOwn = 32768;     // native: glows in its own colour, the cursor's tops (ModelWork::glows_own_colour)
constexpr uint32_t kModelFlagSelfLit = 65536;      // native: the draw's emissive is its self lighting, not a glow (ModelDraw::glows)
// How bright a model that glows in its own colour glows, against its lit colour by day (shaders/render_model.hlsl
// kOwnGlow): drawn so, and so the ray traced lights' emitters take it (model_work_rays.cpp).
constexpr float kOwnGlow = 0.6f;
constexpr uint32_t kMaterialEnvironment = 1;     // PS b1: the instance reflects the environment
constexpr uint32_t kMaterialDisplacement = 2;    // the draw has colour displacement rows
constexpr uint32_t kMaterialAlbedoSpecular = 4;  // the albedo multiplies the specular too

// ModelConstants in shaders/render_model.hlsl, row for row; a skinned draw's bone rows are a block of their own. Matrices
// are the game's (D3DX row vector order: a point is a row multiplied on the left).
struct ModelConstants {
  float world_view_projection[4][4];
  float world[4][4];
  float inner_shadow[4][4];
  float outer_shadow[4][4];
  float inner_depth[4];
  float outer_depth[4];
  float inner_depth_w[4];       // a spot light's shadow depth is perspective: its depth row over this one
  float outer_depth_w[4];
  float light_colour[2][4];     // a room's two point lights: colour times intensity, w the intensity
  float light_position[2][4];   // their positions, w the reach (0.8 times the radius)
  float second_orientation[3][4];  // mode 5: the second light's orientation rows, the gobo's lookup
  float unit_light_position[4];    // mode 5: where the gobo's lookup measures from (pixel semantic 2)
  float sun_direction[4];
  float sun_colour[4];
  float ambient[4];
  float camera_position[4];
  float extra_colour[4];
  float solid_colour[4];
  float displacement[3][4];
  float blend_weights[2][4];
  UvRows uv_animation[4];
  float fur[4];
  float grayscale[4];
  float clip_planes[4][4];      // the user clip planes in clip space (before the reversed depth)
  uint32_t clip_control[4];     // x the planes switched on, a bit each
  uint32_t flags[4];            // x ModelSkinning, y kModelFlag* bits, z the alpha test's reference (float bits), w the depth pass' alpha test channel
  uint32_t material[4];         // x MaterialFeature bits, y AlphaSource, z the factor bits, w kMaterial* bits
  uint32_t skin[4];             // x the palette's first register, y the bone influences, z and w the layers' blend bits
  uint32_t alpha_to_mask[4];   // x the alpha to mask mode, y its offsets byte
  uint32_t roles[kModelRoles][4];  // the texture's place in ModelDraw::textures (the renderer's: the shader knows its slot, kModelRoleSlots), unused, UV set, 1 when bound
  float inv_world[4][4];           // the world back to the model's space, for a fur's simulated tips
  uint32_t deferred[4];            // x the deferred renderer's light row for the G-buffer fill (ModelGBufferPS)
  int32_t bounce_cell[4];          // ModelRayPS: the ray traced bounce's grid (raytracing::BounceGrid), its first cell
  uint32_t bounce_size[4];         // its size
  float bounce_grid[4];            // x the spacing, y the offset off the surface in cells, z the bounce's strength, w the glow's
  float bounce_camera[4];          // xyz the camera the fill's result measured its distances from
  uint32_t bounce_result[4];       // xy the result's size
  uint32_t ray[4];                 // ModelRayPS: xy the ray traced lighting's history's size, z kModelRay* bits, w the occlusion's strength (100 the house style's)
  float ray_camera[4];             // xyz the camera the history measured its distances from, w Soft Shadows' strength (its sky fill)
};

// What ModelRayPS takes on a frame with ray traced lighting (ModelConstants::ray z; shaders/render_model.hlsl
// kRayForward*).
constexpr uint32_t kModelRayShadows = 1;
constexpr uint32_t kModelRayOcclusion = 2;
constexpr uint32_t kModelRayBounce = 4;
constexpr uint32_t kModelRayBlended = 8;  // a blended model: it takes the fill's traced light only lying on its surface

// The sun's dual shadow as a model receives it: the world to each map's texture space, and the depth a map stores for a
// point (dot(world, xyz) + w, the game's bias taken off).
struct ModelShadow {
  bool on = false;
  bool single = false;  // the sun's shadow in one map (draw mode 1, the inner rows only), else both cascades (mode 2)
  bool fade = false;
  float inner[4][4] = {};
  float outer[4][4] = {};
  float inner_depth[4] = {};
  float outer_depth[4] = {};
};

// How an instance is lit: by the sun (and its sky light), or in a room by its point lights (docs/re/shaders.md 5.8).
// Draw mode 5: a spot light (its texture projected, its shadow map) and a second point light seen through a gobo
// texture; mode 6: two spot lights, each with its own shadow map and projected texture. Neither has sunlight.
enum class ModelLighting : uint8_t { kSun, kSpot, kDualSpot };

// A point light as the room's shaders receive it (pixel semantics 10 to 15): colour times intensity with the intensity
// in w, and its position with its reach in w.
struct ModelPointLight {
  float colour[4] = {};
  float position[4] = {};
};

// A room's lights. The first light is the spot: in mode 5 the only one with a projection and a shadow, in mode 6 the
// first of two. Its projection takes a world point to its texture's space (projective: divided by w per pixel), and
// its shadow depth is the depth row over the w row. The textures are the lights' projected ones (dbTextureSetTextureNow
// on samplers 14 or 20 and 21, and 10 for mode 5's gobo).
struct ModelRoomLights {
  ModelLighting lighting = ModelLighting::kSun;
  ModelPointLight lights[2];
  bool second = false;  // mode 5: the second light is seen through its gobo texture (PS b2)
  bool shadowed = false;
  bool cube_shadowed = false;  // mode 5: the second light's cube shadow (job 1, cleared to lit when a frame has none)
  bool gobo_cube = false;      // mode 5: projector[1] is a cube texture (the house props' volume lights), not a 2D one
  float projection[2][4][4] = {};
  float depth[2][4] = {};
  float depth_w[2][4] = {};
  TextureRef projector[2];
  float orientation[3][4] = {};
  float unit_light_position[3] = {};
};

class ModelWork final : public Work {
 public:
  // The instance: its world matrix, the light of the frame's snapshot and its solid colour (white without one).
  float world[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
  float inv_world[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};  // the game's inverse basis
  float sun_direction[3] = {0.0f, -1.0f, 0.0f};  // the way the sunlight travels, normalised
  float sun_colour[3] = {1.0f, 1.0f, 1.0f};
  float extra_colour[3] = {0.0f, 0.0f, 0.0f};    // the light from the sun's other side
  float ambient[3] = {0.0f, 0.0f, 0.0f};
  float solid_colour[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  float camera_position[3] = {0.0f, 0.0f, 0.0f};
  ModelShadow shadow;
  ModelRoomLights room;
  bool tone_map = false;
  bool environment = false;  // the instance reflects the environment cube (PS b1)
  bool depth_only = false;   // the shadow pass: no colour, a pixel shader for the alpha tested casters
  // The transparent half (pass bits 1 and 2, scenegraphDrawBegin): blended SRCALPHA / INVSRCALPHA, the alpha channel
  // ONE / ONE (the job's separate alpha blend), the alpha test above 5/255 instead of the opaque pass' 128/255.
  bool blended = false;
  uint32_t palette_base = 0;  // the constant register of the bone palette (direct bone indices)
  // The state the game set on its device by hand around the instance, in place of the pass's own (the water
  // container's stencil passes, game/render/render_device_draw.h): its stencil, its colour writes and its depth, the
  // compare in the scene's reversed sense. The stencil's reference is set for each draw.
  ModelDeviceState device_state;
  // The device's user clip planes when the instance was drawn: clip space planes, and the ones on, a bit each.
  float clip_planes[kModelClipPlanes][4] = {};
  uint32_t clip_planes_enabled = 0;
  std::vector<ModelDraw> draws;
  std::vector<float> bones;  // 12 floats a bone: the three rows a position multiplies
  // The deferred renderer's improved lighting (docs/native_deferred.md 11.8): the scene's point lights the game captured
  // with the instance (Garden Lights; null when off), and the instance's bounds in its own space, which a glowing model's
  // light (Emissive Lights) sits at the middle of and reaches past.
  std::shared_ptr<const deferred::SceneLights> scene_lights;
  // Lights the game's draw code gave this instance alone (the cursor's wedges, game/scenegraph/scenegraph.h
  // scenegraphDrawAddLight).
  std::vector<deferred::PointLight> own_lights;
  float bounds_centre[3] = {};
  float bounds_radius = 0.0f;
  // A pinata's model (an animal's, game/scenegraph/scenegraph.h scenegraphDrawSetPinata): the only models that take Paper
  // Light, and whose glow is their own colour.
  bool pinata = false;
  // The avatar the model belongs to (game/scenegraph/scenegraph.h scenegraphDrawSetInstanceKey), 0 for none.
  uint32_t instance_key = 0;
  // A model faded to let what is behind it through, drawn in the opaque pass as a checker of its pixels (the game's dithered
  // fade: a fence between the camera and the cursor). The frame smooths the checker (frame/frame_fade_smooth.h).
  bool faded = false;
  GlowRule glow_rule = GlowRule::kAll;  // which of its emissive textures glow (scenegraphDrawSetGlowRule)
  // The title's logo under the white light test (render/render_quality.h LightTest): drawn as an emitter glowing in its
  // albedo's colours, lit by nothing, and an emitter of the ray traced lights.
  bool emits_albedo = false;
  // The cursor's tops (game/scenegraph/scenegraph.h scenegraphDrawSetGlow): with Ray Traced Lights they glow in their own
  // colour, the instance's solid colour, and light their surroundings as emitters though the ray scene does not hold them
  // (docs/native_sdl_raytracing.md 19).
  bool glows_own_colour = false;
  // The mod's look a pinata wears (game/scenegraph/scenegraph.h scenegraphDrawSetLook), which its draws with a pattern
  // are drawn in; none for every other model.
  WornLook worn;
  // The coats a mod's material puts on the model (scenegraph.h scenegraphDrawSetCoats); null for every other model.
  WornCoats coats;

  bool Record(frame::FrameContext& context) const override;  // model_work_frame.cpp
  // The deferred renderer's fill (render_frame.h): the sun lit opaque draws into the G-buffer; the rest (furs, room
  // lit instances, device state, alpha to mask, a frame with no light row left) draw forward after the lighting.
  bool RecordGBuffer(frame::FrameContext& context) const override;
  bool MayFillGBuffer() const override;
  // Its furs' draws, and when blended its other draws (the Deferred Pass option's Fur and Transparents).
  uint32_t DrawGroups() const override;
  bool Faded() const override { return faded; }
  // The draws ray queries can hold today (model_work_rays.cpp): the opaque pass' meshes that are not skinned by weights,
  // moved by blend shapes, turned to the camera or a fur's shells.
  void GatherRays(raytracing::RayGather& gather) const override;
  // A model that glows in its own colour (the cursor's tops): its static meshes as emitters only (model_work_rays.cpp).
  void GatherGlow(raytracing::RayGather& gather, const View& view) const override;
};

// The deferred renderer's G-buffer fill pipelines for the model variants drawn so far, handed to the pipeline workers
// ahead of its first frame (Renderer::WarmDeferred) into the targets of `context`: the number not made yet
// (model_work_frame.cpp).
uint32_t WarmGBufferPipelines(const frame::FrameContext& context);

// A model instance's key from frame to frame, which its glowing lights are remembered by while it is off the view
// (deferred::PointLight::source), never 0: its avatar's, which stays the same while the avatar moves, else a hash of the
// instance's world matrix (model_work_rays.cpp).
uint32_t InstanceKey(const ModelWork& work);

}  // namespace detip::native::render::models
