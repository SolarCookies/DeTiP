#include "tests/model_check_materials.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/png.h"
#include "install/texture_png.h"
#include "render/models/model_materials.h"

namespace detip::tests {

namespace {

namespace fs = std::filesystem;
namespace install = detip::install;
namespace models = native::render::models;
using json = nlohmann::json;

constexpr uint32_t kGlbJsonChunk = 0x4E4F534A, kGlbBinaryChunk = 0x004E4942;
constexpr uint8_t kColourPasses[] = {0x1, 0x2, 0x4};
constexpr uint32_t kDoubleSided = 0x1;
constexpr uint32_t kRepeat = 10497, kClampToEdge = 33071;
constexpr double kOpaqueCutoff = 128.0 / 255.0, kCoverageCutoff = 0.5;
constexpr std::string_view kPreferred[] = {"defaultwithdualshadowmapping", "default", "defaultwithshadowmapping"};
constexpr const char* kUsageNames[] = {"POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD", "TANGENT", "BINORMAL", "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH", "SAMPLE"};

std::string Lower(std::string_view text) {
  std::string out(text);
  std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return out;
}

// An element's usage and index from its attribute name ("POSITION", "_TEXCOORD1", "_NORMAL0_AT6").
std::optional<std::pair<uint8_t, uint8_t>> UsageOf(std::string name) {
  if (name == "POSITION") return std::pair<uint8_t, uint8_t>{0, 0};
  if (!name.starts_with('_')) return std::nullopt;
  name = name.substr(1, name.find("_AT", 1) == std::string::npos ? std::string::npos : name.find("_AT", 1) - 1);
  size_t digits = name.size();
  while (digits > 0 && std::isdigit(static_cast<unsigned char>(name[digits - 1]))) --digits;
  if (digits == name.size()) return std::nullopt;
  for (uint8_t u = 0; u < std::size(kUsageNames); ++u) {
    if (name.substr(0, digits) == kUsageNames[u]) return std::pair<uint8_t, uint8_t>{u, uint8_t(std::stoi(name.substr(digits)))};
  }
  return std::nullopt;
}

// The roles a viewer shows.
bool Shown(models::TextureRole role) {
  using R = models::TextureRole;
  return role == R::kAlbedo || role == R::kFurColour || role == R::kAlbedoLayer || role == R::kNormal || role == R::kEmissive;
}

// The draw state of a pass, by node index.
struct State {
  int vertex_shader = -1, vertex_buffer = -1, pixel_shader = -1, shader_params = -1;
};

// One glb's check.
class GlbCheck {
 public:
  GlbCheck(const models::MaterialTable& table, const json& doc, std::span<const uint8_t> binary, const fs::path& content, const std::string& name, Failures& failures)
      : table_(table), doc_(doc), ext_(doc.at("extensions").at("DETIP_scenegraph")), binary_(binary), content_(content), name_(name), failures_(failures) {}

  void Run(uint64_t& primitives, uint64_t& materials, uint64_t& textures, uint64_t& images, uint64_t& uv_values) {
    CheckImages();
    images += doc_.value("images", json::array()).size();
    if (ext_.contains("nodes") && !ext_.at("nodes").empty()) Walk(0, 0, 0xFF);  // a model's extras have no draw nodes
    primitives += primitives_;
    materials += materials_;
    textures += textures_;
    uv_values += uv_values_;
  }

 private:
  template <typename... Args>
  void Fail(const char* format, Args... args) {
    failures_.Fail((std::string("%s: ") + format).c_str(), name_.c_str(), args...);
  }

