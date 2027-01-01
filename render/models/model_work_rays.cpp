// A model instance's meshes as ray queries see them (model_work.h, raytracing/ray_scene.h): static, placed by a rigid
// bone, or posed by compute (skinned by weights, moved by blend shapes), with what their alpha test reads.

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "render/models/model_coats.h"
#include "render/models/model_work.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_quality.h"

namespace detip::native::render::models {

namespace {

// The row major object to world matrix of a ray instance (rhi::RayInstance) from the game's world matrix, whose rows
// multiply a point on the left (D3DX), and the rigid bone the vertex shader places the mesh by first, if any: three rows
// that multiply a point on the right (shaders/render_model.hlsl SkinMatrix).
void InstanceTransform(const float world[4][4], const float* bone, float out[3][4]) {
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 4; ++c) {
      if (bone == nullptr) {
        out[r][c] = world[c][r];
        continue;
      }
      double sum = c == 3 ? double(world[3][r]) : 0.0;
      for (int i = 0; i < 3; ++i) {
        sum += double(world[i][r]) * bone[i * 4 + c];
      }
      out[r][c] = float(sum);
    }
  }
}

// The texture, channel and UV set the opaque pass' alpha test reads (render_model.hlsl Alpha), as far as the ray
// queries follow it: the albedo's alpha, the alpha mask's z or x, or the emissive's alpha. Vertex colours, which a few
// sources multiply in, are left out. False when the alpha comes from no texture.
bool AlphaTexture(const PixelMaterial* material, const ModelDraw& draw, raytracing::RayMesh& mesh) {
  if (material == nullptr) {
    return false;
  }
  // A shadow pass' caster names the picture that cuts it apart from its alpha (render_model.hlsl ModelDepthPS).
  if (const MaterialTexture* cut = material->Find(TextureRole::kAlphaTest); cut != nullptr && cut->slot < kModelTextures && draw.textures[cut->slot].texture && cut->dimension == 0) {
    mesh.alpha_texture = draw.textures[cut->slot];
    mesh.alpha_channel = material->alpha_test_channel;
    mesh.alpha_uv_set = cut->uv_set < 4 ? cut->uv_set : 0;
    mesh.alpha_reference = 0.5f;
    return true;
  }
  TextureRole role = TextureRole::kAlbedo;
  uint8_t channel = 3;
  switch (material->alpha) {
    case AlphaSource::kColour0:
    case AlphaSource::kConstant: return false;
    case AlphaSource::kAlphaMask:
    case AlphaSource::kAlphaMaskTimesColour0: role = TextureRole::kAlphaMask; channel = 2; break;
    case AlphaSource::kAlphaMaskX: role = TextureRole::kAlphaMask; channel = 0; break;
    case AlphaSource::kEmissive: role = TextureRole::kEmissive; break;
    default: break;
  }
  const MaterialTexture* texture = material->Find(role);
  if (texture == nullptr || texture->slot >= kModelTextures || !draw.textures[texture->slot].texture || texture->dimension != 0) {
    return true;  // cut by a texture the rays cannot read: kept opaque, but named
  }
  mesh.alpha_texture = draw.textures[texture->slot];
  mesh.alpha_channel = channel;
  mesh.alpha_uv_set = texture->uv_set < 4 ? texture->uv_set : 0;
  mesh.alpha_reference = 128.0f / 255.0f;  // the opaque pass' alpha test
  return true;
}

// A 2D texture of the draw's in a role, or null.
const MaterialTexture* PlainTexture(const ModelDraw& draw, TextureRole role) {
  const MaterialTexture* texture = draw.material->Find(role);
  return texture != nullptr && texture->slot < kModelTextures && draw.textures[texture->slot].texture && texture->dimension == 0 ? texture : nullptr;
}

