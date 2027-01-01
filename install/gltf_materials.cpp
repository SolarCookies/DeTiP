#include "install/gltf_materials.h"

#include <algorithm>

namespace detip::install {

namespace {

constexpr std::string_view kPngMimeType = "image/png";

// The game's surfaces are not metal, and its specular is a soft highlight.
constexpr double kMetallic = 0.0;
constexpr double kRoughness = 0.8;

// The opaque passes' alpha test reference (render/models/model_constants.cpp) and alpha to coverage's threshold.
constexpr double kAlphaTestCutoff = 128.0 / 255.0;
constexpr double kAlphaToCoverageCutoff = 0.5;
constexpr uint8_t kAlphaToCoverageHalf = 1, kAlphaToCoverageDither = 2;

// ndShaderParamsLayer_s.flags: the coordinates wrap rather than clamp.
constexpr uint16_t kLayerWrapU = 0x1, kLayerWrapV = 0x2;

// glTF sampler values.
constexpr uint32_t kGltfLinear = 9729, kGltfLinearMipmapLinear = 9987, kGltfRepeat = 10497, kGltfClampToEdge = 33071;

// The game's UV sets (NativeVertex has four).
constexpr uint8_t kUvSets = 4;

// The first texture of a role the shader samples in 2D with one of the vertex's UV sets; null when it has none.
const MaterialTexture* FindRole(const PixelMaterial& pixel, TextureRole role) {
  const auto found = std::find_if(pixel.textures.begin(), pixel.textures.end(), [&](const MaterialTexture& t) { return t.role == role && t.dimension == kDimension2D && t.uv_set < kUvSets; });
  return found == pixel.textures.end() ? nullptr : &*found;
}

// The texture a viewer shows as the base colour: the albedo, else the fur's colour, else the first albedo layer drawn.
const MaterialTexture* BaseColour(const PixelMaterial& pixel) {
  if (const MaterialTexture* albedo = FindRole(pixel, TextureRole::kAlbedo)) return albedo;
  if (const MaterialTexture* fur = FindRole(pixel, TextureRole::kFurColour)) return fur;
  const auto layer = std::find_if(pixel.textures.begin(), pixel.textures.end(), [](const MaterialTexture& t) { return t.role == TextureRole::kAlbedoLayer && (t.layer_blend & kLayerActive) && t.dimension == kDimension2D && t.uv_set < kUvSets; });
  return layer == pixel.textures.end() ? nullptr : &*layer;
}

// The roles a viewer shows.
bool ShownRole(TextureRole role) {
  return role == TextureRole::kAlbedo || role == TextureRole::kFurColour || role == TextureRole::kAlbedoLayer || role == TextureRole::kNormal || role == TextureRole::kEmissive;
}

}  // namespace

bool ViewerRolesResolved(const PixelMaterial& pixel) {
  return std::none_of(pixel.textures.begin(), pixel.textures.end(), [](const MaterialTexture& t) { return ShownRole(t.role) && t.dimension == kDimension2D && t.uv_set >= kUvSets; });
}

DrawMaterial GltfMaterials::For(const DrawBinding& draw) {
  DrawMaterial out;
  const auto texcoord = [&](uint8_t uv_set) {
    const auto found = std::find(out.uv_sets.begin(), out.uv_sets.end(), uv_set);
    if (found != out.uv_sets.end()) return uint32_t(found - out.uv_sets.begin());
    out.uv_sets.push_back(uv_set);
    return uint32_t(out.uv_sets.size() - 1);
  };
  const PixelMaterial& pixel = *draw.pixel;
  const MaterialTexture* base_role = BaseColour(pixel);
  const std::optional<TextureRef> base = Texture(draw, base_role);
  const std::optional<TextureRef> normal = Texture(draw, FindRole(pixel, TextureRole::kNormal));
  // An emissive map alone (no base colour) is unlit: its colour on a black base. Drawn in a transparent pass (the blob
  // shadows under the plants and props, white on black with no alpha) it blends in a way glTF has no mode for, so a
  // viewer is given it fully transparent rather than as a black square.
  const std::optional<TextureRef> emissive_map = Texture(draw, FindRole(pixel, TextureRole::kEmissive));
  const bool emissive_only = !base && emissive_map;
  const std::optional<TextureRef> emissive = emissive_only && draw.blended ? std::nullopt : emissive_map;

  nlohmann::json material = nlohmann::json::object();
  nlohmann::json pbr = {{"metallicFactor", kMetallic}, {"roughnessFactor", kRoughness}};
  if (base) pbr["baseColorTexture"] = {{"index", base->texture}, {"texCoord", texcoord(base->uv_set)}};
  if (emissive_only) pbr["baseColorFactor"] = {0.0, 0.0, 0.0, draw.blended ? 0.0 : 1.0};
  material["pbrMetallicRoughness"] = std::move(pbr);
  if (normal) material["normalTexture"] = {{"index", normal->texture}, {"texCoord", texcoord(normal->uv_set)}};
  if (emissive) {
    material["emissiveTexture"] = {{"index", emissive->texture}, {"texCoord", texcoord(emissive->uv_set)}};
    material["emissiveFactor"] = {1.0, 1.0, 1.0};
  }

  // The alpha as the game's passes treat it. The fur's base draw is opaque whatever its colour's alpha.
  const bool fur = base_role != nullptr && base_role->role == TextureRole::kFurColour;
  const bool alpha_from_base = base && !fur && (pixel.alpha == AlphaSource::kAlbedo || pixel.alpha == AlphaSource::kAlbedoTimesColour0);
  if (draw.blended) {
    material["alphaMode"] = "BLEND";
  } else if (draw.alpha_to_coverage == kAlphaToCoverageHalf || draw.alpha_to_coverage == kAlphaToCoverageDither) {
    material["alphaMode"] = "MASK";
    material["alphaCutoff"] = kAlphaToCoverageCutoff;
  } else if (alpha_from_base) {
    material["alphaMode"] = "MASK";
    material["alphaCutoff"] = kAlphaTestCutoff;
  }
  if (draw.double_sided) material["doubleSided"] = true;
  // Named after the texture slot its colour comes from.
  const std::optional<TextureRef>& colour = base ? base : emissive_map;
  material["name"] = colour && !slots_[colour->slot].name.empty() ? slots_[colour->slot].name : std::string("untextured");

  const std::string key = material.dump();
  const auto [found, added] = material_index_.try_emplace(key, uint32_t(materials_.size()));
  if (added) materials_.push_back(std::move(material));
  out.material = found->second;
  return out;
}

void GltfMaterials::Write(nlohmann::json& gltf) const {
  if (materials_.empty()) return;
  gltf["materials"] = materials_;
  if (textures_.empty()) return;
  gltf["textures"] = textures_;
  gltf["images"] = images_;
  gltf["samplers"] = samplers_;
}

// The texture a sampler of a role reads, by the layer of the draw's shader params node it samples; none when the
// shader has no such role, or the layer names no texture the install has or one without a PNG (a cube map).
std::optional<GltfMaterials::TextureRef> GltfMaterials::Texture(const DrawBinding& draw, const MaterialTexture* role) {
  if (role == nullptr || role->slot >= draw.layers.size()) return std::nullopt;
  const SamplerLayer& layer = draw.layers[role->slot];
  if (layer.slot >= slots_.size() || slots_[layer.slot].texture.empty()) return std::nullopt;
  const MaterialSlot& slot = slots_[layer.slot];
  const std::optional<uint32_t> image = Image(slot.texture);
  if (!image) return std::nullopt;
  const uint32_t sampler = Sampler(layer.flags);
  const auto [found, added] = texture_index_.try_emplace({layer.slot, sampler}, uint32_t(textures_.size()));
  if (added) {
    nlohmann::json texture = {{"sampler", sampler}, {"source", *image}};
    if (!slot.name.empty()) texture["name"] = slot.name;
    textures_.push_back(std::move(texture));
  }
  return TextureRef{found->second, role->uv_set, layer.slot};
}

// A texture's image: its PNG embedded as a buffer view of the glb's binary chunk, once for each texture; none when it
// has no PNG.
std::optional<uint32_t> GltfMaterials::Image(const std::string& texture) {
  const auto [found, added] = image_index_.try_emplace(texture);
  if (added) {
    if (const PngBytes png = pngs_(texture)) {
      found->second = uint32_t(images_.size());
      images_.push_back({{"bufferView", glb_.View(*png, 0)}, {"mimeType", kPngMimeType}, {"name", texture}});
    }
  }
  return found->second;
}

uint32_t GltfMaterials::Sampler(uint16_t flags) {
  const uint32_t wrap_s = (flags & kLayerWrapU) != 0 ? kGltfRepeat : kGltfClampToEdge;
  const uint32_t wrap_t = (flags & kLayerWrapV) != 0 ? kGltfRepeat : kGltfClampToEdge;
  const auto [found, added] = sampler_index_.try_emplace({wrap_s, wrap_t}, uint32_t(samplers_.size()));
  if (added) samplers_.push_back({{"magFilter", kGltfLinear}, {"minFilter", kGltfLinearMipmapLinear}, {"wrapS", wrap_s}, {"wrapT", wrap_t}});
  return found->second;
}

}  // namespace detip::install
