#include "install/gltf.h"

#include <algorithm>
#include <cstring>
#include <limits>

namespace detip::install {

namespace {

constexpr uint32_t kGlbMagic = 0x46546C67;    // "glTF"
constexpr uint32_t kGlbVersion = 2;
constexpr uint32_t kChunkJson = 0x4E4F534A;   // "JSON"
constexpr uint32_t kChunkBinary = 0x004E4942; // "BIN\0"

void Put32(std::vector<uint8_t>& out, uint32_t value) {
  const uint8_t bytes[4] = {uint8_t(value), uint8_t(value >> 8), uint8_t(value >> 16), uint8_t(value >> 24)};
  out.insert(out.end(), bytes, bytes + 4);
}

}  // namespace

const char* GltfType(uint32_t components) {
  switch (components) {
    case 1: return "SCALAR";
    case 2: return "VEC2";
    case 3: return "VEC3";
    default: return "VEC4";
  }
}

GlbWriter::GlbWriter() {
  json_["asset"] = {{"version", "2.0"}, {"generator", "detip_install"}};
  json_["bufferViews"] = nlohmann::json::array();
  json_["accessors"] = nlohmann::json::array();
}

uint32_t GlbWriter::View(std::span<const uint8_t> bytes, uint32_t target) {
  binary_.resize((binary_.size() + 3) & ~size_t(3), 0);
  nlohmann::json view = {{"buffer", 0}, {"byteOffset", binary_.size()}, {"byteLength", bytes.size()}};
  if (target) view["target"] = target;
  binary_.insert(binary_.end(), bytes.begin(), bytes.end());
  json_["bufferViews"].push_back(std::move(view));
  return uint32_t(json_["bufferViews"].size() - 1);
}

uint32_t GlbWriter::Floats(std::span<const float> values, uint32_t components, uint32_t target, bool bounds) {
  const uint32_t view = View(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(values.data()), values.size_bytes()), target);
  nlohmann::json accessor = {{"bufferView", view}, {"componentType", kGltfFloat}, {"count", values.size() / components}, {"type", GltfType(components)}};
  if (bounds) {
    std::vector<float> low(components, std::numeric_limits<float>::max()), high(components, std::numeric_limits<float>::lowest());
    for (size_t i = 0; i < values.size(); ++i) {
      low[i % components] = std::min(low[i % components], values[i]);
      high[i % components] = std::max(high[i % components], values[i]);
    }
    accessor["min"] = low;
    accessor["max"] = high;
  }
  json_["accessors"].push_back(std::move(accessor));
  return uint32_t(json_["accessors"].size() - 1);
}

uint32_t GlbWriter::Indices(std::span<const uint16_t> values) {
  const uint32_t view = View(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(values.data()), values.size_bytes()), kGltfElementArrayBuffer);
  json_["accessors"].push_back({{"bufferView", view}, {"componentType", kGltfUnsignedShort}, {"count", values.size()}, {"type", "SCALAR"}});
  return uint32_t(json_["accessors"].size() - 1);
}

uint32_t GlbWriter::Indices(std::span<const uint32_t> values) {
  const uint32_t view = View(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(values.data()), values.size_bytes()), kGltfElementArrayBuffer);
  json_["accessors"].push_back({{"bufferView", view}, {"componentType", kGltfUnsignedInt}, {"count", values.size()}, {"type", "SCALAR"}});
  return uint32_t(json_["accessors"].size() - 1);
}

std::vector<uint8_t> GlbWriter::Finish() {
  binary_.resize((binary_.size() + 3) & ~size_t(3), 0);
  if (!binary_.empty()) json_["buffers"] = nlohmann::json::array({{{"byteLength", binary_.size()}}});
  std::string text = json_.dump();
  text.resize((text.size() + 3) & ~size_t(3), ' ');
  std::vector<uint8_t> out;
  const uint32_t total = 12 + 8 + uint32_t(text.size()) + (binary_.empty() ? 0 : 8 + uint32_t(binary_.size()));
  out.reserve(total);
  Put32(out, kGlbMagic);
  Put32(out, kGlbVersion);
  Put32(out, total);
  Put32(out, uint32_t(text.size()));
  Put32(out, kChunkJson);
  out.insert(out.end(), text.begin(), text.end());
  if (!binary_.empty()) {
    Put32(out, uint32_t(binary_.size()));
    Put32(out, kChunkBinary);
    out.insert(out.end(), binary_.begin(), binary_.end());
  }
  return out;
}

}  // namespace detip::install