  // Every image is a PNG embedded in the binary chunk that decodes; nothing names a file outside the glb, and no
  // extension but DETIP_scenegraph is used.
  void CheckImages() {
    const json images = doc_.value("images", json::array());
    for (size_t i = 0; i < images.size(); ++i) {
      const json& image = images.at(i);
      if (image.contains("uri") || !image.contains("bufferView") || image.value("mimeType", "") != "image/png") {
        Fail("image %zu is not a PNG embedded in the binary chunk", i);
        continue;
      }
      const json& view = doc_.at("bufferViews").at(image.at("bufferView").get<uint32_t>());
      const size_t offset = view.value("byteOffset", size_t(0)), length = view.at("byteLength").get<size_t>();
      std::string why;
      if (offset % 4 != 0 || offset + length > binary_.size()) Fail("image %zu's buffer view is not a 4 byte aligned part of the binary chunk", i);
      else if (std::optional<install::PngImage> png = install::DecodePng(binary_.subspan(offset, length), &why)) decoded_[uint32_t(i)] = std::move(*png);
      else Fail("image %zu does not decode: %s", i, why.c_str());
    }
    for (const json& buffer : doc_.value("buffers", json::array())) {
      if (buffer.contains("uri")) Fail("a buffer names a file outside the glb");
    }
    for (const char* list : {"extensionsUsed", "extensionsRequired"}) {
      for (const json& extension : doc_.value(list, json::array())) {
        if (extension != "DETIP_scenegraph") Fail("%s names %s", list, extension.dump().c_str());
      }
    }
  }

  void Walk(uint32_t index, int depth, uint8_t passes) {
    const json& node = ext_.at("nodes").at(index);
    const uint8_t walked = depth == 0 ? passes : uint8_t(passes & node.value("pass_mask", 0));
    const std::string type = node.value("type", "");
    for (size_t p = 0; p < std::size(kColourPasses); ++p) {
      if ((walked & kColourPasses[p]) == 0) continue;
      if (type == "vertex_shader") states_[p].vertex_shader = int(index);
      if (type == "vertex_buffer") states_[p].vertex_buffer = int(index);
      if (type == "pixel_shader") states_[p].pixel_shader = int(index);
      if (type == "shader_params") states_[p].shader_params = int(index);
    }
    if ((type == "geometry" || type == "fur_geometry") && node.contains("mesh")) Draw(node, walked);
    for (const json& child : node.value("children", json::array())) Walk(child.get<uint32_t>(), depth + 1, walked);
  }

  std::optional<uint64_t> Hash(int node, uint32_t technique) const {
    if (node < 0) return std::nullopt;
    const json& list = ext_.at("nodes").at(size_t(node)).at("techniques");
    if (technique >= list.size() || list[technique].is_null()) return std::nullopt;
    return std::stoull(list[technique].at("hash").get<std::string>(), nullptr, 16);
  }

