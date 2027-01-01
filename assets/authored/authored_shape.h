#pragma once

// The shape keys of an author's meshes as the blend shapes the game moves on its own models (docs/native_fabric_models.md, 5):
// its clips shut the lids and pull faces with them, and a pinata's mood pulls the corners of its mouth. The game finds each by
// a name, so what is said of a key is which of those names it goes by. Its models have one weight for a name, whatever
// meshes it moves: the same key on a head and on its eyes is one.

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/authored/gltf_file.h"

namespace detip::native::assets::authored {

inline constexpr std::string_view kBlinkTarget = "MORPH_TARGET_BLINKTOP";
inline constexpr std::string_view kBlinkBottomTarget = "MORPH_TARGET_BLINKBOTTOM";
inline constexpr std::string_view kAngryTarget = "MORPH_TARGET_ANGRY_LIDS";
inline constexpr std::string_view kSadTarget = "MORPH_TARGET_SAD";
inline constexpr std::string_view kSadLidsTarget = "MORPH_TARGET_SAD_LIDS";
inline constexpr std::string_view kHappyTarget = "MORPH_TARGET_HAPPY";
inline constexpr std::string_view kSurprisedTarget = "MORPH_TARGET_SUPRISED";  // as the game spells it
inline constexpr std::string_view kSickTarget = "MORPH_TARGET_SICK1";

// What a key can be, as an author writes it, and the name the game has for that.
struct ShapeRole {
  std::string_view name;
  std::string_view target;
  std::string_view help;
};
std::span<const ShapeRole> ShapeRoles();
const ShapeRole* FindShapeRole(std::string_view name);

// What an author writes for a key that is to be left out.
inline constexpr std::string_view kNoShapeRole = "none";

// The blend shapes of a model, and which of them each key of the file's meshes is.
struct ShapePlan {
  std::vector<std::string> targets;            // the game's names
  std::vector<std::vector<uint32_t>> ofMesh;  // by mesh and key, a place in `targets`, kNone for one that is left out

  uint32_t TargetOf(uint32_t mesh, size_t key) const { return mesh < ofMesh.size() && key < ofMesh[mesh].size() ? ofMesh[mesh][key] : kNone; }
};

// `given` has roles by the names of keys; one it does not have is known by its name (Blink, Angry, Eyelid_Top.L and the like).
// What is left out is said in `notes`.
ShapePlan PlanShapes(const GltfFile& file, const std::map<std::string, std::string>& given, std::vector<std::string>& notes);

}  // namespace detip::native::assets::authored
