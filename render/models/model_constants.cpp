#include "render/models/model_constants.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "render/frame/frame_context.h"
#include "render/render_quality.h"

namespace detip::native::render::models {

namespace {

// The alpha tests (scenegraphDrawBegin): the opaque pass' and the transparent half's.
constexpr float kOpaqueAlphaReference = 128.0f / 255.0f;
constexpr float kTransparentAlphaReference = 5.0f / 255.0f;

// How far over the alpha test a draw's lowest alpha must be to need none: more than a texture's filter rounds by.
constexpr float kAlphaMargin = 4.0f / 255.0f;

// How the shader does alpha to mask on the frame's single sample targets (render_alpha_to_mask.hlsli).
constexpr uint32_t kAlphaToMaskCut = 1;
constexpr uint32_t kAlphaToMaskBlend = 2;

// a * b, both in the game's row vector order.
void Multiply(const float a[4][4], const float b[4][4], float out[4][4]) {
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + a[r][3] * b[3][c];
    }
  }
}

// The role a material table role is drawn as, kCount for the roles the shader does not read.
ModelRole RoleOf(TextureRole role) {
  switch (role) {
    case TextureRole::kAlbedo: return ModelRole::kAlbedo;
    case TextureRole::kNormal: return ModelRole::kNormal;
    case TextureRole::kRamp: return ModelRole::kRamp;
    case TextureRole::kEnvCube: return ModelRole::kEnvCube;
    case TextureRole::kUv1Multiply: return ModelRole::kUv1Multiply;
    case TextureRole::kColourMultiply: return ModelRole::kColourMultiply;
    case TextureRole::kSpecularMask: return ModelRole::kSpecularMask;
    case TextureRole::kEmissive: return ModelRole::kEmissive;
    case TextureRole::kAlphaMask: return ModelRole::kAlphaMask;
    case TextureRole::kAlbedoMultiply: return ModelRole::kAlbedoMultiply;
    case TextureRole::kRampMask: return ModelRole::kRampMask;
    case TextureRole::kEnvMask: return ModelRole::kEnvMask;
    case TextureRole::kAlphaTest: return ModelRole::kAlbedo;  // the shadow pass' alpha test texture
    default: return ModelRole::kCount;
  }
}

// The role a fur texture plays, by its slot (docs/re/fur.md 7.3): the mask in slot 0 (a second mask elsewhere is the
// length map), the root colour in slot 1 and the tip colour in slot 2 (elsewhere: the root unless one is bound).
ModelRole FurRoleOf(const MaterialTexture& texture, bool has_root) {
  if (texture.role == TextureRole::kFurMask) {
    return texture.slot == 0 ? ModelRole::kFurMask : ModelRole::kFurLength;
  }
  if (texture.slot == 1) {
    return ModelRole::kFurRoot;
  }
  if (texture.slot == 2) {
    return ModelRole::kFurTip;
  }
  return has_root ? ModelRole::kFurTip : ModelRole::kFurRoot;
}

// The role of a texture that is no albedo layer, kCount for one the shader does not read. `has_root`: a fur's root colour
// is there already.
ModelRole RoleOf(const MaterialTexture& texture, bool has_root) {
  const bool fur = texture.role == TextureRole::kFurMask || texture.role == TextureRole::kFurColour;
  return fur ? FurRoleOf(texture, has_root) : RoleOf(texture.role);
}

// Names one of the draw's textures as a role's; false when its place has none or one of the wrong kind.
bool BindRole(const DrawTextures& textures, uint8_t slot, uint8_t uv_set, ModelRole role, ModelConstants& constants) {
  if (slot >= kModelTextures || !textures[slot].found || textures[slot].kind != (role == ModelRole::kEnvCube ? TextureKind::kCube : TextureKind::k2D)) {
    return false;
  }
  uint32_t* const row = constants.roles[uint32_t(role)];
  row[0] = slot;
  row[1] = 0;
  row[2] = uv_set < 4 ? uv_set : 0;
  row[3] = 1;
  return true;
}

// The first or the second albedo layer, with the other texture it is blended by (read with that texture's UV set).
// Whether it was taken.
bool BindLayer(const ModelDraw& draw, const DrawTextures& textures, const MaterialTexture& texture, uint32_t layer, ModelConstants& constants) {
  const ModelRole role = layer == 0 ? ModelRole::kAlbedoLayer : ModelRole::kAlbedoLayer2;
  if (!(texture.layer_blend & layer_blend::kActive) || !BindRole(textures, texture.slot, texture.uv_set, role, constants)) {
    return false;
  }
  if (texture.layer_blend & layer_blend::kOther) {
    const std::vector<MaterialTexture>& material_textures = draw.material->textures;
    const auto other = std::find_if(material_textures.begin(), material_textures.end(), [&](const MaterialTexture& t) { return t.slot == texture.layer_other; });
    const uint8_t uv_set = other != material_textures.end() ? other->uv_set : texture.uv_set;
    if (!BindRole(textures, texture.layer_other, uv_set, layer == 0 ? ModelRole::kLayerOther : ModelRole::kLayerOther2, constants)) {
      constants.roles[uint32_t(role)][3] = 0;
      return false;
    }
  }
  constants.skin[2 + layer] = texture.layer_blend;
  return true;
}