  // The techniques in a viewer's order: the preferred ones, then the other lit ones.
  std::vector<uint32_t> Techniques() const {
    std::vector<std::string> names;
    for (const json& n : ext_.value("techniques", json::array())) names.push_back(Lower(n.get<std::string>()));
    std::vector<uint32_t> order;
    for (const std::string_view wanted : kPreferred) {
      for (uint32_t i = 0; i < names.size(); ++i) {
        if (names[i] == wanted && std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
      }
    }
    for (uint32_t i = 0; i < names.size(); ++i) {
      if (names[i].starts_with("default") && std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
    }
    return order;
  }

  // The floats of an accessor of the binary chunk.
  std::vector<float> Floats(uint32_t accessor, uint32_t* components) const {
    const json& a = doc_.at("accessors").at(accessor);
    const json& view = doc_.at("bufferViews").at(a.at("bufferView").get<uint32_t>());
    const std::string type = a.at("type");
    *components = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : 4;
    const size_t count = a.at("count").get<size_t>() * *components;
    const size_t offset = view.value("byteOffset", size_t(0)) + a.value("byteOffset", size_t(0));
    std::vector<float> values(count);
    if (offset + count * 4 <= binary_.size()) std::memcpy(values.data(), binary_.data() + offset, count * 4);
    return values;
  }

  const models::MaterialTexture* Role(const models::PixelMaterial& pixel, models::TextureRole role) const {
    for (const models::MaterialTexture& t : pixel.textures) {
      if (t.role == role && t.dimension == 0 && t.uv_set < 4) return &t;
    }
    return nullptr;
  }

  void Draw(const json& node, uint8_t walked) {
    ++primitives_;
    const json& primitive = doc_.at("meshes").at(node.at("mesh").get<uint32_t>()).at("primitives").at(0);
    const auto pass = std::find_if(std::begin(kColourPasses), std::end(kColourPasses), [&](uint8_t bit) { return (walked & bit) != 0; });
    current_pass_ = size_t(pass - std::begin(kColourPasses));
    const State* state = pass != std::end(kColourPasses) ? &states_[current_pass_] : nullptr;
    const bool same_buffer = state != nullptr && state->vertex_buffer == node.value("vertex_buffer", -1);
    // The technique: the first the table has whose shown roles all have a UV set, else the first the table has.
    const models::VertexMaterial* vertex = nullptr;
    const models::PixelMaterial* pixel = nullptr;
    uint32_t technique = 0;
    for (const uint32_t t : state != nullptr && same_buffer ? Techniques() : std::vector<uint32_t>()) {
      const std::optional<uint64_t> vs = Hash(state->vertex_shader, t), ps = Hash(state->pixel_shader, t);
      const models::VertexMaterial* v = vs ? table_.Vertex(*vs) : nullptr;
      const models::PixelMaterial* p = ps ? table_.Pixel(*ps) : nullptr;
      if (v == nullptr || p == nullptr) continue;
      const bool resolved = std::none_of(p->textures.begin(), p->textures.end(), [](const models::MaterialTexture& x) { return Shown(x.role) && x.dimension == 0 && x.uv_set >= 4; });
      if (pixel == nullptr || resolved) {
        vertex = v;
        pixel = p;
        technique = t;
      }
      if (resolved) break;
    }
    if (vertex == nullptr || pixel == nullptr) {
      if (primitive.contains("material")) Fail("geometry node %u has a material, but no lit draw the table knows", node.value("id", 0u));
      return;
    }
    if (!primitive.contains("material")) {
      Fail("geometry node %u has no material", node.value("id", 0u));
      return;
    }
    ++materials_;
    const json& material = doc_.at("materials").at(primitive.at("material").get<uint32_t>());
    json layers = json::array();
    uint8_t coverage = 0;
    if (state->shader_params >= 0) {
      layers = ext_.at("nodes").at(size_t(state->shader_params)).at("layers");
      coverage = ext_.at("nodes").at(size_t(state->shader_params)).value("alpha_to_coverage", uint8_t(0));
    }

    // The roles a viewer shows, as gltf_materials.h says.
    const models::MaterialTexture* base = Role(*pixel, models::TextureRole::kAlbedo);
    if (base == nullptr) base = Role(*pixel, models::TextureRole::kFurColour);
    if (base == nullptr) {
      for (const models::MaterialTexture& t : pixel->textures) {
        if (t.role == models::TextureRole::kAlbedoLayer && (t.layer_blend & models::layer_blend::kActive) && t.dimension == 0 && t.uv_set < 4 && base == nullptr) base = &t;
      }
    }
    // Without a base colour an emissive map is unlit on a black base factor, and in a transparent pass not shown at all
    // (a transparent black base).
    const models::MaterialTexture* emissive = Role(*pixel, models::TextureRole::kEmissive);
    const json& pbr = material.value("pbrMetallicRoughness", json::object());
    const bool has_base = Texture(primitive, base, layers, pbr.contains("baseColorTexture") ? &pbr.at("baseColorTexture") : nullptr, "base colour", node, technique);
    const bool blended = *pass != 0x1;
    const bool emissive_only = !has_base && ExpectedImage(emissive, layers) != nullptr;
    const json factor = pbr.value("baseColorFactor", json::array({1.0, 1.0, 1.0, 1.0}));
    if (emissive_only && factor != json::array({0.0, 0.0, 0.0, blended ? 0.0 : 1.0})) Fail("geometry node %u: an emissive map alone without a black base factor of alpha %d", node.value("id", 0u), blended ? 0 : 1);
    Texture(primitive, Role(*pixel, models::TextureRole::kNormal), layers, material.contains("normalTexture") ? &material.at("normalTexture") : nullptr, "normal", node, technique);
    Texture(primitive, emissive_only && blended ? nullptr : emissive, layers, material.contains("emissiveTexture") ? &material.at("emissiveTexture") : nullptr, "emissive", node, technique);

    // The alpha and the sides.
    const bool fur = base != nullptr && base->role == models::TextureRole::kFurColour;
    const bool alpha_from_base = has_base && !fur && (pixel->alpha == models::AlphaSource::kAlbedo || pixel->alpha == models::AlphaSource::kAlbedoTimesColour0);
    const bool coverage_on = coverage == 1 || coverage == 2;
    const std::string mode = *pass != 0x1 ? "BLEND" : coverage_on || alpha_from_base ? "MASK" : "OPAQUE";
    const double cutoff = coverage_on ? kCoverageCutoff : kOpaqueCutoff;
    if (material.value("alphaMode", std::string("OPAQUE")) != mode) Fail("geometry node %u: alphaMode %s, expected %s", node.value("id", 0u), material.value("alphaMode", std::string("OPAQUE")).c_str(), mode.c_str());
    if (mode == "MASK" && std::abs(material.value("alphaCutoff", 0.5) - cutoff) > 1e-9) Fail("geometry node %u: alphaCutoff %f, expected %f", node.value("id", 0u), material.value("alphaCutoff", 0.5), cutoff);
    const bool double_sided = (node.value("flags", 0u) & kDoubleSided) != 0;
    if (material.value("doubleSided", false) != double_sided) Fail("geometry node %u: doubleSided is not %d", node.value("id", 0u), int(double_sided));

    // A normal where the shader reads one, of unit length.
    const bool reads_normal = std::any_of(vertex->inputs.begin(), vertex->inputs.end(), [](const models::VertexInput& in) { return in.role == models::VertexRole::kNormal && in.fetch_constant == models::kStream0FetchConstant; });
    if (reads_normal != primitive.at("attributes").contains("NORMAL")) Fail("geometry node %u: NORMAL %s, the shader %s one", node.value("id", 0u), reads_normal ? "missing" : "present", reads_normal ? "reads" : "reads no");
    if (primitive.at("attributes").contains("NORMAL")) {
      uint32_t components = 0;
      const std::vector<float> normals = Floats(primitive.at("attributes").at("NORMAL").get<uint32_t>(), &components);
      for (size_t v = 0; v + 2 < normals.size(); v += 3) {
        const float length = std::sqrt(normals[v] * normals[v] + normals[v + 1] * normals[v + 1] + normals[v + 2] * normals[v + 2]);
        if (std::abs(length - 1.0f) > 1e-4f) {
          Fail("geometry node %u: a normal of length %f", node.value("id", 0u), double(length));
          break;
        }
      }
    }
  }

  // The image a role's texture should show: the top level of the installed DDS of the texture slot the layer gives the
  // role's sampler, decoded as its PNG copy is (texture_png.h); null when the layer gives it none, or one without a PNG.
  const install::PngImage* ExpectedImage(const models::MaterialTexture* role, const json& layers) {
    if (role == nullptr || role->slot >= layers.size()) return nullptr;
    const uint32_t slot = layers.at(role->slot).at("texture").get<uint32_t>();
    const json& slots = ext_.at("textures");
    const std::string dds = slot < slots.size() ? slots.at(slot).value("file", "") : std::string();
    if (dds.empty()) return nullptr;
    const auto [found, added] = expected_.try_emplace(dds);
    if (added) {
      std::string why;
      if (const std::optional<std::vector<uint8_t>> bytes = ReadFile(content_ / fs::path(std::u8string(dds.begin(), dds.end())))) found->second = install::TexturePngImage(*bytes, &why);
    }
    return found->second ? &*found->second : nullptr;
  }

  // One role's texture: the material has it exactly when a layer gives the role's sampler a texture with a PNG, its
  // embedded image is that texture's pixels, its sampler wraps as the layer says, and its texCoord's TEXCOORD_n is the
  // role's UV set.
  bool Texture(const json& primitive, const models::MaterialTexture* role, const json& layers, const json* info, const char* what, const json& node, uint32_t technique) {
    const uint32_t id = node.value("id", 0u);
    const install::PngImage* expected = ExpectedImage(role, layers);
    if ((expected == nullptr) != (info == nullptr)) {
      Fail("geometry node %u: the %s texture is %s, the draw %s one", id, what, info ? "there" : "missing", expected == nullptr ? "binds no" : "binds");
      return false;
    }
    if (info == nullptr) return false;
    ++textures_;
    const json& texture = doc_.at("textures").at(info->at("index").get<uint32_t>());
    const auto image = decoded_.find(texture.at("source").get<uint32_t>());
    const bool same = image != decoded_.end() && image->second.width == expected->width && image->second.height == expected->height && image->second.channels == expected->channels && image->second.pixels == expected->pixels;
    if (!same) Fail("geometry node %u: the %s texture's embedded image is not its DDS's top level", id, what);
    const uint16_t flags = layers.at(role->slot).at("flags").get<uint16_t>();
    const json& sampler = doc_.at("samplers").at(texture.at("sampler").get<uint32_t>());
    if (sampler.value("wrapS", 0u) != ((flags & 1) ? kRepeat : kClampToEdge) || sampler.value("wrapT", 0u) != ((flags & 2) ? kRepeat : kClampToEdge)) Fail("geometry node %u: the %s texture's sampler does not wrap as flags %u say", id, what, flags);
    CheckUv(primitive, *role, info->value("texCoord", 0u), node, technique, what);
    return true;
  }

  // TEXCOORD_n against the vertex buffer's element of the role's UV set, swizzled as the technique fetches it.
  void CheckUv(const json& primitive, const models::MaterialTexture& role, uint32_t texcoord, const json& node, uint32_t technique, const char* what) {
    const uint32_t id = node.value("id", 0u);
    const std::string attribute = "TEXCOORD_" + std::to_string(texcoord);
    if (!primitive.at("attributes").contains(attribute)) {
      Fail("geometry node %u: the %s texture reads %s, which the primitive lacks", id, what, attribute.c_str());
      return;
    }
    const json& buffer = ext_.at("nodes").at(node.at("vertex_buffer").get<uint32_t>());
    const json& shader = ext_.at("nodes").at(size_t(states_[current_pass_].vertex_shader));
    const json& fetches = shader.at("techniques").at(technique).at("inputs");
    const models::VertexMaterial* vertex = table_.Vertex(std::stoull(shader.at("techniques").at(technique).at("hash").get<std::string>(), nullptr, 16));
    const auto input = std::find_if(vertex->inputs.begin(), vertex->inputs.end(), [&](const models::VertexInput& in) { return in.role == models::VertexRole::kUv && in.set == role.uv_set && in.fetch_constant == models::kStream0FetchConstant; });
    if (input == vertex->inputs.end()) {
      Fail("geometry node %u: the shader has no input of UV set %u", id, role.uv_set);
      return;
    }
    std::optional<uint32_t> source;
    for (const json& element : buffer.value("elements", json::array())) {
      const auto usage = UsageOf(element.value("attribute", ""));
      if (usage && usage->first == input->usage && usage->second == input->usage_index) {
        source = element.at("accessor").get<uint32_t>();
        break;
      }
    }
    uint16_t swizzle = 03210;
    for (const json& fetch : fetches) {
      if (fetch.value("stream", 0u) == 0 && fetch.value("usage", "") == kUsageNames[input->usage] && fetch.value("usage_index", 0u) == input->usage_index) {
        swizzle = uint16_t(std::stoul(fetch.at("swizzle").get<std::string>(), nullptr, 8));
        break;
      }
    }
    if (!source) {
      Fail("geometry node %u: no element of the UV set's usage", id);
      return;
    }
    uint32_t raw_components = 0, uv_components = 0;
    const std::vector<float> raw = Floats(*source, &raw_components);
    const std::vector<float> uv = Floats(primitive.at("attributes").at(attribute).get<uint32_t>(), &uv_components);
    if (uv_components != 2 || uv.size() / 2 != raw.size() / raw_components) {
      Fail("geometry node %u: %s has %zu values of %u, its element %zu of %u", id, attribute.c_str(), uv.size(), uv_components, raw.size(), raw_components);
      return;
    }
    for (size_t v = 0; v < uv.size() / 2; ++v) {
      float in[4] = {0.0f, 0.0f, 0.0f, 1.0f};
      for (uint32_t c = 0; c < raw_components && c < 4; ++c) in[c] = raw[v * raw_components + c];
      for (uint32_t c = 0; c < 2; ++c) {
        const uint32_t select = swizzle >> (3 * c) & 7;
        const float expected = select < 4 ? in[select] : select == 5 ? 1.0f : 0.0f;
        if (std::bit_cast<uint32_t>(expected) != std::bit_cast<uint32_t>(uv[v * 2 + c])) {
          Fail("geometry node %u: %s vertex %zu component %u is %f, expected %f", id, attribute.c_str(), v, c, double(uv[v * 2 + c]), double(expected));
          return;
        }
        ++uv_values_;
      }
    }
  }

  const models::MaterialTable& table_;
  const json& doc_;
  const json& ext_;
  std::span<const uint8_t> binary_;
  const fs::path& content_;
  const std::string& name_;
  Failures& failures_;
  std::array<State, std::size(kColourPasses)> states_;
  std::map<uint32_t, install::PngImage> decoded_;                        // the embedded images, by index
  std::map<std::string, std::optional<install::PngImage>> expected_;     // the installed DDS files' images, by file
  size_t current_pass_ = 0;  // the pass of the draw being checked: the first colour pass its geometry is walked in
  uint64_t primitives_ = 0, materials_ = 0, textures_ = 0, uv_values_ = 0;
};

}  // namespace

struct GltfMaterialCheck::Table {
  models::MaterialTable table;
};

GltfMaterialCheck::GltfMaterialCheck() : table_(std::make_unique<Table>()) {}
GltfMaterialCheck::~GltfMaterialCheck() = default;

bool GltfMaterialCheck::Open(const fs::path& table) { return table_->table.Open(table); }

void GltfMaterialCheck::Check(std::span<const uint8_t> glb, const fs::path& content, const std::string& name, Failures& failures) {
  uint32_t header[5] = {};
  if (glb.size() < sizeof(header)) {
    failures.Fail("%s: the glb is cut short", name.c_str());
    return;
  }
  std::memcpy(header, glb.data(), sizeof(header));
  const size_t json_end = 20 + size_t(header[3]);
  if (header[4] != kGlbJsonChunk || json_end > glb.size()) {
    failures.Fail("%s: the glb has no json chunk", name.c_str());
    return;
  }
  const json doc = json::parse(glb.begin() + 20, glb.begin() + std::ptrdiff_t(json_end), nullptr, false);
  if (doc.is_discarded() || !doc.contains("extensions")) {
    failures.Fail("%s: the glb's json does not parse", name.c_str());
    return;
  }
  std::span<const uint8_t> binary;
  if (json_end + 8 <= glb.size()) {
    uint32_t chunk[2];
    std::memcpy(chunk, glb.data() + json_end, sizeof(chunk));
    if (chunk[1] == kGlbBinaryChunk && json_end + 8 + chunk[0] <= glb.size()) binary = glb.subspan(json_end + 8, chunk[0]);
  }
  try {
    GlbCheck(table_->table, doc, binary, content, name, failures).Run(primitives_, materials_, textures_, images_, uv_values_);
  } catch (const json::exception& error) {
    failures.Fail("%s: the glb's glTF is not as the check reads it: %s", name.c_str(), error.what());
  }
}

}  // namespace detip::tests