// Where a draw's emitted light is read from: its emissive texture where it is a glow (ModelDraw::glows), as the
// G-buffer's emissive holds it (render_model.hlsl ModelGBufferFill); the glow of a mod's coat or look its model wears, in
// place of its own; the white light test's logo's albedo. A draw with none of them emits nothing.
void EmissionOf(const ModelWork& work, const ModelDraw& draw, raytracing::RayMesh& mesh) {
  if (draw.material == nullptr) {
    return;
  }
  const MaterialTexture* albedo = PlainTexture(draw, TextureRole::kAlbedo);
  if (work.emits_albedo && albedo != nullptr) {
    mesh.emissive_texture = draw.textures[albedo->slot];
    mesh.emissive_uv_set = albedo->uv_set < 4 ? albedo->uv_set : 0;
    return;
  }
  if (draw.coat != nullptr && draw.coat->glows()) {
    mesh.emits_plain = true;
    std::ranges::copy(draw.coat->glow, mesh.emissive_scale);
    return;
  }
  if (draw.pattern.glows()) {
    mesh.emissive_texture = {draw.pattern.picture->light, 0, draw.pattern.sampling};
    mesh.emissive_uv_set = draw.pattern.uv_set < 4 ? draw.pattern.uv_set : 0;
    std::ranges::fill(mesh.emissive_scale, draw.pattern.glow);
    return;
  }
  const MaterialTexture* emissive = draw.glows ? PlainTexture(draw, TextureRole::kEmissive) : nullptr;
  if (emissive != nullptr) {
    mesh.emissive_texture = draw.textures[emissive->slot];
    mesh.emissive_uv_set = emissive->uv_set < 4 ? emissive->uv_set : 0;
  }
}

}  // namespace

uint32_t InstanceKey(const ModelWork& work) {
  if (work.instance_key != 0) {
    return work.instance_key;
  }
  uint32_t hash = 2166136261u;  // FNV-1a over the matrix's bytes
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&work.world[0][0]);
  for (size_t i = 0; i < sizeof(work.world); ++i) {
    hash = (hash ^ bytes[i]) * 16777619u;
  }
  return hash != 0 ? hash : 1u;
}

void ModelWork::GatherRays(raytracing::RayGather& gather) const {
  // The transparent half, the instances drawn with a state of their own (the water containers' stencil passes) and the
  // ones cut by user clip planes (the cursor's ring) are left out: the structures hold what the opaque pass draws whole.
  // A shadow pass's casters only when the gather asks for them (RayGather::BeginCasters), and only theirs.
  if (depth_only != gather.casters() || blended || device_state.on || clip_planes_enabled != 0) {
    return;
  }
  for (const ModelDraw& draw : draws) {
    // A fur's shells are left out (its base draw stands in, fur.layer -1), as are meshes turned to the camera.
    if (!draw.vertices || !draw.indices || draw.index_count < 3 || draw.billboard || draw.fur.layer > 0.0f) {
      continue;
    }
    raytracing::RayMesh mesh;
    mesh.vertices = draw.vertices;
    mesh.indices = draw.indices;
    mesh.index_count = draw.index_count;
    const bool weighted = draw.skinning == ModelSkinning::kWeighted || draw.skinning == ModelSkinning::kWeightedDirect;
    const float* bone = nullptr;
    if (draw.skinning == ModelSkinning::kRigid && draw.bone_count != 0 && draw.blend.count == 0) {
      if (size_t(draw.first_bone + 1) * 12 > bones.size()) {
        continue;
      }
      bone = bones.data() + size_t(draw.first_bone) * 12;
    } else if (weighted || draw.blend.count != 0) {
      // Posed each frame by compute (raytracing/ray_scene.h): its palette and blend shapes handed over, placed in the
      // world by the instance's matrix alone.
      const uint32_t bone_count = std::min(draw.bone_count, kMaxBones);
      if (draw.skinning != ModelSkinning::kNone && (bone_count == 0 || size_t(draw.first_bone + bone_count) * 12 > bones.size())) {
        continue;
      }
      mesh.traits |= raytracing::kRayTraitPosed;
      mesh.skinning = uint32_t(draw.skinning);
      mesh.influences = draw.bone_influences;
      mesh.palette_base = palette_base;
      mesh.bone_count = draw.skinning != ModelSkinning::kNone ? bone_count : 0;
      if (mesh.bone_count != 0) {
        mesh.bones_at = gather.AddBones(std::span(bones.data() + size_t(draw.first_bone) * 12, size_t(bone_count) * 12));
      }
      mesh.blend_count = std::min(draw.blend.count, raytracing::kRayBlendTargets);
      for (uint32_t k = 0; k < mesh.blend_count; ++k) {
        mesh.blend_targets[k] = draw.blend.targets[k];
        mesh.blend_weights[k] = draw.blend.weights[k];
      }
    }
    InstanceTransform(world, bone, mesh.transform);
    if (draw.material != nullptr) {
      const MaterialTexture* albedo = draw.material->Find(TextureRole::kAlbedo);
      if (albedo != nullptr && albedo->slot < kModelTextures && albedo->dimension == 0) {
        mesh.albedo_texture = draw.textures[albedo->slot];
      }
      if (draw.pattern.picture != nullptr && worn.blend >= 0.5f) {
        mesh.albedo_texture = {draw.pattern.picture->surface};
      }
      std::copy_n(draw.lit_tint.data(), 3, mesh.albedo_tint);
      if (draw.coat != nullptr) {
        // Its own picture as far as it shows through is left out: one colour stands for the whole surface.
        mesh.albedo_texture = {};
        std::ranges::copy(CoatSurface(*draw.coat, draw.lit_tint), mesh.albedo_tint);
      }
    }
    mesh.emits_albedo = emits_albedo;
    if (AlphaTexture(draw.material, draw, mesh)) {
      mesh.traits |= raytracing::kRayTraitAlphaTexture;
    }
    mesh.traits |= (draw.alpha_to_mask != 0 ? raytracing::kRayTraitAlphaToMask : 0) | (bone != nullptr ? raytracing::kRayTraitRigid : 0);
    EmissionOf(*this, draw, mesh);
    gather.Add(mesh);
  }
}

