#pragma once

// Reading an installed glb (glTF 2.0 binary): its json chunk as a flat document (json_flat.h) and its binary chunk, and
// its float accessors as the floats they hold. Used by the animation loader (anim.cpp); the model loader (model.cpp)
// keeps its own copy of the same reads with its own error notes.
//
//   glb::Glb glb;
//   if (!glb::Read(file, glb, problem)) return false;
//   std::vector<float> keys;
//   uint32_t count = 0;
//   if (!glb::Floats(glb, accessor, 4, keys, &count)) ...   // count elements of 4 floats
//   std::span<const uint8_t> bytes;
//   if (!glb::FloatBytes(glb, accessor, 4, &bytes, &count)) ...   // the same floats left where they are

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_content.h"
#include "assets/loaders/json_flat.h"

namespace detip::native::assets::glb {

inline constexpr uint32_t kMagic = 0x46546C67;  // "glTF"
inline constexpr uint32_t kVersion = 2;
inline constexpr uint32_t kChunkJson = 0x4E4F534A;
inline constexpr uint32_t kChunkBinary = 0x004E4942;
inline constexpr uint32_t kHeaderBytes = 12;
inline constexpr uint32_t kChunkHeaderBytes = 8;
inline constexpr uint32_t kComponentFloat = 5126;

// A glb's file bytes (shared with the content layer), its json document and the binary chunk (a view into the bytes).
// Its values point into its document, so a Glb is read where it stays and is not copied.
struct Glb {
  Glb() = default;
  Glb(const Glb&) = delete;
  Glb& operator=(const Glb&) = delete;
  ContentBytes bytes;
  json_flat::Document document;
  std::span<const uint8_t> binary;
  // The document's accessors and buffer views, looked up once.
  json_flat::Value accessors;
  json_flat::Value views;
};

inline uint32_t LoadU32(const uint8_t* bytes) {
  uint32_t value;
  std::memcpy(&value, bytes, sizeof(value));
  return value;
}

// The file read (asset_content.h) and its chunks found; false with *problem set when it cannot be read or is not a glb
// with json.
inline bool Read(const std::filesystem::path& file, Glb& glb, std::string* problem) {
  glb.bytes = ContentRead(file, problem);
  if (!glb.bytes) {
    return false;
  }
  const std::span<const uint8_t> bytes = glb.bytes.Bytes();
  if (bytes.size() < kHeaderBytes + kChunkHeaderBytes || LoadU32(bytes.data()) != kMagic || LoadU32(bytes.data() + 4) != kVersion) {
    *problem = file.string() + " is not a glb (glTF 2.0 binary)";
    return false;
  }
  bool haveJson = false;
  for (size_t at = kHeaderBytes; at + kChunkHeaderBytes <= bytes.size();) {
    const uint32_t length = LoadU32(bytes.data() + at);
    const uint32_t type = LoadU32(bytes.data() + at + 4);
    at += kChunkHeaderBytes;
    if (length > bytes.size() - at) {
      *problem = file.string() + ": a glb chunk runs past the end of the file";
      return false;
    }
    const std::span<const uint8_t> chunk = bytes.subspan(at, length);
    if (type == kChunkJson) {
      if (!glb.document.Parse(chunk)) {
        *problem = file.string() + ": the glb's json chunk is not json";
        return false;
      }
      haveJson = true;
    } else if (type == kChunkBinary) {
      glb.binary = chunk;
    }
    at += length;
  }
  if (!haveJson) {
    *problem = file.string() + ": the glb has no json chunk";
    return false;
  }
  glb.accessors = glb.document.Root().Find("accessors");
  glb.views = glb.document.Root().Find("bufferViews");
  return true;
}

// A float accessor of `components` floats an element (1 to 4) as its bytes in the binary chunk (not copied, and not
// aligned for floats), *count its elements; false when the accessor is not one, or its bytes run past its buffer view or
// the binary chunk.
inline bool FloatBytes(const Glb& glb, json_flat::Value accessor, uint32_t components, std::span<const uint8_t>* bytes, uint32_t* count) {
  static constexpr std::string_view kTypes[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
  if (!accessor.IsUnsigned() || accessor.U64() >= glb.accessors.Size() || components == 0 || components > 4) {
    return false;
  }
  const json_flat::Value a = glb.accessors[accessor.U32()];
  if (a.U32Or("componentType", 0) != kComponentFloat || a.StringOr("type", "") != kTypes[components] || !a.Contains("bufferView")) {
    return false;
  }
  const uint64_t view = a.U64Or("bufferView", 0);
  if (view >= glb.views.Size()) {
    return false;
  }
  const json_flat::Value v = glb.views[uint32_t(view)];
  *count = a.U32Or("count", 0);
  const uint64_t size = uint64_t(*count) * components * sizeof(float);
  const uint64_t start = v.U64Or("byteOffset", 0) + a.U64Or("byteOffset", 0);
  if (start + size > glb.binary.size() || a.U64Or("byteOffset", 0) + size > v.U64Or("byteLength", 0)) {
    return false;
  }
  *bytes = glb.binary.subspan(size_t(start), size_t(size));
  return true;
}

// A float accessor of `components` floats an element appended to out, *count its elements; false as FloatBytes.
inline bool Floats(const Glb& glb, json_flat::Value accessor, uint32_t components, std::vector<float>& out, uint32_t* count) {
  std::span<const uint8_t> bytes;
  if (!FloatBytes(glb, accessor, components, &bytes, count)) {
    return false;
  }
  const size_t before = out.size();
  out.resize(before + bytes.size() / sizeof(float));
  if (!bytes.empty()) {
    std::memcpy(out.data() + before, bytes.data(), bytes.size());
  }
  return true;
}

}  // namespace detip::native::assets::glb
