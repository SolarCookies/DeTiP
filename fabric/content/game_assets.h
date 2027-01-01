#pragma once

// Game asset types (docs/native_fabric.md, Game asset types): the kinds of asset a game declares
// (fabric/content/content.h, DeclareAssetType), the mods' assets of each as they loaded, and what the files and
// translations need to know of them. The fabric knows nothing of what a type means: a type is fields, some
// shown only while another field holds certain values, and a check the game runs.
//
// An asset of a game type is its file's JSON object as it is: its fields at the top level beside "asset", which names
// the type's kind. Keys no field of the type names stay in the asset registry's copy of the file, and are reported.

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "fabric/content/values.h"

namespace detip::native::fabric::content {

// The field the fabric adds to every game asset type that doesn't declare one of the name (docs/native_fabric.md,
// Game asset types): a Texture asset a list of them shows for it, none for the usual picture.
inline constexpr std::string_view kThumbnailField = "thumbnail";

// A field of a game asset type: a property, as a struct's field is, with when it's shown.
struct AssetField {
  Property property;  // its default fitted to its type
  std::string label;
  std::string when_field;
  std::vector<std::string> when_values;

  const std::string& name() const { return property.name; }
  const std::string& Label() const { return label.empty() ? property.name : label; }
};

struct AssetType {
  std::string path;
  std::string kind;
  std::string label;
  std::string help;
  std::vector<AssetField> fields;
  std::function<std::vector<std::string>(const std::string& json)> check;
  std::function<std::vector<std::string>(const std::string& json)> warn;
  std::vector<GameAsset> built_in;
  std::vector<AssetEventDecl> events;
  bool simulation = true;
  std::function<bool(const std::string& json)> affects_simulation;
};

std::shared_ptr<const AssetType> FindAssetType(std::string_view path);
// The type whose files say `kind` under "asset"; null for none.
std::shared_ptr<const AssetType> FindAssetTypeByKind(std::string_view kind);
// Every game asset type, in the order they were declared.
std::vector<std::shared_ptr<const AssetType>> AssetTypes();
// The paths of the game's own assets of a type, in their order.
std::vector<std::string> BuiltInAssetPaths(std::string_view type);

// The fields shown for an asset holding `values`: for each name, the first of its fields whose condition holds, in the
// order they're declared. A condition reads the field it names as `values` has it, or its default.
std::vector<const AssetField*> ShownFields(const AssetType& type, const nlohmann::json& values);

// An asset's shown fields, each fitted to its type: its value, or the field's default where it has none or the value
// doesn't fit (with the field and why in `problems`). Keys of no field are left out, and with `notes` said there, as are
// the fields of its structs that aren't there.
nlohmann::json FittedValues(const TypeLookup& types, const AssetType& type, const nlohmann::json& values, std::vector<std::string>* problems = nullptr, std::vector<std::string>* notes = nullptr);

// Calls `visit` with each shown field's value and type: the value as the asset has it.
void ForEachShownValue(const AssetType& type, nlohmann::json& values, const std::function<void(const AssetField& field, nlohmann::json& value)>& visit);

// Loads the game assets of the loaded mods (asset_registry.h). After the types and the classes.
void LoadGameAssets();
// Whether a loaded asset can change what the game does (AssetTypeDecl::simulation, affects_simulation); true for a path
// that isn't one. Once everything has loaded.
bool AffectsSimulation(std::string_view path);
// Reports what each loaded asset's type finds doubtful about it (AssetTypeDecl::warn), once everything has loaded.
void WarnOfGameAssets();

}  // namespace detip::native::fabric::content
