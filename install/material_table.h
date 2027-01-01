#pragma once

// The model material table (docs/re/material_table.md): what each model shader does with its vertex inputs and the
// textures it samples, keyed by the 64 bit shader hash each technique of a model names. The installer reads the same
// packed file the native renderer reads, data/model_materials.bin beside the programs (made by
// tools/truenative/material_pack.py, version 5; the renderer's reader is render/models/model_materials.cpp, and the two
// must stay in step), and keeps what the glb's glTF materials need (docs/native_install.md 2.3, glTF materials): the role
// and set of each vertex input, and the role, UV set and dimension of each texture slot a pixel shader samples.

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace detip::install {

// The roles, in the packer's order (material_pack.py VERTEX_ROLES, TEXTURE_ROLES and ALPHA_SOURCES).
enum class VertexRole : uint8_t { kUnknown, kPosition, kNormal, kBinormal, kTangent, kUv, kBoneIndices, kBoneWeights, kSpecularExponent, kColour, kBlendShapePosition, kFurPosition };
enum class TextureRole : uint8_t {
  kUnused, kAlbedo, kNormal, kRamp, kEnvCube, kUv1Multiply, kColourMultiply, kSpecularMask, kEmissive, kAlphaMask, kAlbedoMultiply, kAlbedoLayer, kBlendMask, kParallaxHeight, kRampMask, kFurColour, kFurMask, kAlphaTest, kShadow, kSpotProjector, kLightTexture, kCubeShadow, kSceneDepth, kSceneColour, kEnvMask,
};
enum class AlphaSource : uint8_t { kAlbedo, kColour0, kAlphaMask, kConstant, kOther, kAlbedoTimesColour0, kAlphaMaskTimesColour0, kAlphaMaskX };

// The fetch constant of a model's vertex stream 0 (a blend shape stream counts down from it).
inline constexpr uint8_t kMaterialStream0 = 95;
// An albedo layer the shader draws (material_pack.py layer_blend's first bit).
inline constexpr uint16_t kLayerActive = 1;
// A texture slot's dimension: 2D (the others are cube and 3D).
inline constexpr uint8_t kDimension2D = 0;

// One vertex input: the element it fetches (usage, usage index, stream by fetch constant), its role and its set (the
// UV set or colour index).
struct MaterialVertexInput {
  uint8_t usage = 0;
  uint8_t usage_index = 0;
  uint8_t fetch_constant = 0;
  VertexRole role = VertexRole::kUnknown;
  uint8_t set = 255;
};

struct VertexMaterial {
  std::vector<MaterialVertexInput> inputs;
};

// A texture slot a pixel shader samples: the sampler (the shader params node's layer of that number), its role, the
// UV set it is read with (255 for a computed coordinate) and its dimension.
struct MaterialTexture {
  uint8_t slot = 0;
  TextureRole role = TextureRole::kUnused;
  uint8_t uv_set = 255;
  uint8_t dimension = kDimension2D;
  uint16_t layer_blend = 0;
};

struct PixelMaterial {
  AlphaSource alpha = AlphaSource::kAlbedo;
  std::vector<MaterialTexture> textures;
};

class MaterialTable {
 public:
  // Reads the table from `file`; false, with `why`, when it is missing, of another version or cut short.
  bool Open(const std::filesystem::path& file, std::string* why);

  // Null when the shader is not in the table.
  const VertexMaterial* Vertex(uint64_t hash) const;
  const PixelMaterial* Pixel(uint64_t hash) const;

 private:
  std::unordered_map<uint64_t, VertexMaterial> vertex_;
  std::unordered_map<uint64_t, PixelMaterial> pixel_;
};

// The table beside the program, data/model_materials.bin in the folder of the running executable, read once on first
// use; `problem` is empty when it was read, else why it was not (and the table is empty).
struct ProgramMaterials {
  MaterialTable table;
  std::string problem;
};
const ProgramMaterials& ProgramMaterialTable();
// Another folder than data beside the program to find it in. Before its first use.
void SetProgramDataFolder(const std::filesystem::path& folder);

}  // namespace detip::install
