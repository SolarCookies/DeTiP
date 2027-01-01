#pragma once

// What each of the fabric's own kinds of asset holds, read from its file's JSON (docs/native_fabric.md, one section for
// each). The files are as the old mod system wrote them, so a mod made for it loads as it is; what a file has beside
// what its kind knows stays in the asset registry's copy of it (asset_registry.h).
//
// Each Read function throws a ReadError naming what's wrong with a file that isn't what its kind says.

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/asset_registry.h"
#include "fabric/content/components.h"
#include "fabric/content/content.h"
#include "fabric/content/localisation.h"
#include "fabric/content/values.h"

namespace detip::native::fabric::content {

struct ClassAsset {
  std::string parent = "Object";
  std::string help;
  std::vector<Property> properties;  // the ones it adds; declared_by is left empty
  nlohmann::json defaults = nlohmann::json::object();
  // An avatar class's: the backing it names (empty to keep its parent's), and the components it adds to its parent's.
  std::string backing;
  std::vector<Component> components;
};

struct EnumAsset {
  std::string help;
  std::vector<EnumValue> values;
};

struct StructAsset {
  std::string help;
  std::vector<Property> fields;
};

// A data table: rows of one struct, each under a name, in order.
struct TableAsset {
  std::string row;  // the struct of its rows
  std::string help;
  std::vector<std::pair<std::string, nlohmann::json>> rows;
};

// The mod's texts in place of some of the game's own, in one of its languages (docs/native_fabric.md, The
// game's texts): each by the game's id for it, with the game's text it was written over, so one whose game text
// changed since is out of date.
struct LanguageAsset {
  std::string language;  // the code of the language it's for
  std::string help;
  StringTable texts;
};

// A picture (docs/native_fabric.md, Textures), an asset of the class Texture. The picture is the image
// file beside it under its name ("Logo.png" for Logo.json), so it goes wherever the asset goes.
struct TextureAsset {
  std::string help;
};

// A 3D model (docs/native_fabric.md, Meshes), an asset of the class Mesh. The model is the file
// beside it under its name ("Town.glb" for Town.json), as a texture's picture is; the game reads and draws it.
struct MeshAsset {
  std::string help;
};

// One change a map edit makes to its world (docs/native_fabric.md, Map edits): the fabric's own Spawn (content.h,
// kSpawnEdit), an avatar of a class placed there, or one of the kinds the game declares (DeclareMapEditKind).
struct MapEditEntry {
  std::string name;  // unique in its map edit
  std::string kind = std::string(kSpawnEdit);
  Transform transform;  // where it is in the world
  std::string spawn;    // Spawn: the avatar class
  // Spawn: values of the class's properties set on this avatar alone; a game's kind: its properties.
  nlohmann::json values = nlohmann::json::object();

  bool operator==(const MapEditEntry&) const = default;
};

// A mod's world (docs/native_fabric.md, Worlds), an asset of the class World, in one of two shapes:
// - built on a base: one of the game's worlds (or another mod's) as it is, with the map edits made for this world
//   besides the base's own. The game enters it in place of its base when something asks it to (a signpost).
// - made from a template: a level of its own. The game loads its template's level (ground, sky, light, the controllers
//   it needs) without the template's own objects, and this world's `objects` in their place; map edits of the template
//   aren't made in it.
struct WorldAsset {
  std::string base;
  std::string template_world;  // "template" in the file
  std::string help;
  std::vector<MapEditEntry> objects;  // a template world's own objects, made as its first map edit
  // "owns" in the file: the kinds of its template's objects it has taken as its own (Copy Template Objects), so the game
  // shows only this world's objects of them, none when it has none left (Remove All). A kind it has objects of is its
  // own whether listed or not.
  std::vector<std::string> owns;
};

// A map edit (docs/native_fabric.md, Map edits), an asset of the class MapEdit: the world it changes and its
// edits, made in order each time the game enters that world.
struct MapEditAsset {
  std::string world;
  std::string help;
  std::vector<MapEditEntry> edits;
};

// An avatar patch (docs/native_fabric.md, Avatar patches), an asset of the class AvatarPatch: components put on
// the game's own objects, each object one of the target's kind (content.h, PatchTargetDecl: "tag") with one of its keys
// ("Fruit_apple"), as long as it's there, and what the patch changes of the object itself (PatchTargetDecl::properties).
struct AvatarPatchAsset {
  std::string target;
  std::vector<std::string> keys;
  std::string help;
  nlohmann::json values = nlohmann::json::object();
  std::vector<Component> components;
};

// A material (docs/native_fabric.md, Materials), an asset of the class Material: one of the game's material
// types and the values it gives the type's properties (a texture by its slot, a colour). The game reads and draws them.
struct MaterialAsset {
  std::string type;
  std::string help;
  nlohmann::json values = nlohmann::json::object();
  nlohmann::json preview;  // what an editor shows it on, null for the default
  // A graph material's graph, null for a material of a type without one.
  nlohmann::json graph;
};

// The picture formats a texture can be imported from, by extension, lower case.
inline constexpr std::string_view kImageExtensions[] = {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".gif"};
// The model formats a mesh can be imported from: binary glTF, its textures inside it.
inline constexpr std::string_view kMeshExtensions[] = {".glb"};

ClassAsset ReadClassAsset(const nlohmann::json& json);
EnumAsset ReadEnumAsset(const nlohmann::json& json);
StructAsset ReadStructAsset(const nlohmann::json& json);
TableAsset ReadTableAsset(const nlohmann::json& json);
TextureAsset ReadTextureAsset(const nlohmann::json& json);
MeshAsset ReadMeshAsset(const nlohmann::json& json);
WorldAsset ReadWorldAsset(const nlohmann::json& json);
MapEditAsset ReadMapEditAsset(const nlohmann::json& json);
AvatarPatchAsset ReadAvatarPatchAsset(const nlohmann::json& json);
MaterialAsset ReadMaterialAsset(const nlohmann::json& json);
LanguageAsset ReadLanguageAsset(const nlohmann::json& json);

// A texture asset's picture and a mesh asset's model: the file beside its file under its name, or empty for none.
std::filesystem::path TextureImageFile(const std::filesystem::path& asset_file);
std::filesystem::path MeshModelFile(const std::filesystem::path& asset_file);

// Reports what the loaded assets of the fabric's own kinds have that their kinds don't know, and those that lack the
// picture or model they stand for.
void CheckAssetFiles();

}  // namespace detip::native::fabric::content
