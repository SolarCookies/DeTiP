#pragma once

// The looks an author's material can have (docs/native_fabric_models.md, 4). Every one is a material some model of the game's
// has: its shaders by their hashes and what goes with them, taken as they stand from that model's installed file, so nothing
// of the game's is written here but where to find it. The author's pictures then go in the places of the model's own.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::native::assets::authored {

// What a vertex shader of a look reads from a vertex.
enum class VertexUse : uint8_t { kPlace, kNormal, kPicture, kPattern, kBones, kWeights, kShine, kColour };

// One of a look's pictures: which of its layers it is.
inline constexpr uint32_t kNoLayer = 0xFFFFFFFF;

struct LookKind {
  std::string_view name;          // as an author writes it
  std::string_view help;
  std::string_view donor;         // the model it is taken from
  std::string_view vertexShader;  // the hashes of the two its first technique has there
  std::string_view pixelShader;
  bool fur = false;
  bool coat = false;   // black and white on a wild pinata, by how light its picture is
  bool sheer = false;  // what is behind it shows through: it is drawn after all that is solid, as solid as its picture's alpha says
  bool cut = false;    // it is only there where its picture's alpha is more than a half, and seen from both sides
  std::string_view shadowVertexShader = {};  // of one that is sheer or cut: two of the donor's that cut a shadow by the picture's alpha
  std::string_view shadowPixelShader = {};
  float gloss = 0.0f;  // how light a highlight is on it
  std::span<const std::pair<std::string_view, VertexUse>> uses;  // by the name the installed models give a vertex' part
  uint32_t picture = 0;                                          // the layers of the author's pictures
  uint32_t lengths = kNoLayer;
};

std::span<const LookKind> LookKinds();
// Null for a name that is none.
const LookKind* FindLookKind(std::string_view name);

struct Look {
  const LookKind* kind = nullptr;
  nlohmann::json vertexShader;  // the donor's nodes, without what is below them
  nlohmann::json pixelShader;
  nlohmann::json shaderParams;
  nlohmann::json furGeometry;             // the fur's own part of its geometry
  nlohmann::json shadowVertexShader = {};  // of one that is sheer: the nodes of a draw that is only its shadow. A cut one has its own in the two above
  nlohmann::json shadowPixelShader = {};
  std::vector<nlohmann::json> textures = {};  // of each layer, as a model made from this one names it
  std::vector<std::string> colours = {};  // what the shader parameters' colour changes are for ("sick", "red")
  nlohmann::json constants = {};          // the donor's lists every model has: techniques, shader constants, fur physics
};

// The look from the donor's file; none with *why when it does not have it.
std::optional<Look> ReadLook(const LookKind& kind, std::span<const uint8_t> donor, std::string* why);

}  // namespace detip::native::assets::authored
