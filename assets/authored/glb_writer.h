#pragma once

// The binary glTF the installed models and animations are kept in, written: lists of numbers one after the other, and a
// description that names them by their accessors (assets/loaders/model.cpp and anim.cpp read them).

#include <cstdint>
#include <span>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::native::assets::authored {

class GlbWriter {
 public:
  // The description, to be filled in; the writer adds its accessors, buffer views and buffer.
  nlohmann::json root = {{"asset", {{"version", "2.0"}, {"generator", "detip mods"}}}};

  // A list of floats, `width` (1 to 4) an element, or of 16 or 32 bit indices: the number of its accessor. One of numbers that are
  // not finite makes the file bad.
  uint32_t AddFloats(std::span<const float> numbers, uint32_t width);
  uint32_t AddIndices(std::span<const uint16_t> indices);
  uint32_t AddLongIndices(std::span<const uint32_t> indices);

  bool Good() const { return good_; }
  std::vector<uint8_t> Finish();

 private:
  uint32_t Add(std::span<const uint8_t> bytes, uint32_t component, uint32_t width, size_t count);

  std::vector<uint8_t> binary_;
  nlohmann::json accessors_ = nlohmann::json::array();
  nlohmann::json views_ = nlohmann::json::array();
  bool good_ = true;
};

}  // namespace detip::native::assets::authored
