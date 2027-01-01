#include "game/modding/things/thing_model.h"
#include "core/byte_text.h"

#include <cstring>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

namespace detip::native::modding::things {

namespace {

using json = nlohmann::json;

// A binary glTF: a header of three words (its mark, version and size), then chunks, each its size, its kind and its bytes.
// The first holds the json, padded with spaces to a multiple of four.
constexpr uint32_t kMark = 0x46546C67;  // "glTF"
constexpr uint32_t kVersion = 2;
constexpr uint32_t kJsonChunk = 0x4E4F534A;  // "JSON"
constexpr size_t kHeaderBytes = 12;
constexpr size_t kChunkBytes = 8;
constexpr size_t kAlign = 4;
constexpr const char* kSceneGraph = "DETIP_scenegraph";

uint32_t WordAt(std::span<const uint8_t> bytes, size_t at) {
  uint32_t word = 0;
  std::memcpy(&word, bytes.data() + at, sizeof(word));
  return word;
}

void AddWord(std::vector<uint8_t>& bytes, size_t word) {
  const uint32_t value = static_cast<uint32_t>(word);
  const auto* const first = reinterpret_cast<const uint8_t*>(&value);
  bytes.insert(bytes.end(), first, first + sizeof(value));
}

struct Model {
  json gltf;
  std::span<const uint8_t> rest;  // the chunks after the json

  json& Graph() { return gltf["extensions"][kSceneGraph]; }
};

std::optional<Model> ReadModel(std::span<const uint8_t> bytes, std::string* why) {
  *why = "its model is not one of the game's";
  if (bytes.size() < kHeaderBytes + kChunkBytes || WordAt(bytes, 0) != kMark || WordAt(bytes, 4) != kVersion || WordAt(bytes, kHeaderBytes + 4) != kJsonChunk) {
    return std::nullopt;
  }
  const size_t start = kHeaderBytes + kChunkBytes;
  const size_t size = WordAt(bytes, kHeaderBytes);
  if (size > bytes.size() - start) {
    return std::nullopt;
  }
  const auto text = bytes.subspan(start, size);
  Model model{.gltf = json::parse(TextOf(text), nullptr, false), .rest = bytes.subspan(start + size)};
  if (!model.gltf.is_object() || !model.gltf.contains("extensions") || !model.gltf["extensions"].contains(kSceneGraph)) {
    return std::nullopt;
  }
  const json& graph = model.Graph();
  if (!graph.contains("texture_slot_names") || !graph.contains("textures") || graph["texture_slot_names"].size() > graph["textures"].size()) {
    return std::nullopt;
  }
  why->clear();
  return model;
}

std::vector<uint8_t> WriteModel(const Model& model) {
  std::string text = model.gltf.dump();
  text.resize((text.size() + kAlign - 1) / kAlign * kAlign, ' ');
  std::vector<uint8_t> bytes;
  bytes.reserve(kHeaderBytes + kChunkBytes + text.size() + model.rest.size());
  AddWord(bytes, kMark);
  AddWord(bytes, kVersion);
  AddWord(bytes, kHeaderBytes + kChunkBytes + text.size() + model.rest.size());
  AddWord(bytes, text.size());
  AddWord(bytes, kJsonChunk);
  bytes.insert(bytes.end(), text.begin(), text.end());
  bytes.insert(bytes.end(), model.rest.begin(), model.rest.end());
  return bytes;
}

}  // namespace

std::vector<std::string> TextureSlotsOf(std::span<const uint8_t> model, std::string* why) {
  std::optional<Model> read = ReadModel(model, why);
  return read ? read->Graph()["texture_slot_names"].get<std::vector<std::string>>() : std::vector<std::string>();
}

std::vector<uint8_t> WithTextures(std::span<const uint8_t> model, std::string_view name, const std::map<std::string, std::string>& textures, std::string* why) {
  std::optional<Model> read = ReadModel(model, why);
  if (!read) {
    return {};
  }
  json& graph = read->Graph();
  const json base = std::exchange(graph["asset"], name);
  const std::vector<std::string> slots = graph["texture_slot_names"].get<std::vector<std::string>>();
  for (size_t i = 0; i < slots.size(); ++i) {
    if (const auto found = textures.find(slots[i]); found != textures.end()) {
      graph["textures"][i] = {{"name", found->second}};
    }
  }
  // The ones it keeps of the base model's own are still found under that model's name.
  for (json& texture : graph["textures"]) {
    if (texture.contains("inner")) {
      texture["model"] = base;
    }
  }
  return WriteModel(*read);
}

}  // namespace detip::native::modding::things
