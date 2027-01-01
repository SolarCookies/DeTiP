#include "assets/authored/glb_writer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>

namespace detip::native::assets::authored {

namespace {

constexpr uint32_t kMark = 0x46546C67;  // "glTF"
constexpr uint32_t kVersion = 2;
constexpr uint32_t kJsonChunk = 0x4E4F534A;
constexpr uint32_t kBinaryChunk = 0x004E4942;
constexpr size_t kHeaderBytes = 12;
constexpr size_t kChunkBytes = 8;
constexpr size_t kAlign = 4;
constexpr uint32_t kFloat = 5126;
constexpr uint32_t kUnsignedShort = 5123;
constexpr uint32_t kUnsignedInt = 5125;

size_t Aligned(size_t size) {
  return (size + kAlign - 1) / kAlign * kAlign;
}

void AddWord(std::vector<uint8_t>& bytes, size_t word) {
  const uint32_t value = static_cast<uint32_t>(word);
  const auto* const first = reinterpret_cast<const uint8_t*>(&value);
  bytes.insert(bytes.end(), first, first + sizeof(value));
}

template <typename T>
std::span<const uint8_t> BytesOf(std::span<const T> list) {
  return {reinterpret_cast<const uint8_t*>(list.data()), list.size_bytes()};
}

}  // namespace

uint32_t GlbWriter::AddFloats(std::span<const float> numbers, uint32_t width) {
  good_ = good_ && std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); });
  return Add(BytesOf(numbers), kFloat, width, numbers.size() / width);
}

uint32_t GlbWriter::AddIndices(std::span<const uint16_t> indices) {
  return Add(BytesOf(indices), kUnsignedShort, 1, indices.size());
}

uint32_t GlbWriter::AddLongIndices(std::span<const uint32_t> indices) {
  return Add(BytesOf(indices), kUnsignedInt, 1, indices.size());
}

uint32_t GlbWriter::Add(std::span<const uint8_t> bytes, uint32_t component, uint32_t width, size_t count) {
  constexpr const char* kTypes[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
  views_.push_back({{"buffer", 0}, {"byteOffset", binary_.size()}, {"byteLength", bytes.size()}});
  accessors_.push_back({{"bufferView", views_.size() - 1}, {"componentType", component}, {"count", count}, {"type", kTypes[width]}});
  binary_.insert(binary_.end(), bytes.begin(), bytes.end());
  binary_.resize(Aligned(binary_.size()));
  return static_cast<uint32_t>(accessors_.size() - 1);
}

std::vector<uint8_t> GlbWriter::Finish() {
  root["accessors"] = std::move(accessors_);
  root["bufferViews"] = std::move(views_);
  root["buffers"] = nlohmann::json::array({{{"byteLength", binary_.size()}}});
  std::string text = root.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
  text.resize(Aligned(text.size()), ' ');
  std::vector<uint8_t> file;
  file.reserve(kHeaderBytes + 2 * kChunkBytes + text.size() + binary_.size());
  AddWord(file, kMark);
  AddWord(file, kVersion);
  AddWord(file, kHeaderBytes + 2 * kChunkBytes + text.size() + binary_.size());
  AddWord(file, text.size());
  AddWord(file, kJsonChunk);
  file.insert(file.end(), text.begin(), text.end());
  AddWord(file, binary_.size());
  AddWord(file, kBinaryChunk);
  file.insert(file.end(), binary_.begin(), binary_.end());
  return file;
}

}  // namespace detip::native::assets::authored
