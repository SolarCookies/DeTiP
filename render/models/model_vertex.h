#pragma once

// The host vertex every model mesh becomes (docs/native_renderer.md 7, decision 5), ported from the old game's
// native/scene/mesh_cache.h: NativeVertex, 156 bytes, every attribute a float, and the repack that builds it once per
// mesh from a model's installed vertices.
//
// A vertex buffer node keeps its vertices on the CPU as the install wrote them (docs/native_install.md 2.3): each
// element its raw components as floats, before any swizzle. Its vertex shader's technique gives the fetch of each
// element (the swizzle it is read with, per model), and the material table the role of each input (a TEXCOORD can be a
// UV set, bone indices or a specular exponent). The repack reads every stream 0 input through its fetch's swizzle into
// the vertex field of its role, exactly as the old game's decode did after reading the console's bytes.

#include <cstdint>
#include <span>
#include <vector>

#include "render/models/model_materials.h"

namespace detip::native::render::models {

// The most bone influences a model vertex shader sums: three groups of 4.
constexpr uint32_t kBoneGroups = 3;
constexpr uint32_t kMaxBoneInfluences = kBoneGroups * 4;

// The host vertex (shaders/render_model.hlsl, ModelVertex).
struct NativeVertex {
  float position[3];
  float normal[3];
  float tangent[3];
  float binormal[3];
  float uv[4][2];
  uint8_t bone_indices[kMaxBoneInfluences];  // group k of the game's vertex at 4k
  float bone_weights[kMaxBoneInfluences];
  float specular_exponent;
  float specular_scale;
  uint32_t colour[2];  // RGBA8, red in the low byte
};
static_assert(sizeof(NativeVertex) == 156);

// A model's vertices as the install keeps them: `count` vertices of `stride` floats, its elements at their offsets.
struct CpuElement {
  uint8_t usage = 0;
  uint8_t usage_index = 0;
  uint8_t components = 0;  // 1 to 4
  uint16_t offset = 0;     // in floats, into a vertex
};

struct CpuVertices {
  const float* data = nullptr;
  uint32_t count = 0;
  uint32_t stride = 0;  // floats
  std::span<const CpuElement> elements;
};

// The fetch a technique reads an element with: its element and its destination swizzle (three bits a component, 0 to 3
// a source component, 4 zero, 5 one).
struct ElementFetch {
  uint8_t usage = 0;
  uint8_t usage_index = 0;
  uint8_t stream = 0;
  uint16_t swizzle = 0;
};

// The vertices repacked through the fetches and the vertex shader's material. False when the material gives no
// position input, or a stream 0 input has no element to read (the mesh cannot draw); blend shape and fur tip inputs are
// left out (their streams are not stream 0).
bool RepackVertices(const CpuVertices& source, std::span<const ElementFetch> fetches, const VertexMaterial& material, std::vector<NativeVertex>* out);

}  // namespace detip::native::render::models