// The draw's material rows: its pixel shader's switches and each texture the shader samples, under its role.
void FillMaterial(const ModelWork& work, const ModelDraw& draw, const DrawTextures& textures, ModelConstants& constants) {
  std::memset(constants.roles, 0, sizeof(constants.roles));
  std::fill_n(constants.material, 4, 0u);
  constants.skin[2] = constants.skin[3] = 0;
  constants.flags[3] = 0;
  if (draw.material == nullptr) {
    return;  // a shadow caster without a pixel shader
  }
  const PixelMaterial& material = *draw.material;
  constants.material[0] = material.features;
  constants.material[1] = uint32_t(material.alpha);
  constants.material[2] = material.factors;
  constants.material[3] = (work.environment ? kMaterialEnvironment : 0) | (draw.displacement.active ? kMaterialDisplacement : 0);
  constants.flags[3] = material.alpha_test_channel;
  uint32_t layers = 0;
  for (const MaterialTexture& texture : material.textures) {
    if (texture.role == TextureRole::kAlbedoLayer) {
      if (layers < 2 && BindLayer(draw, textures, texture, layers, constants)) {
        ++layers;
      }
      continue;
    }
    const ModelRole role = RoleOf(texture, constants.roles[uint32_t(ModelRole::kFurRoot)][3] != 0);
    if (role == ModelRole::kCount || constants.roles[uint32_t(role)][3]) {
      continue;  // not read, or a second texture of the same role: the first one only
    }
    if (BindRole(textures, texture.slot, texture.uv_set, role, constants) && role == ModelRole::kAlbedo && (texture.products & kTextureMultipliesSpecular)) {
      constants.material[3] |= kMaterialAlbedoSpecular;
    }
  }
}

// A room's lights (draw modes 5 and 6): the first light's projection and shadow depth in the inner rows, the second's
// (mode 6) in the outer ones, as the game's shaders find them in the dual shadow's registers.
void FillRoomLights(const ModelWork& work, ModelConstants& constants) {
  const ModelRoomLights& room = work.room;
  if (room.lighting == ModelLighting::kSun || work.depth_only) {
    return;
  }
  constants.flags[1] |= RoomLightFlags(room);
  std::memcpy(constants.inner_shadow, room.projection[0], sizeof(constants.inner_shadow));
  std::memcpy(constants.outer_shadow, room.projection[1], sizeof(constants.outer_shadow));
  std::memcpy(constants.inner_depth, room.depth[0], sizeof(constants.inner_depth));
  std::memcpy(constants.outer_depth, room.depth[1], sizeof(constants.outer_depth));
  std::memcpy(constants.inner_depth_w, room.depth_w[0], sizeof(constants.inner_depth_w));
  std::memcpy(constants.outer_depth_w, room.depth_w[1], sizeof(constants.outer_depth_w));
  for (uint32_t i = 0; i < 2; ++i) {
    std::memcpy(constants.light_colour[i], room.lights[i].colour, sizeof(constants.light_colour[i]));
    std::memcpy(constants.light_position[i], room.lights[i].position, sizeof(constants.light_position[i]));
  }
  std::memcpy(constants.second_orientation, room.orientation, sizeof(constants.second_orientation));
  std::copy_n(room.unit_light_position, 3, constants.unit_light_position);
}

// The draw's world, view and projection. A camera facing model's (VS semantics 4 and 5) keeps its scale in the view and
// loses its turn.
void FillMatrix(const View& view, const ModelWork& work, const ModelDraw& draw, ModelConstants& constants) {
  float world_view[4][4];
  Multiply(work.world, view.view.m, world_view);
  if (draw.billboard) {
    for (int r = 0; r < 3; ++r) {
      const float length = std::sqrt(world_view[r][0] * world_view[r][0] + world_view[r][1] * world_view[r][1] + world_view[r][2] * world_view[r][2]);
      for (int c = 0; c < 3; ++c) {
        world_view[r][c] = r == c ? length : 0.0f;
      }
    }
  }
  Multiply(world_view, view.projection.m, constants.world_view_projection);
}