void ModelWork::GatherGlow(raytracing::RayGather& gather, [[maybe_unused]] const View& view) const {
  // Only a model that glows in its own colour, as the colour pass draws it (not its shadow) while Ray Traced Lights draws
  // it glowing (model_constants.cpp), and only its static or rigidly placed meshes: the emitters read a mesh's own
  // vertices.
  if (!glows_own_colour || depth_only || quality::RayLights() <= 0.0f) {
    return;
  }
  for (const ModelDraw& draw : draws) {
    const bool posed = draw.skinning == ModelSkinning::kWeighted || draw.skinning == ModelSkinning::kWeightedDirect || draw.blend.count != 0;
    if (!draw.vertices || !draw.indices || draw.index_count < 3 || draw.billboard || posed) {
      continue;
    }
    const float* bone = nullptr;
    if (draw.skinning == ModelSkinning::kRigid && draw.bone_count != 0) {
      if (size_t(draw.first_bone + 1) * 12 > bones.size()) {
        continue;
      }
      bone = bones.data() + size_t(draw.first_bone) * 12;
    }
    raytracing::RayMesh mesh;
    mesh.vertices = draw.vertices;
    mesh.indices = draw.indices;
    mesh.index_count = draw.index_count;
    InstanceTransform(world, bone, mesh.transform);
    // In its albedo's colours where it has an albedo texture, else in its solid colour alone; faded with its alpha.
    const MaterialTexture* albedo = draw.material != nullptr ? PlainTexture(draw, TextureRole::kAlbedo) : nullptr;
    if (albedo != nullptr) {
      mesh.emissive_texture = draw.textures[albedo->slot];
      mesh.emissive_uv_set = albedo->uv_set < 4 ? albedo->uv_set : 0;
    } else {
      mesh.emits_plain = true;
    }
    for (int c = 0; c < 3; ++c) {
      mesh.emissive_scale[c] = solid_colour[c] * solid_colour[3] * kOwnGlow;
    }
    gather.AddGlowMesh(mesh);
  }
}

}  // namespace detip::native::render::models
