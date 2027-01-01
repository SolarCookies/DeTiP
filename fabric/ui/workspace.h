#pragma once

// What the windows work on: every mod in the mods folder and every asset in them as the files are now, the mods turned
// off and the assets that don't load included. The game goes on with what it loaded at its start (content/asset_registry.h):
// nothing here changes that, so a file saved counts from the next start.
//
// The game's own classes, enums, structs, tables and asset types come from the fabric's registries, which hold what the
// game declared. A mod's come from its files, as they may have changed since the start.
//
// On the thread that draws. What it gives by reference or pointer stays until the next Refresh.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/content/asset_registry.h"
#include "fabric/content/components.h"
#include "fabric/content/values.h"
#include "fabric/mods.h"
#include "fabric/ui/document.h"

namespace detip::native::fabric::ui {

// The classes of the fabric's own kinds of asset, which an asset property names to pick one ("Texture").
inline constexpr std::string_view kTextureClass = "Texture";

struct AssetEntry {
  std::string path;  // "MyMod/Garden/Rock"
  std::string name;
  std::string mod;
  std::filesystem::path file;
  uint64_t stamp = 0;  // the file's time and size as it was read
  std::string kind;    // its "asset": "class", "packet"
  content::AssetKind built_in = content::AssetKind::kOther;
  std::string label;   // its kind as a person reads it: "Class", "Packet"
  std::string type;    // the class it is one of ("TiP/Packet", "Texture"), empty for a kind nobody knows
  std::shared_ptr<const Json> json;  // null when the file isn't a JSON object
  std::string problem;               // why it isn't, or what is wrong with its name
};

struct FolderEntry {
  std::string path;  // "MyMod", "MyMod/Garden"
  std::vector<std::string> folders;
};

// A component type or a component class, with every property it has.
struct ComponentShape {
  std::string help;
  bool transform = true;
  std::vector<content::Property> properties;
};

class Workspace {
 public:
  explicit Workspace(std::filesystem::path root);
  Workspace(const Workspace&) = delete;
  Workspace& operator=(const Workspace&) = delete;

  // Reads the mods folder again; a file that hasn't changed isn't read twice.
  void Refresh();
  // Goes up with every Refresh, for whoever keeps something made from it.
  uint64_t revision() const { return revision_; }

  ModList& mods() { return mods_; }
  const std::filesystem::path& root() const { return mods_.root(); }

  // Every asset, by mod and then by path.
  const std::vector<std::shared_ptr<const AssetEntry>>& assets() const { return assets_; }
  std::shared_ptr<const AssetEntry> Find(std::string_view path) const;
  // A mod or a folder of its content, null for none.
  const FolderEntry* FindFolder(std::string_view path) const;
  // Where a path's folder and file are, whether they're there or not.
  std::filesystem::path FolderOnDisk(std::string_view path) const;
  std::filesystem::path FileOnDisk(std::string_view path) const;

  // Types. A struct's fields have their defaults filled in.
  const content::Enum* FindEnum(std::string_view path);
  const content::Struct* FindStruct(std::string_view path);
  const content::TypeLookup& types() const { return types_; }
  // The value a property has when nothing gives one.
  Json DefaultOf(const content::Property& property) const;

  // Classes: every property of one, its ancestors' first, each with the class's value for it.
  std::vector<content::Property> PropertiesOf(std::string_view class_path) const;
  bool IsA(std::string_view class_path, std::string_view base) const;
  // The nearest class of the game's a class is one of, or component type; itself for one that isn't a mod's.
  std::string GameClassOf(std::string_view class_path) const;
  std::optional<ComponentShape> FindComponent(std::string_view path) const;

  // Whether anything has the path: a mod's asset, a class, or an asset of the game's own.
  bool Exists(std::string_view path);
  // Whether a mod may name a path: its own, one of a mod it depends on, or the game's.
  bool MayUse(std::string_view mod, std::string_view path) const;
  // What a mod may pick, the game's first: assets of a class (any for an empty one), and the types of each sort.
  std::vector<std::string> AssetsOfClass(std::string_view mod, std::string_view of) const;
  std::vector<std::string> Enums(std::string_view mod) const;
  std::vector<std::string> Structs(std::string_view mod) const;
  std::vector<std::string> Classes(std::string_view mod) const;
  std::vector<std::string> Components(std::string_view mod) const;
  std::vector<std::string> Worlds(std::string_view mod) const;
  // The tables a string can be picked from.
  std::vector<std::string> StringSources(std::string_view mod) const;

  // Changes to the files. Each is false with why when it couldn't be done, and reads the folder again when it was.
  bool Save(std::string_view path, const Json& json, std::string* why);
  bool Create(std::string_view path, const Json& json, std::string* why);
  bool CreateFolder(std::string_view path, std::string* why);
  bool CreateMod(const std::string& folder, std::string* why);
  bool Duplicate(std::string_view path, std::string* copy, std::string* why);
  // An asset or a folder under another path of the same mod. Every mod's files naming it name the new path.
  bool Rename(std::string_view from, std::string_view to, std::string* why);
  // An asset or a folder, with the files beside it, into the trash folder of the mods folder.
  bool Delete(std::string_view path, std::string* why);
  // The assets naming a path, or one inside it, besides the path's own.
  std::vector<std::string> NamedBy(std::string_view path) const;

  static constexpr std::string_view kTrashFolder = ".trash";

 private:
  void ReadMod(const ModInfo& mod);
  std::shared_ptr<const AssetEntry> ReadEntry(const std::string& path, const std::string& mod, const std::filesystem::path& file) const;
  void ForUsable(std::string_view mod, const std::function<void(const AssetEntry& asset)>& visit) const;
  std::vector<std::string> UsableOf(std::string_view mod, content::AssetKind kind) const;
  void Renamed(const std::string& from, const std::string& to);

  ModList mods_;
  uint64_t revision_ = 0;
  std::vector<std::shared_ptr<const AssetEntry>> assets_;
  std::map<std::string, std::shared_ptr<const AssetEntry>, std::less<>> by_path_;  // lower case
  std::map<std::string, FolderEntry, std::less<>> folders_;                        // lower case
  std::map<std::string, std::optional<content::Enum>, std::less<>> enums_;         // as they're asked for
  std::map<std::string, std::optional<content::Struct>, std::less<>> structs_;
  std::map<std::string, bool, std::less<>> exists_;
  content::TypeLookup types_;
};

// An asset's class, for one of the fabric's own kinds; empty for the kinds that are types themselves (an enum).
std::string_view ClassOfKind(content::AssetKind kind);

}  // namespace detip::native::fabric::ui
