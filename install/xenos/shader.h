#pragma once

// A model's Xenos shader as the game ships it (docs/re/material_table.md, docs/native_renderer.md 4.2): a container
// whose big endian header (flags, virtual size, physical size, the constant, definition and shader tables) sits in the
// model's .data, and whose physical part, the microcode, sits in its .gpu. The install step reads from it what the
// native renderer keys and decodes by, and nothing else:
//
//   the hash   the 64 bit key of the material table: XXH3 over the header and the microcode with the vertex fetch slots
//              the game patches at bind time zeroed (the old game's gpu/guest_shaders.cpp, scan_materials.runtime_hash)
//   the fetches  for a vertex shader, every element it fetches: stream, offset, stride, Xenos format, signedness,
//              normalisation and swizzle, from the vfetch instructions of the microcode, each paired with its usage
//              (POSITION0, NORMAL0, TEXCOORD1...) in the declaration order ndVertexShader_Init builds them in
//              (material_table.vertex_semantics), which corrects the container's own pairing where it is wrong

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace detip::install::xenos {

// The usages of a vertex element (D3DDECLUSAGE), as the container numbers them.
enum class Usage : uint8_t { kPosition = 0, kBlendWeight = 1, kBlendIndices = 2, kNormal = 3, kPSize = 4, kTexCoord = 5, kTangent = 6, kBinormal = 7, kTessFactor = 8, kPositionT = 9, kColor = 10, kFog = 11, kDepth = 12, kSample = 13 };
const char* UsageName(uint8_t usage);

// The fetch constant of stream 0; stream k uses 95 - k.
inline constexpr uint8_t kStream0FetchConstant = 95;

// The usage of a fetch no declared element names.
inline constexpr uint8_t kUnpaired = 0xFF;

// One element a vertex shader fetches.
struct VertexFetch {
  uint8_t usage = kUnpaired;
  uint8_t usage_index = 0;
  uint8_t fetch_constant = 0;
  uint32_t offset_dwords = 0;
  uint32_t stride_dwords = 0;
  uint8_t format = 0;       // Xenos vertex format (6 8_8_8_8, 7 2_10_10_10, 31 16_16_FLOAT, 57 32_32_32_FLOAT...)
  bool is_signed = false;
  bool is_integer = false;  // false: normalised
  int8_t exp_adjust = 0;
  uint16_t swizzle = 0;     // destination swizzle of its first fetch, 3 bits per component (0..3 source, 4 zero, 5 one)
  std::vector<uint16_t> other_swizzles;  // when the element is fetched again with another swizzle
  uint32_t Stream() const { return kStream0FetchConstant - fetch_constant; }
};

struct ShaderInfo {
  bool vertex = false;
  uint64_t hash = 0;
  std::vector<VertexFetch> fetches;  // vertex shaders, in the order the microcode first fetches each element
  bool declaration_order = false;    // the pairing was rebuilt from the declaration order, not the container's
};

// Reads a shader from its container header (`header`, from the container's first byte, at least its virtual size)
// and its physical part (`physical`, at least its physical size). None, with `why`, for bytes that are not a container.
std::optional<ShaderInfo> ReadShader(std::span<const uint8_t> header, std::span<const uint8_t> physical, std::string* why);

// The container's virtual and physical sizes, from its header; none when it is not a container.
struct ContainerSizes {
  uint32_t flags = 0;
  uint32_t virtual_size = 0;
  uint32_t physical_size = 0;
};
std::optional<ContainerSizes> ReadContainerSizes(std::span<const uint8_t> header);

// The components a Xenos vertex format has (1 to 4), 0 for one the decode does not know, and its bytes.
uint32_t FormatComponents(uint8_t format);
uint32_t FormatBytes(uint8_t format);

// The hash as the material table writes it: 16 uppercase hex digits.
std::string HashText(uint64_t hash);

}  // namespace detip::install::xenos
