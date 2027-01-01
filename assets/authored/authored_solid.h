#pragma once

// An author's mesh as something to stand on and walk into (docs/native_fabric_models.md, 4, What is solid): the triangles the
// game's collision goes by, as the ground around its gardens has them.

#include <cstdint>
#include <span>
#include <string_view>

#include <nlohmann/json.hpp>

#include "assets/authored/authored_mesh.h"
#include "assets/authored/glb_writer.h"

namespace detip::native::assets::authored {

// What a material is to whoever comes up against it, by the name an author writes, with the surfaces the game knows it as.
struct SolidKind {
  std::string_view name;
  uint32_t surfaces;
  std::string_view help;
};
std::span<const SolidKind> SolidKinds();
// Null for a name that is none.
const SolidKind* FindSolidKind(std::string_view name);

inline constexpr std::string_view kGroundKind = "ground";
inline constexpr std::string_view kNoSolidKind = "none";

// The model's "triangle_hits" unit: the triangles of every piece with the surfaces of its place in the list, 0 for one that is
// gone through. Nothing when none is solid.
nlohmann::json TriangleHits(std::span<const Piece> pieces, std::span<const uint32_t> surfaces, GlbWriter& writer);

}  // namespace detip::native::assets::authored