// The lowest alpha of the texture in a role, 1 where the material has none; 0, not known, where a clear border shows.
float LowestOfRole(ModelRole role, const ModelDraw& draw, const DrawTextures& textures, const ModelConstants& constants) {
  const uint32_t* const row = constants.roles[uint32_t(role)];
  if (row[3] == 0) {
    return 1.0f;
  }
  const Sampling& sampling = draw.textures[row[0]].sampling;
  const bool border = sampling.u == Address::kClampToBorder || sampling.v == Address::kClampToBorder;
  return border ? 0.0f : float(textures[row[0]].lowest_alpha) / 255.0f;
}

// The lowest alpha the shader can give the draw (render_model.hlsl Alpha), 0 where it hangs on what is not known here: the
// vertices' colours, a mask's other channels, a fur shell's length.
float LowestAlphaOf(const ModelDraw& draw, const DrawTextures& textures, const ModelConstants& constants) {
  if ((constants.material[0] & kFeatureFurShell) != 0) {
    return draw.fur.layer < 0.0f ? 1.0f : 0.0f;
  }
  switch (AlphaSource(constants.material[1])) {
    case AlphaSource::kConstant: return 1.0f;
    case AlphaSource::kAlbedo:
    case AlphaSource::kOther: return LowestOfRole(ModelRole::kAlbedo, draw, textures, constants);
    case AlphaSource::kEmissive: return LowestOfRole(ModelRole::kEmissive, draw, textures, constants);
    default: return 0.0f;
  }
}

}  // namespace

uint32_t RolesOf(const PixelMaterial& material) {
  const auto bit = [](ModelRole role) { return 1u << uint32_t(role); };
  uint32_t roles = 0;
  uint32_t layers = 0;
  for (const MaterialTexture& texture : material.textures) {
    if (texture.role == TextureRole::kAlbedoLayer) {
      if (layers < 2 && (texture.layer_blend & layer_blend::kActive) != 0) {
        roles |= bit(layers == 0 ? ModelRole::kAlbedoLayer : ModelRole::kAlbedoLayer2);
        roles |= (texture.layer_blend & layer_blend::kOther) != 0 ? bit(layers == 0 ? ModelRole::kLayerOther : ModelRole::kLayerOther2) : 0;
        ++layers;
      }
      continue;
    }
    if (const ModelRole role = RoleOf(texture, (roles & bit(ModelRole::kFurRoot)) != 0); role != ModelRole::kCount) {
      roles |= bit(role);
    }
  }
  return roles;
}

uint32_t RoomLightFlags(const ModelRoomLights& room) {
  if (room.lighting == ModelLighting::kSun) {
    return 0;
  }
  uint32_t flags = room.lighting == ModelLighting::kSpot ? kModelFlagSpot : kModelFlagDualSpot;
  flags |= (room.second ? kModelFlagSecondLight : 0) | (room.shadowed ? kModelFlagSpotShadow : 0) | (room.cube_shadowed ? kModelFlagCubeShadow : 0) | (room.gobo_cube ? kModelFlagGoboCube : 0);
  flags |= (room.projector[0].texture ? kModelFlagProjector0 : 0) | (room.projector[1].texture ? kModelFlagProjector1 : 0);
  return flags;
}

void FillWorkConstants(const frame::FrameContext& context, const ModelWork& work, ModelConstants& constants) {
  std::memcpy(constants.world, work.world, sizeof(constants.world));
  std::memcpy(constants.inv_world, work.inv_world, sizeof(constants.inv_world));
  std::copy_n(work.sun_direction, 3, constants.sun_direction);
  std::copy_n(work.sun_colour, 3, constants.sun_colour);
  std::copy_n(work.ambient, 3, constants.ambient);
  std::copy_n(work.camera_position, 3, constants.camera_position);
  std::copy_n(work.extra_colour, 3, constants.extra_colour);
  std::copy_n(work.solid_colour, 4, constants.solid_colour);
  constants.flags[1] = (work.tone_map ? kModelFlagToneMap : 0) | (context.view->depth_range[0] > context.view->depth_range[1] ? kModelFlagReversedDepth : 0) | (work.pinata ? kModelFlagPinata : 0);
  constants.flags[2] = std::bit_cast<uint32_t>(work.blended ? kTransparentAlphaReference : kOpaqueAlphaReference);
  constants.skin[0] = work.palette_base;
  std::memcpy(constants.clip_planes, work.clip_planes, sizeof(constants.clip_planes));
  constants.clip_control[0] = work.clip_planes_enabled;
  if (work.shadow.on && !work.depth_only) {
    std::memcpy(constants.inner_shadow, work.shadow.inner, sizeof(constants.inner_shadow));
    std::memcpy(constants.outer_shadow, work.shadow.outer, sizeof(constants.outer_shadow));
    std::memcpy(constants.inner_depth, work.shadow.inner_depth, sizeof(constants.inner_depth));
    std::memcpy(constants.outer_depth, work.shadow.outer_depth, sizeof(constants.outer_depth));
    constants.flags[1] |= work.shadow.single ? kModelFlagSingleShadow : kModelFlagDualShadow | (work.shadow.fade ? kModelFlagShadowFade : 0);
  }
  FillRoomLights(work, constants);
  if (quality::WhiteLightTest()) {
    // The white light test: every light of the game off, so only what glows lights the scene.
    std::fill_n(constants.sun_colour, 4, 0.0f);
    std::fill_n(constants.ambient, 4, 0.0f);
    std::fill_n(constants.extra_colour, 4, 0.0f);
    std::fill_n(&constants.light_colour[0][0], 8, 0.0f);
    constants.flags[1] |= work.emits_albedo ? kModelFlagEmitsAlbedo : 0;
  }
  // The cursor's tops glow in their own colour while Ray Traced Lights lights from what glows
  // (docs/native_sdl_raytracing.md 19).
  if (work.glows_own_colour && quality::RayLights() > 0.0f) {
    constants.flags[1] |= kModelFlagGlowsOwn;
  }
}

