#pragma once

// Writing glb files (glTF 2.0 binary, docs/native_install.md 2.3 and 2.5): a json chunk and one binary chunk that every
// buffer view points into, each view 4 byte aligned. The converters build the glTF json through json() and add their
// data with the helpers here; Finish lays both chunks out.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::install {

// glTF accessor component types and buffer view targets.
inline constexpr uint32_t kGltfUnsignedShort = 5123;
inline constexpr uint32_t kGltfUnsignedInt = 5125;
inline constexpr uint32_t kGltfFloat = 5126;
inline constexpr uint32_t kGltfArrayBuffer = 34962;
inline constexpr uint32_t kGltfElementArrayBuffer = 34963;

class GlbWriter {
 public:
  GlbWriter();

  nlohmann::json& json() { return json_; }

  // Appends bytes as a buffer view (with a target when one is given, 0 for none); its index.
  uint32_t View(std::span<const uint8_t> bytes, uint32_t target);
  // A float accessor of `count` elements of `components` floats each (SCALAR, VEC2, VEC3 or VEC4) over its own view,
  // with min and max when asked (glTF wants them on POSITION). Its index. `values` is never empty.
  uint32_t Floats(std::span<const float> values, uint32_t components, uint32_t target, bool bounds);
  // An unsigned 16 bit index accessor over its own view; its index. Callers never pass an empty span: glTF wants every
  // view and accessor to hold something.
  uint32_t Indices(std::span<const uint16_t> values);
  // The same of 32 bit indices.
  uint32_t Indices(std::span<const uint32_t> values);

  // The whole glb file.
  std::vector<uint8_t> Finish();

 private:
  nlohmann::json json_;
  std::vector<uint8_t> binary_;
};

// A glTF accessor type name for a component count.
const char* GltfType(uint32_t components);

}  // namespace detip::install
