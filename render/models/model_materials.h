#pragma once

// The material table of every model shader (docs/re/material_table.md), keyed by the 64 bit shader hash each technique
// of a model's glb names (the scene graph's ndVertexShader and ndPixelShader nodes, docs/native_install.md 2.3). Ported
// from the old game's native/scene/material_table.h: the same packed file (data/materials/model_materials.bin, made by
// tools/truenative/material_pack.py, version 5), read once by the renderer at its start from the program's data folder.
//
// A vertex shader's entry pairs each input (by usage and usage index) with what the shader does with it: a UV set, the
// bone indices, a colour. A pixel shader's entry gives the role and UV set of every texture slot it samples, its feature
// switches and where its output alpha comes from. The enums mirror the packer's lists; keep them in step.
//
// Until the installer writes materials into the glb (docs/native_install.md 9.5, item 1) this file is the one source of
// roles; the glb gives each model's own fetches, the table what they are for.

#include <array>
#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <vector>

namespace detip::native::render::models {

enum class VertexRole : uint8_t { kUnknown, kPosition, kNormal, kBinormal, kTangent, kUv, kBoneIndices, kBoneWeights, kSpecularExponent, kColour, kBlendShapePosition, kFurPosition };

// One input of a vertex shader: the element it fetches (usage, usage index, the stream's fetch constant) and its role.
struct VertexInput {
  uint8_t usage = 0;           // D3DDECLUSAGE
  uint8_t usage_index = 0;
  uint8_t fetch_constant = 0;  // kStream0FetchConstant for stream 0, one less a blend shape stream
  VertexRole role = VertexRole::kUnknown;
  uint8_t set = 255;           // the UV set or colour index
  uint8_t components = 0;      // 2 for a specular exponent carrying a specular scale in y
};

// The fetch constant of a model's vertex stream 0 (the blend shape streams count down from it).
constexpr uint8_t kStream0FetchConstant = 95;

struct VertexMaterial {
  std::vector<VertexInput> inputs;
  bool specular_scale = false;
  bool skinned = false;       // reads a bone palette
  bool direct_bones = false;  // the bone index is the palette register itself
  bool billboard = false;     // camera facing
  bool tessellated = false;
  // Per UV set, the vertex constant registers of its UV animation rows (u, v); 0 when not animated.
  std::array<std::array<uint8_t, 2>, 4> uv_animation_rows{};
  uint8_t displacement_slot = 255;
  uint8_t displacement_uv_set = 0;
  std::array<uint8_t, 2> displacement_rows{};
  // A fur physics prepass shader's stiffness K (docs/re/fur.md 6.3): the share of last frame's tip the simulated tip's
  // target keeps while the game runs; 0 for every other shader.
  float fur_stiffness = 0.0f;
};

enum class TextureRole : uint8_t {
  kUnused, kAlbedo, kNormal, kRamp, kEnvCube, kUv1Multiply, kColourMultiply, kSpecularMask, kEmissive, kAlphaMask, kAlbedoMultiply, kAlbedoLayer, kBlendMask, kParallaxHeight, kRampMask, kFurColour, kFurMask, kAlphaTest, kShadow, kSpotProjector, kLightTexture, kCubeShadow, kSceneDepth, kSceneColour, kEnvMask,
};

enum MaterialFeature : uint32_t { kFeatureAlbedo = 1, kFeatureNormalMap = 2, kFeatureRamp = 4, kFeatureEnvCube = 8, kFeatureUv1Multiply = 16, kFeatureColourDisplacement = 32, kFeatureFurShell = 64, kFeatureGrayscale = 128, kFeatureSpecular = 256 };
enum class ShadowTechnique : uint8_t { kNone, kSingle, kDual, kSpot, kSpot2 };
// The output alpha (material_pack.py ALPHA_SOURCES, in its order): kAlphaMask is the mask texture's z channel.
enum class AlphaSource : uint8_t { kAlbedo, kColour0, kAlphaMask, kConstant, kOther, kAlbedoTimesColour0, kAlphaMaskTimesColour0, kAlphaMaskX, kEmissive };
enum class SpecularFactor : uint8_t { kNone, kColour0, kSpecularScale };

// How an albedo layer is blended over the colour below (material_pack.py layer_blend): lerped by the product of its
// factors, its own channel, a channel of another texture (a blend mask or another layer), a vertex colour channel. The
// shader reads the factors; these two bits are read here.
namespace layer_blend {

constexpr uint16_t kActive = 1;  // a layer the shader draws (without factors it is the grayscale lookup)
constexpr uint16_t kOther = 16;  // blended by the other texture

}  // namespace layer_blend

constexpr uint8_t kTextureMultipliesSpecular = 2;  // MaterialTexture::products

// A texture slot a pixel shader samples: the sampler slot (the shader params node's layer of that number), its role, the
// UV set it is read with and its dimension (0 2D, 1 cube, 2 3D).
struct MaterialTexture {
  uint8_t slot = 0;
  TextureRole role = TextureRole::kUnused;
  uint8_t uv_set = 255;
  uint8_t dimension = 0;
  uint16_t layer_blend = 0;   // an albedo layer's layer_blend bits
  uint8_t layer_other = 255;  // an albedo layer's other texture, by slot (255 none)
  uint8_t products = 0;       // the products the texture multiplies: bit 0 lit, 1 specular, 2 ramp, 3 unlit
};

struct PixelMaterial {
  uint32_t features = 0;
  ShadowTechnique shadow = ShadowTechnique::kNone;
  AlphaSource alpha = AlphaSource::kAlbedo;
  uint8_t bools = 0;
  SpecularFactor specular = SpecularFactor::kNone;
  bool fits_uber = false;
  uint8_t alpha_test_channel = 3;
  uint16_t factors = 0;
  std::vector<MaterialTexture> textures;

  // The texture of a role, null when the shader has none.
  const MaterialTexture* Find(TextureRole role) const;
};

class MaterialTable {
 public:
  // The table read from `file`; false (logged) when it is missing, of another version or cut short. Read once, before
  // any lookup; lookups after that are safe from any thread.
  bool Open(const std::filesystem::path& file);

  // Null when the shader is not in the table.
  const VertexMaterial* Vertex(uint64_t hash) const;
  const PixelMaterial* Pixel(uint64_t hash) const;

  size_t vertex_count() const { return vertex_.size(); }
  size_t pixel_count() const { return pixel_.size(); }
  const std::unordered_map<uint64_t, PixelMaterial>& pixels() const { return pixel_; }

 private:
  std::unordered_map<uint64_t, VertexMaterial> vertex_;
  std::unordered_map<uint64_t, PixelMaterial> pixel_;
};

}  // namespace detip::native::render::models
