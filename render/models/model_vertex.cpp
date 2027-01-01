// The repack of a model's installed vertices into NativeVertex (model_vertex.h), ported from the old game's
// DecodeVertexBytes (native/scene/mesh_cache.cpp) and RoleOf (native/scene/native_models.cpp). The console's bytes are
// gone: the elements are floats already, so only the swizzle and the role remain.

#include "render/models/model_vertex.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace detip::native::render::models {

namespace {

constexpr uint8_t kUsagePosition = 0;
constexpr uint16_t kIdentitySwizzle = 0 | 1 << 3 | 2 << 6 | 3 << 9;

// Where a stream 0 input goes in the host vertex.
enum class Field : uint8_t { kIgnored, kPosition, kNormal, kTangent, kBinormal, kUv0, kUv1, kUv2, kUv3, kBoneIndices, kBoneWeights, kSpecularExponent, kSpecularExponentAndScale, kColour0, kColour1 };

Field FieldOf(const VertexInput& input) {
  switch (input.role) {
    case VertexRole::kPosition: return input.usage == kUsagePosition && input.usage_index == 0 ? Field::kPosition : Field::kIgnored;
    case VertexRole::kNormal: return Field::kNormal;
    case VertexRole::kTangent: return Field::kTangent;
    case VertexRole::kBinormal: return Field::kBinormal;
    case VertexRole::kUv: return input.set < 4 ? Field(uint32_t(Field::kUv0) + input.set) : Field::kIgnored;
    case VertexRole::kBoneIndices: return Field::kBoneIndices;
    case VertexRole::kBoneWeights: return Field::kBoneWeights;
    case VertexRole::kSpecularExponent: return input.components >= 2 ? Field::kSpecularExponentAndScale : Field::kSpecularExponent;
    case VertexRole::kColour: return input.set < 2 ? Field(uint32_t(Field::kColour0) + input.set) : Field::kIgnored;
    default: return Field::kIgnored;
  }
}

uint32_t PackColour(const float c[4]) {
  uint32_t out = 0;
  for (int i = 0; i < 4; ++i) {
    out |= uint32_t(std::lround(std::clamp(c[i], 0.0f, 1.0f) * 255.0f)) << (i * 8);
  }
  return out;
}

// An input as the repack reads it: the element's place in the CPU vertex, its components, the swizzle and the field.
struct Reading {
  uint16_t offset = 0;
  uint8_t components = 0;
  uint16_t swizzle = kIdentitySwizzle;
  Field field = Field::kIgnored;
};

}  // namespace

bool RepackVertices(const CpuVertices& source, std::span<const ElementFetch> fetches, const VertexMaterial& material, std::vector<NativeVertex>* out) {
  std::vector<Reading> readings;
  bool has_position = false;
  for (const VertexInput& input : material.inputs) {
    if (input.fetch_constant != kStream0FetchConstant) {
      continue;  // a blend shape target's stream
    }
    const Field field = FieldOf(input);
    if (field == Field::kIgnored) {
      continue;
    }
    const auto element = std::find_if(source.elements.begin(), source.elements.end(), [&](const CpuElement& e) { return e.usage == input.usage && e.usage_index == input.usage_index; });
    if (element == source.elements.end()) {
      continue;  // not installed: no technique of the node fetches it
    }
    Reading reading{element->offset, element->components, kIdentitySwizzle, field};
    for (const ElementFetch& fetch : fetches) {
      if (fetch.stream == 0 && fetch.usage == input.usage && fetch.usage_index == input.usage_index) {
        reading.swizzle = fetch.swizzle;
        break;
      }
    }
    has_position |= field == Field::kPosition;
    readings.push_back(reading);
  }
  if (!has_position || !source.data || source.stride == 0) {
    return false;
  }

  out->assign(source.count, NativeVertex{});
  for (uint32_t v = 0; v < source.count; ++v) {
    const float* vertex = source.data + size_t(v) * source.stride;
    NativeVertex& host = (*out)[v];
    host.normal[2] = 1.0f;
    // The bone elements come a group of 4 influences each, in order: the k-th indices pair with the k-th weights.
    uint32_t index_group = 0, weight_group = 0;
    for (const Reading& r : readings) {
      float raw[4] = {0.0f, 0.0f, 0.0f, 1.0f};
      for (uint32_t c = 0; c < r.components && c < 4; ++c) {
        raw[c] = vertex[r.offset + c];
      }
      float value[4];
      for (int c = 0; c < 4; ++c) {
        const uint32_t select = (r.swizzle >> (c * 3)) & 7;
        value[c] = select < 4 ? raw[select] : select == 5 ? 1.0f : 0.0f;
      }
      switch (r.field) {
        case Field::kPosition: std::memcpy(host.position, value, 12); break;
        case Field::kNormal: std::memcpy(host.normal, value, 12); break;
        case Field::kTangent: std::memcpy(host.tangent, value, 12); break;
        case Field::kBinormal: std::memcpy(host.binormal, value, 12); break;
        case Field::kUv0: std::memcpy(host.uv[0], value, 8); break;
        case Field::kUv1: std::memcpy(host.uv[1], value, 8); break;
        case Field::kUv2: std::memcpy(host.uv[2], value, 8); break;
        case Field::kUv3: std::memcpy(host.uv[3], value, 8); break;
        case Field::kBoneIndices:
          // Rounded as the game's shaders round them into a0 (floor(x + 0.5)).
          if (index_group < kBoneGroups) {
            for (uint32_t c = 0; c < 4; ++c) {
              host.bone_indices[index_group * 4 + c] = uint8_t(std::clamp(std::floor(value[c] + 0.5f), 0.0f, 255.0f));
            }
          }
          ++index_group;
          break;
        case Field::kBoneWeights:
          if (weight_group < kBoneGroups) {
            std::memcpy(host.bone_weights + weight_group * 4, value, 16);
          }
          ++weight_group;
          break;
        case Field::kSpecularExponent: host.specular_exponent = value[0]; break;
        case Field::kSpecularExponentAndScale:
          host.specular_exponent = value[0];
          host.specular_scale = value[1];
          break;
        case Field::kColour0: host.colour[0] = PackColour(value); break;
        case Field::kColour1: host.colour[1] = PackColour(value); break;
        case Field::kIgnored: break;
      }
    }
  }
  return true;
}

}  // namespace detip::native::render::models
