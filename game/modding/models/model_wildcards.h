#pragma once

// The three kinds of wildcard of a mod's own model (docs/native_fabric_models.md, 4): the game shows one on a pinata by a
// switch of its model, which what the wildcard has more, or has otherwise, is drawn by.

#include <array>
#include <string>
#include <vector>

#include "assets/authored/authored_mesh.h"
#include "assets/authored/gltf_file.h"

namespace detip::native::modding::models {

inline constexpr size_t kWildcards = 3;

// What one kind of wildcard changes, by the names of the file's objects.
struct WildcardParts {
  std::vector<std::string> show;  // what only it has
  std::vector<std::string> hide;  // what it does not have
};
using Wildcards = std::array<WildcardParts, kWildcards>;

// The wildcards a file has by the names of its objects alone: "Wildcard1_Spikes" is shown by the first, and for
// "Wildcard3_Wings" a "Wings_Normal" is put away.
Wildcards WildcardsByName(const assets::authored::GltfFile& file);

// When each of the file's nodes is there, for TakePieces. What is wrong is said in `notes`.
std::vector<std::vector<assets::authored::ModelSwitch>> ShownWhen(const assets::authored::GltfFile& file, const Wildcards& wildcards, std::vector<std::string>& notes);

}  // namespace detip::native::modding::models
