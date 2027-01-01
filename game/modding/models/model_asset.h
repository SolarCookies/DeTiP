#pragma once

// The Model asset (docs/native_fabric_models.md, 6): an author's glTF file as a model of the game's: the rig it is made on,
// how large it is and how each of its materials looks.

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "game/modding/models/model_wildcards.h"
#include "game/modding/models/models.h"

namespace detip::native::modding::models {

// How a material of the file looks. What is not said is as most of the game's pinatas have it (assets::authored::Surface).
struct ModelMaterial {
  std::string look;     // assets::authored::LookKinds
  std::string picture;  // a Texture asset, the file's own picture when empty
  std::string bald;     // a Texture asset: white where there is no fur
  std::string fur;      // or one that is white where the fur is longest
  std::string collision;  // assets::authored::SolidKinds, for a model that has a collision
  std::optional<double> hair;
  std::optional<double> pattern;
  std::optional<double> shade;
  std::optional<double> shine;
  std::optional<double> solid;  // of a look that lets through what is behind it (model_pictures.h Solidity)
  std::optional<double> marks;
  std::optional<double> edge;
};

// A part of a material that looks another way than the rest of it. Which triangles it is, one of the three says.
struct ModelPart : ModelMaterial {
  std::string name;
  std::vector<std::string> bones;  // those that these bones, or the ones on them, hold more than half of
  std::string where;               // a Texture asset: those it is white at
  bool clear = false;              // those where the material's picture is not solid
};

struct ModelAsset {
  std::string path;
  std::string mod;
  std::string mesh;  // a Mesh asset
  std::string rig;   // a Rig asset, empty for none
  double length = 0.0;  // from front to back in the garden, none when it is not said
  bool collision = false;  // whether its triangles are walked on and into
  std::string ground;      // assets::authored::PlotGrounds, what the plot in it starts as; empty for soil
  std::map<std::string, ModelMaterial> materials;       // by the file's names
  std::map<std::string, std::vector<ModelPart>> parts;  // the materials' parts, by the same names
  std::map<std::string, Wearing, std::less<>> accessories;  // by the part of the body they are worn on
  std::map<std::string, std::string> shapes;  // what the file's shape keys are (assets::authored::ShapeRoles), by their names
  bool faces = true;                          // whether a clip that moves none of them pulls the game's faces
  std::optional<double> wildWhite;            // how much of its coat is white on a wild one, by its pictures when it is not said
  std::optional<Wildcards> wildcards;         // what each kind of wildcard has; by the names in the file when it is not said
};

void DeclareModel();

// Reads an asset that passed its checks.
ModelAsset ReadModel(std::string path, std::string mod, const nlohmann::json& asset);

}  // namespace detip::native::modding::models