void FillDrawConstants(const frame::FrameContext& context, const ModelWork& work, const ModelDraw& draw, const DrawTextures& textures, ModelConstants& constants) {
  FillMatrix(*context.view, work, draw, constants);
  FillMaterial(work, draw, textures, constants);
  constants.flags[0] = uint32_t(draw.skinning);
  // An emissive that is only the game's self lighting is marked, so the night's glow leaves it out.
  const bool self_lit = !draw.glows && !draw.pattern.glows() && (draw.coat == nullptr || !draw.coat->glows()) && draw.material != nullptr && draw.material->Find(TextureRole::kEmissive) != nullptr;
  constants.flags[1] = (constants.flags[1] & ~kModelFlagSelfLit) | (self_lit ? kModelFlagSelfLit : 0);
  constants.skin[1] = draw.bone_influences;
  std::memcpy(constants.displacement[0], draw.displacement.offset, sizeof(constants.displacement[0]));
  std::memcpy(constants.displacement[1], draw.displacement.gain, sizeof(constants.displacement[1]));
  std::memcpy(constants.displacement[2], draw.displacement.velvet_gain, sizeof(constants.displacement[2]));
  std::copy(draw.uv_animation.begin(), draw.uv_animation.end(), constants.uv_animation);
  for (uint32_t k = 0; k < kMaxBlendTargets; ++k) {
    constants.blend_weights[k / 4][k % 4] = k < draw.blend.count ? draw.blend.weights[k] : 0.0f;
  }
  constants.fur[0] = draw.fur.offset;
  constants.fur[1] = draw.fur.layer;
  constants.fur[2] = draw.fur.tip;
  constants.fur[3] = draw.fur.shell;
  // A masked fur shell is drawn opaque and cut by its alpha against the Fur Style's cutout (render_quality.h).
  constants.flags[2] = std::bit_cast<uint32_t>(draw.fur.masked ? quality::kFurMaskCutout : work.blended ? kTransparentAlphaReference : kOpaqueAlphaReference);
  constants.grayscale[0] = draw.grayscale_kept;
  constants.grayscale[1] = draw.grayscale_cutoff;
  constants.grayscale[2] = draw.grayscale ? 1.0f : 0.0f;
  constants.alpha_to_mask[0] = draw.alpha_to_mask == 0 ? 0 : work.blended ? kAlphaToMaskBlend : kAlphaToMaskCut;
  constants.alpha_to_mask[1] = draw.alpha_to_mask & 0xFF;
}

bool DrawsPlain(const ModelWork& work, const ModelDraw& draw, const DrawTextures& textures, const ModelConstants& constants) {
  if (work.depth_only || work.blended || work.room.lighting != ModelLighting::kSun || work.clip_planes_enabled != 0 || draw.alpha_to_mask != 0 || draw.grayscale) {
    return false;
  }
  return LowestAlphaOf(draw, textures, constants) * constants.solid_colour[3] >= std::bit_cast<float>(constants.flags[2]) + kAlphaMargin;
}

void FillCoatedMaterial(bool metal, ModelConstants& constants) {
  constants.material[0] |= kFeatureSpecular;
  constants.material[3] &= ~kMaterialAlbedoSpecular;
  if (metal) {
    constants.material[0] &= ~kFeatureEnvCube;
  }
}

}  // namespace detip::native::render::models
