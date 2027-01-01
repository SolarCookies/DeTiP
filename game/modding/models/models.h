#pragma once

// A mod's own model as one of the game's (docs/native_fabric_models.md): an author's glTF file with what the game asks of a
// model beside it, a Model asset, whose bones and clips a Rig asset says the game's names for.
//
//   std::string why;
//   if (const std::optional<MadeModel> model = MakeModelOf("MyMod/Mosquitoast", "pinata_actor_animal", &why)) ...

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/tags/tags.h"

namespace detip::native::assets::authored {

struct BodyShape;  // assets/authored/body_shape.h

}  // namespace detip::native::assets::authored

namespace detip::native::modding::models {

inline constexpr std::string_view kModelType = "TiP/OwnModel";
inline constexpr std::string_view kRigType = "TiP/Rig";

void DeclareModels();

// Whether what a field calls a model by is a Model asset's path, not the name of a thing of the game's.
bool IsModelPath(std::string_view name);

// How the author wants the game's accessories worn on a part of a pinata, over how they fit by themselves.
struct Wearing {
  double size = 1.0;
  std::array<double, 3> move{};  // in the garden's units: to its left, up and forward
};

// A model that was made, by the names a record of the game's has it by.
struct MadeModel {
  std::string name;   // record's assetModel: the model's part of its assets' names, 10 to 25 lower case letters and digits
  std::string asset;  // record's defaultModel: "aid_model_pinata_actor_animal_<name>_default"
  double scale = 1.0;  // record's drawnScale: a model of a mod's own is made as large as it is in the garden
  // The game's thing whose record says the rest of what a body is (how it comes into a garden, turns, sleeps and fights):
  // the one its rig names. When that names none it is tags::kNoTag, and `likeAlone` is one for a thing without a base.
  int32_t like = tags::kNoTag;
  int32_t likeAlone = tags::kNoTag;
  // The texture a pinata is shown by in the journal and the shops, for one that is given none; empty when there is none.
  std::string icon;
  // A pinata's body, for the accessories it wears, and what its asset says of them, by "head", "body" and "limbs".
  std::shared_ptr<const assets::authored::BodyShape> shape;
  std::map<std::string, Wearing, std::less<>> wearing;
};

// The Model asset at `path` as the assets the game has for a model of a kind ("pinata_actor_animal", "pinata_avatar_fruit"):
// the model, its animations and their events. Made at the first ask for each kind, so ask in `makeAssets`
// (modding_features.h); later asks give the same answer. None, with *why for the author, when it cannot be made; what is
// only doubtful about it is said in the mod's report as it is made.
std::optional<MadeModel> MakeModelOf(std::string_view path, std::string_view kind, std::string* why);
// The models made so far of the Model asset at `path`, one for each kind it was asked for. Makes none.
std::vector<MadeModel> ModelsMadeOf(std::string_view path);
// Every model made so far.
std::vector<MadeModel> AllModelsMade();

}  // namespace detip::native::modding::models
