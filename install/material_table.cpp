#include "install/material_table.h"

#include <cstring>
#include <format>
#include <fstream>
#include <iterator>

#include "core/program_folder.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 6;
constexpr std::string_view kProgramFile = "model_materials.bin";

// A little endian reader over the packed table that stops at the end instead of reading past it.
class Reader {
 public:
  explicit Reader(const std::vector<uint8_t>& data) : data_(data) {}

  template <typename T>
  T Get() {
    T value{};
    if (at_ + sizeof(T) <= data_.size()) std::memcpy(&value, data_.data() + at_, sizeof(T));
    else failed_ = true;
    at_ += sizeof(T);
    return value;
  }

  bool failed() const { return failed_; }

 private:
  const std::vector<uint8_t>& data_;
  size_t at_ = 0;
  bool failed_ = false;
};

// A vertex shader's entry: its input count and flags, then each input (usage, index, role, set, the fetch's format and
// its flags, fetch constant, exponent adjust, offset and stride in words, swizzle, components, a pad byte), then the UV
// animation rows, the tessellation's displacement and a fur physics prepass shader's stiffness, which the materials do
// not need.
void ReadVertex(Reader& in, VertexMaterial& m) {
  const uint8_t count = in.Get<uint8_t>();
  in.Get<uint8_t>();   // flags
  in.Get<uint16_t>();
  for (uint8_t i = 0; i < count; ++i) {
    MaterialVertexInput input;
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
    in.Get<uint8_t>();   // components
    in.Get<uint8_t>();
    m.inputs.push_back(input);
  }
  for (int i = 0; i < 8; ++i) in.Get<uint8_t>();  // the UV animation rows of four sets
  in.Get<uint32_t>();                               // the displacement's slot, UV set and rows
  in.Get<float>();                                  // a fur physics prepass shader's stiffness
}

// A pixel shader's entry: features, shadow technique, alpha source, bools, texture count, specular factor, flags,
// factors, then each texture (slot, role, UV set, dimension, layer blend, layer other, products).
void ReadPixel(Reader& in, PixelMaterial& m) {
  in.Get<uint32_t>();  // features
  in.Get<uint8_t>();   // shadow technique
  m.alpha = AlphaSource(in.Get<uint8_t>());
  in.Get<uint8_t>();   // bools
  const uint8_t count = in.Get<uint8_t>();
  in.Get<uint8_t>();   // specular factor
  in.Get<uint8_t>();   // flags
  in.Get<uint16_t>();  // factors
  for (uint8_t i = 0; i < count; ++i) {
    MaterialTexture t;
    t.slot = in.Get<uint8_t>();
    t.role = TextureRole(in.Get<uint8_t>());
    t.uv_set = in.Get<uint8_t>();
    t.dimension = in.Get<uint8_t>();
    t.layer_blend = in.Get<uint16_t>();
    in.Get<uint8_t>();  // layer other
    in.Get<uint8_t>();  // products
    m.textures.push_back(t);
  }
}

std::filesystem::path ProgramFolder() {
#if defined(_WIN32)
  std::wstring path(MAX_PATH, L'\0');
  for (;;) {
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (length == 0) return std::filesystem::current_path();
    if (length < path.size()) {
      path.resize(length);
      return std::filesystem::path(path).parent_path();
    }
    path.resize(path.size() * 2);
  }
#else
  return native::ProgramFolder();
#endif
}

std::filesystem::path& ProgramDataFolder() {
  static std::filesystem::path folder;
  return folder;
}

}  // namespace

void SetProgramDataFolder(const std::filesystem::path& folder) {
  ProgramDataFolder() = folder;
}

bool MaterialTable::Open(const std::filesystem::path& file, std::string* why) {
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
    *why = std::format("the material table {} is missing or not version {}", file.string(), kVersion);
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
    vertex_.clear();
    pixel_.clear();
    *why = std::format("the material table {} is cut short", file.string());
    return false;
  }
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

const ProgramMaterials& ProgramMaterialTable() {
  static const ProgramMaterials materials = [] {
    ProgramMaterials loaded;
    const std::filesystem::path folder = ProgramDataFolder().empty() ? ProgramFolder() / "data" : ProgramDataFolder();
    loaded.table.Open(folder / kProgramFile, &loaded.problem);
    return loaded;
  }();
  return materials;
}

}  // namespace detip::install
