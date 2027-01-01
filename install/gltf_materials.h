#pragma once

// The glTF materials of a model's glb (docs/native_install.md 2.3, glTF materials), for model viewers: the game reads
// only the DETIP_scenegraph extension, so these change nothing it draws.
//
// A draw binds what the game's walk of the scene graph leaves at its geometry node: the pixel shader of the lit
// technique, whose material table entry gives each sampler's role and UV set, and the shader params node's layers,
// which give each sampler's texture slot and wrap. The roles a glTF material can show:
//
//   base colour   the albedo; without one the fur's colour (the fur base draw), else the first active albedo layer
//   normal        the normal map
//   emissive      the emissive map (the game adds it to the lit colour)
//
// A draw with an emissive map and no base colour shows the map unlit on a black base; one of a transparent pass (the
// blob shadows under the plants and props: white on black, no alpha, drawn with a blend glTF has no mode for) is made
// fully transparent. The other roles (ramps, environment cubes, masks, multiplies, shadows) have no glTF counterpart
// and are left out.
// The alpha: a draw of a transparent pass blends (BLEND); an opaque draw is cut where the game's alpha test cuts it
// (MASK at 128/255, the opaque passes' reference) when its alpha is the base colour's, or at a half with alpha to
// coverage; else it is OPAQUE. Each texture's image is its PNG (texture_png.h) embedded in the glb's binary chunk, so the
// glb names no file outside itself and a viewer that loads it from memory shows its textures.

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/gltf.h"
#include "install/material_table.h"
#include "install/texture_pngs.h"

namespace detip::install {

// A texture slot of the model's scene graph: its name and the texture asset it holds (a shared texture's name,
// "<model>#<index>" for a private one; empty when it holds none the install has).
struct MaterialSlot {
  std::string name;
  std::string texture;
};

// A texture asset's PNG by its name; null when it has none.
using TexturePngSource = std::function<PngBytes(const std::string& texture)>;

// One sampler of a shader params node: the texture slot it reads and its wrap flags.
struct SamplerLayer {
  uint16_t slot = 0;
  uint16_t flags = 0;
};

// What a geometry node is drawn with.
struct DrawBinding {
  const PixelMaterial* pixel = nullptr;
  std::span<const SamplerLayer> layers;
  uint8_t alpha_to_coverage = 0;  // the shader params node's mode: 1 a half as the threshold, 2 dithered, else off
  bool blended = false;           // drawn in a transparent pass
  bool double_sided = false;      // the geometry node's double sided flag
};

// A draw's glTF material and the UV sets its textures read, in TEXCOORD order: texCoord n of the material is the
// game's UV set uv_sets[n].
struct DrawMaterial {
  uint32_t material = 0;
  std::vector<uint8_t> uv_sets;
};

// Whether every texture of a role a viewer shows (albedo, fur colour, albedo layer, normal, emissive) that the shader
// samples in 2D has a UV set of the vertex. The material table leaves a few unresolved in one technique and not in
// another (the logo props' albedo in the dual shadow one), so a draw's technique is chosen with all of them resolved
// where one is.
bool ViewerRolesResolved(const PixelMaterial& pixel);

class GltfMaterials {
 public:
  // `slots` are the scene graph's texture slots in order; the images go into `glb`'s binary chunk, their PNGs from `pngs`.
  GltfMaterials(std::vector<MaterialSlot> slots, GlbWriter& glb, TexturePngSource pngs) : slots_(std::move(slots)), glb_(glb), pngs_(std::move(pngs)) {}

  // The material of a draw, made once for each different one.
  DrawMaterial For(const DrawBinding& draw);

  // Adds the materials, textures, images and samplers to the glTF document; nothing when no draw had a material.
  void Write(nlohmann::json& gltf) const;

  size_t material_count() const { return materials_.size(); }

 private:
  struct TextureRef {
    uint32_t texture = 0;
    uint8_t uv_set = 0;
    uint16_t slot = 0;  // the scene graph's texture slot
  };

  std::optional<TextureRef> Texture(const DrawBinding& draw, const MaterialTexture* role);
  std::optional<uint32_t> Image(const std::string& texture);
  uint32_t Sampler(uint16_t flags);

  std::vector<MaterialSlot> slots_;
  GlbWriter& glb_;
  TexturePngSource pngs_;
  nlohmann::json materials_ = nlohmann::json::array();
  nlohmann::json textures_ = nlohmann::json::array();
  nlohmann::json images_ = nlohmann::json::array();
  nlohmann::json samplers_ = nlohmann::json::array();
  std::map<std::string, uint32_t> material_index_;           // by the material's json
  std::map<std::pair<uint16_t, uint32_t>, uint32_t> texture_index_;  // by slot and sampler
  std::map<std::string, std::optional<uint32_t>> image_index_;  // by texture, none for one without a PNG
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> sampler_index_;  // by wrapS and wrapT
};

}  // namespace detip::install
