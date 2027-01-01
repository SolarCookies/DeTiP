// The model material table read from its packed file (model_materials.h), as the old game's material_table.cpp read it.

#include "render/models/model_materials.h"

#include <cstring>
#include <fstream>
#include <iterator>

#include "render/render_log.h"

namespace detip::native::render::models {

namespace {

constexpr uint32_t kVersion = 6;

// A little endian reader over the packed table that stops at the end instead of reading past it.
class Reader {
 public:
  explicit Reader(const std::vector<uint8_t>& data) : data_(data) {}

  template <typename T>
  T Get() {
    T value{};
    if (at_ + sizeof(T) <= data_.size()) {
      std::memcpy(&value, data_.data() + at_, sizeof(T));
    } else {
      failed_ = true;
    }
    at_ += sizeof(T);
    return value;
  }

  bool failed() const { return failed_; }

 private:
  const std::vector<uint8_t>& data_;
  size_t at_ = 0;
  bool failed_ = false;
};

// A vertex shader's entry: its flags, then each input (usage, index, role, set, the fetch's format, format flags, fetch
// constant, exponent adjust, offset and stride in words, swizzle, components, a pad byte), then the UV animation rows,
// the tessellation's displacement and the fur stiffness of a fur physics prepass shader. Only what the native draw
// reads is kept of a fetch: the glb has each model's own.
void ReadVertex(Reader& in, VertexMaterial& m) {
  const uint8_t count = in.Get<uint8_t>();
  const uint8_t flags = in.Get<uint8_t>();
  in.Get<uint16_t>();
  m.specular_scale = flags & 1;
  m.skinned = flags & 6;
  m.direct_bones = flags & 4;
  m.billboard = flags & 8;
  m.tessellated = flags & 16;
  for (uint8_t i = 0; i < count; ++i) {
    VertexInput input;
    input.usage = in.Get<uint8_t>();
    input.usage_index = in.Get<uint8_t>();
    input.role = VertexRole(in.Get<uint8_t>());
    input.set = in.Get<uint8_t>();
    in.Get<uint8_t>();   // format
    in.Get<uint8_t>();   // signed, integer
    input.fetch_constant = in.Get<uint8_t>();
    in.Get<int8_t>();    // exponent adjust
    in.Get<uint16_t>();  // offset
    in.Get<uint16_t>();  // stride
    in.Get<uint16_t>();  // swizzle
    input.components = in.Get<uint8_t>();
    in.Get<uint8_t>();
    m.inputs.push_back(input);
  }
  for (auto& rows : m.uv_animation_rows) {
    rows[0] = in.Get<uint8_t>();
    rows[1] = in.Get<uint8_t>();
  }
  m.displacement_slot = in.Get<uint8_t>();
  m.displacement_uv_set = in.Get<uint8_t>();
  m.displacement_rows[0] = in.Get<uint8_t>();
  m.displacement_rows[1] = in.Get<uint8_t>();
  m.fur_stiffness = in.Get<float>();
}

void ReadPixel(Reader& in, PixelMaterial& m) {
  m.features = in.Get<uint32_t>();
  m.shadow = ShadowTechnique(in.Get<uint8_t>());
  m.alpha = AlphaSource(in.Get<uint8_t>());
  m.bools = in.Get<uint8_t>();
  const uint8_t count = in.Get<uint8_t>();
  m.specular = SpecularFactor(in.Get<uint8_t>());
  const uint8_t flags = in.Get<uint8_t>();
  m.fits_uber = flags & 1;
  m.alpha_test_channel = (flags >> 1) & 3;
  m.factors = in.Get<uint16_t>();
  for (uint8_t i = 0; i < count; ++i) {
    MaterialTexture t;
    t.slot = in.Get<uint8_t>();
    t.role = TextureRole(in.Get<uint8_t>());
    t.uv_set = in.Get<uint8_t>();
    t.dimension = in.Get<uint8_t>();
    t.layer_blend = in.Get<uint16_t>();
    t.layer_other = in.Get<uint8_t>();
    t.products = in.Get<uint8_t>();
    m.textures.push_back(t);
  }
}

}  // namespace

const MaterialTexture* PixelMaterial::Find(TextureRole role) const {
  for (const MaterialTexture& texture : textures) {
    if (texture.role == role) {
      return &texture;
    }
  }
  return nullptr;
}

bool MaterialTable::Open(const std::filesystem::path& file) {
  vertex_.clear();
  pixel_.clear();
  std::ifstream stream(file, std::ios::binary);
  const std::vector<uint8_t> data((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  Reader in(data);
  const uint32_t magic = in.Get<uint32_t>();
  const uint32_t version = in.Get<uint32_t>();
  const uint32_t vertex_count = in.Get<uint32_t>();
  const uint32_t pixel_count = in.Get<uint32_t>();
  if (in.failed() || std::memcmp(&magic, "TNMT", 4) != 0 || version != kVersion) {
    LogError("models: the material table {} is missing or not version {}, so no model draws", file.string(), kVersion);
    return false;
  }
  for (uint32_t s = 0; s < vertex_count && !in.failed(); ++s) {
    const uint64_t hash = in.Get<uint64_t>();
    ReadVertex(in, vertex_[hash]);
  }
  for (uint32_t s = 0; s < pixel_count && !in.failed(); ++s) {
    const uint64_t hash = in.Get<uint64_t>();
    ReadPixel(in, pixel_[hash]);
  }
  if (in.failed()) {
    LogError("models: the material table {} is cut short", file.string());
    vertex_.clear();
    pixel_.clear();
    return false;
  }
  LogInfo("models: material table of {} vertex and {} pixel shaders", vertex_.size(), pixel_.size());
  return true;
}

const VertexMaterial* MaterialTable::Vertex(uint64_t hash) const {
  const auto it = vertex_.find(hash);
  return it == vertex_.end() ? nullptr : &it->second;
}

const PixelMaterial* MaterialTable::Pixel(uint64_t hash) const {
  const auto it = pixel_.find(hash);
  return it == pixel_.end() ? nullptr : &it->second;
}

}  // namespace detip::native::render::models
