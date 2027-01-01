#include "fabric/mods.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>
#include <toml++/toml.hpp>

#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric {
namespace {

constexpr std::array<std::string_view, 2> kNativeExtensions = {".asi", ".dll"};

std::vector<std::filesystem::path> FilesWith(const std::filesystem::path& dir, auto&& accept) {
  std::vector<std::filesystem::path> files;
  std::error_code error;
  for (const auto& entry : std::filesystem::directory_iterator(dir, error)) {
    if (entry.is_regular_file(error) && accept(Lower(Utf8(entry.path().extension())))) files.push_back(entry.path());
  }
  return files;
}

// The files `accept` takes in a folder and the folders below it, by path.
std::vector<std::filesystem::path> FilesBelow(const std::filesystem::path& dir, auto&& accept) {
  std::vector<std::filesystem::path> files;
  std::error_code error;
  for (auto it = std::filesystem::recursive_directory_iterator(dir, error); !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
    std::error_code unreadable;
    if (it->is_regular_file(unreadable) && accept(it->path())) files.push_back(it->path());
  }
  std::sort(files.begin(), files.end());
  return files;
}

std::string ReadText(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

nlohmann::json ReadJson(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return {};
  return nlohmann::json::parse(in, nullptr, false);
}

std::string JsonString(const nlohmann::json& json, const char* key) {
  const auto it = json.find(key);
  return it != json.end() && it->is_string() ? it->get<std::string>() : std::string();
}

void ReadMetadata(ModInfo& mod) {
  const nlohmann::json manifest = ReadJson(mod.dir / "manifest.json");
  if (manifest.is_discarded()) mod.metadata_error = "manifest.json isn't JSON";
  if (manifest.is_object()) {
    mod.name = JsonString(manifest, "name");
    mod.description = JsonString(manifest, "description");
    mod.version = JsonString(manifest, "version_number");
  }
  std::error_code error;
  const std::filesystem::path toml_file = mod.dir / "mod.toml";
  if (std::filesystem::is_regular_file(toml_file, error)) {
    try {
      const toml::table table = toml::parse(ReadText(toml_file));
      // A blank entry leaves what the manifest said.
      const auto take = [&](const char* key, std::string& field) {
        if (auto value = table[key].value<std::string>(); value && !value->empty()) field = *value;
      };
      take("name", mod.name);
      take("description", mod.description);
      take("version", mod.version);
      take("author", mod.author);
      take("min_game_version", mod.min_game_version);
      take("language", mod.language);
      take("namespace", mod.wanted_namespace);
      // [[dependencies]] tables of mod and version, or plain folder names.
      if (const toml::array* dependencies = table["dependencies"].as_array()) {
        for (const toml::node& entry : *dependencies) {
          if (auto folder = entry.value<std::string>()) {
            mod.dependencies.push_back({*folder, {}});
          } else if (const toml::table* dependency = entry.as_table()) {
            if (auto folder = (*dependency)["mod"].value<std::string>(); folder && !folder->empty()) mod.dependencies.push_back({*folder, (*dependency)["version"].value_or(std::string())});
          }
        }
      }
    } catch (const toml::parse_error& parse_error) {
      mod.metadata_error = "mod.toml can't be read: " + std::string(parse_error.description()) + " (line " + std::to_string(parse_error.source().begin.line) + ")";
    }
  }
  if (mod.name.empty()) mod.name = mod.folder;
}

std::vector<std::string> StringList(const nlohmann::json& json, const char* key) {
  std::vector<std::string> names;
  const auto it = json.is_object() ? json.find(key) : json.end();
  if (it == json.end() || !it->is_array()) return names;
  for (const auto& name : *it) {
    if (name.is_string()) names.push_back(name.get<std::string>());
  }
  return names;
}

bool Listed(const std::vector<std::string>& names, std::string_view folder) {
  return std::any_of(names.begin(), names.end(), [&](const std::string& name) { return Same(name, folder); });
}

}  // namespace

int CompareVersions(std::string_view a, std::string_view b) {
  const auto split = [](std::string_view version) {
    std::vector<std::string_view> parts;
    size_t start = 0;
    for (size_t i = 0; i <= version.size(); ++i) {
      if (i == version.size() || version[i] == '.' || version[i] == '-' || version[i] == '_') {
        parts.push_back(version.substr(start, i - start));
        start = i + 1;
      }
    }
    return parts;
  };
  const auto number = [](std::string_view part, uint64_t* value) {
    if (part.empty() || !std::all_of(part.begin(), part.end(), [](unsigned char c) { return std::isdigit(c); })) return false;
    *value = 0;
    for (const char c : part) *value = *value * 10 + static_cast<uint64_t>(c - '0');
    return true;
  };
  const std::vector<std::string_view> left = split(a);
  const std::vector<std::string_view> right = split(b);
  for (size_t i = 0; i < std::max(left.size(), right.size()); ++i) {
    const std::string_view x = i < left.size() ? left[i] : std::string_view("0");
    const std::string_view y = i < right.size() ? right[i] : std::string_view("0");
    uint64_t nx = 0;
    uint64_t ny = 0;
    if (number(x, &nx) && number(y, &ny)) {
      if (nx != ny) return nx < ny ? -1 : 1;
    } else if (const int text = Lower(x).compare(Lower(y)); text != 0) {
      return text < 0 ? -1 : 1;
    }
  }
  return 0;
}

std::vector<ModInfo> LoadableMods(const std::vector<ModInfo>& enabled, std::string_view game_version, std::vector<RefusedMod>* refused) {
  const auto find = [&enabled](std::string_view folder) {
    return std::find_if(enabled.begin(), enabled.end(), [folder](const ModInfo& mod) { return Same(mod.folder, folder); });
  };
  std::vector<std::string> reason(enabled.size());
  for (size_t i = 0; i < enabled.size(); ++i) {
    const ModInfo& mod = enabled[i];
    if (!game_version.empty() && !mod.min_game_version.empty() && CompareVersions(game_version, mod.min_game_version) < 0) {
      reason[i] = "needs game version " + mod.min_game_version + " or later, and this is " + std::string(game_version);
      continue;
    }
    for (const ModDependency& dependency : mod.dependencies) {
      const auto found = find(dependency.mod);
      if (found == enabled.end()) {
        reason[i] = "needs the mod " + dependency.mod + ", which isn't installed and enabled";
        break;
      }
      if (!dependency.version.empty() && CompareVersions(found->version, dependency.version) < 0) {
        reason[i] = "needs " + dependency.mod + " " + dependency.version + " or later, and it is " + (found->version.empty() ? std::string("unversioned") : found->version);
        break;
      }
    }
  }
  // A mod whose dependency can't load can't either, however deep.
  for (bool changed = true; changed;) {
    changed = false;
    for (size_t i = 0; i < enabled.size(); ++i) {
      if (!reason[i].empty()) continue;
      for (const ModDependency& dependency : enabled[i].dependencies) {
        const size_t index = static_cast<size_t>(find(dependency.mod) - enabled.begin());
        if (!reason[index].empty()) {
          reason[i] = "needs " + dependency.mod + ", which can't load";
          changed = true;
          break;
        }
      }
    }
  }
  // Each mod after its dependencies, otherwise in load order; what can never be placed is in a circle.
  std::vector<ModInfo> order;
  std::vector<bool> placed(enabled.size());
  for (bool progress = true; progress;) {
    progress = false;
    for (size_t i = 0; i < enabled.size(); ++i) {
      if (placed[i] || !reason[i].empty()) continue;
      const bool ready = std::all_of(enabled[i].dependencies.begin(), enabled[i].dependencies.end(), [&](const ModDependency& dependency) { return placed[static_cast<size_t>(find(dependency.mod) - enabled.begin())]; });
      if (!ready) continue;
      order.push_back(enabled[i]);
      placed[i] = true;
      progress = true;
      break;
    }
  }
  for (size_t i = 0; i < enabled.size(); ++i) {
    if (!placed[i] && reason[i].empty()) reason[i] = "its dependencies go round in a circle";
    if (!reason[i].empty() && refused) refused->push_back({enabled[i].folder, reason[i]});
  }
  return order;
}

void AssignNamespaces(std::vector<ModInfo>& mods) {
  const auto valid = [](std::string_view name) {
    const auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
    return !name.empty() && name.size() <= kMaxNamespace && letter(name.front()) && std::all_of(name.begin(), name.end(), [&letter](char c) { return letter(c) || (c >= '0' && c <= '9') || c == '_'; });
  };
  std::vector<std::string> taken = {std::string(kGameNamespace)};
  const auto free = [&taken](const std::string& name) { return std::find(taken.begin(), taken.end(), name) == taken.end(); };
  for (ModInfo& mod : mods) {
    mod.name_space.clear();
    if (!mod.wanted_namespace.empty()) {
      if (!valid(mod.wanted_namespace)) Error(mod.folder, {}, "the namespace \"{}\" in its mod.toml isn't 1 to {} of a to z, 0 to 9 and _ after a letter, so its folder's name is taken", mod.wanted_namespace, kMaxNamespace);
      else if (!free(mod.wanted_namespace)) Error(mod.folder, {}, "the namespace \"{}\" in its mod.toml is another's, so its folder's name is taken", mod.wanted_namespace);
      else mod.name_space = mod.wanted_namespace;
    }
    if (mod.name_space.empty()) {
      const std::string own = Lower(mod.folder).substr(0, kMaxNamespace);
      if (valid(own) && free(own)) mod.name_space = own;
      else Warn(mod.folder, {}, "it has no namespace, as its folder's name can't be one or is another's: a \"namespace\" in its mod.toml gives it one");
    }
    if (!mod.name_space.empty()) taken.push_back(mod.name_space);
  }
}

bool WriteMetadata(const ModInfo& mod, std::string* error) {
  const std::filesystem::path file = mod.dir / "mod.toml";
  toml::table table;
  std::error_code code;
  if (std::filesystem::is_regular_file(file, code)) {
    try {
      table = toml::parse(ReadText(file));
    } catch (const toml::parse_error& parse_error) {
      if (error) *error = "mod.toml can't be read (" + std::string(parse_error.description()) + "), so it's left as it is";
      return false;
    }
  }
  const auto put = [&table](const char* key, const std::string& value) {
    if (value.empty()) table.erase(key);
    else table.insert_or_assign(key, value);
  };
  put("name", mod.name);
  put("description", mod.description);
  put("version", mod.version);
  put("author", mod.author);
  put("min_game_version", mod.min_game_version);
  put("language", mod.language);
  put("namespace", mod.wanted_namespace);
  toml::array dependencies;
  for (const ModDependency& dependency : mod.dependencies) {
    toml::table entry{{"mod", dependency.mod}};
    if (!dependency.version.empty()) entry.insert_or_assign("version", dependency.version);
    dependencies.push_back(std::move(entry));
  }
  if (dependencies.empty()) table.erase("dependencies");
  else table.insert_or_assign("dependencies", std::move(dependencies));

  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  out << table << '\n';
  if (!out && error) *error = "couldn't write " + Utf8(file);
  return static_cast<bool>(out);
}

void ModList::Scan() {
  std::vector<ModInfo> found;
  std::error_code error;
  for (const auto& entry : std::filesystem::directory_iterator(root_, error)) {
    const std::string folder = Utf8(entry.path().filename());
    // Dot folders are tool state, and a half finished install is not a mod yet.
    if (!entry.is_directory(error) || folder.starts_with(".") || folder.ends_with(".installing")) continue;
    ModInfo mod{.folder = folder, .dir = entry.path()};
    ReadMetadata(mod);
    found.push_back(std::move(mod));
  }

  const nlohmann::json order = ReadJson(root_ / kOrderFile);
  const std::vector<std::string> load_order = StringList(order, "load_order");
  const std::vector<std::string> disabled = StringList(order, "disabled");

  mods_.clear();
  for (const std::string& name : load_order) {
    auto it = std::find_if(found.begin(), found.end(), [&](const ModInfo& mod) { return Same(mod.folder, name); });
    if (it == found.end() || Listed(disabled, it->folder)) continue;
    mods_.push_back(std::move(*it));
    found.erase(it);
  }
  // What the file doesn't place: new folders join the load order by name, the rest stay off.
  std::sort(found.begin(), found.end(), [](const ModInfo& a, const ModInfo& b) { return Lower(a.folder) < Lower(b.folder); });
  new_.clear();
  std::vector<ModInfo> off;
  for (ModInfo& mod : found) {
    if (!Listed(disabled, mod.folder)) new_.push_back(mod.folder);
    mod.enabled = !Listed(disabled, mod.folder);
    (mod.enabled ? mods_ : off).push_back(std::move(mod));
  }
  for (ModInfo& mod : off) mods_.push_back(std::move(mod));
  SortDisabled();
}

bool ModList::Save() const {
  nlohmann::json order = {{"load_order", nlohmann::json::array()}, {"disabled", nlohmann::json::array()}};
  for (const ModInfo& mod : mods_) order[mod.enabled ? "load_order" : "disabled"].push_back(mod.folder);
  std::error_code error;
  std::filesystem::create_directories(root_, error);
  std::ofstream out(root_ / kOrderFile, std::ios::binary | std::ios::trunc);
  out << order.dump(2) << '\n';
  if (!out) GameError("can't write {}", Utf8(root_ / kOrderFile));
  return static_cast<bool>(out);
}

bool ModList::New(std::string_view folder) const {
  return std::any_of(new_.begin(), new_.end(), [&](const std::string& name) { return Same(name, folder); });
}

size_t ModList::EnabledCount() const { return static_cast<size_t>(std::count_if(mods_.begin(), mods_.end(), [](const ModInfo& mod) { return mod.enabled; })); }

const ModInfo* ModList::Find(std::string_view folder) const {
  auto it = std::find_if(mods_.begin(), mods_.end(), [&](const ModInfo& mod) { return Same(mod.folder, folder); });
  return it != mods_.end() ? &*it : nullptr;
}

void ModList::SetEnabled(size_t index, bool enabled) {
  if (index >= mods_.size() || mods_[index].enabled == enabled) return;
  ModInfo mod = std::move(mods_[index]);
  mods_.erase(mods_.begin() + static_cast<ptrdiff_t>(index));
  mod.enabled = enabled;
  mods_.insert(mods_.begin() + static_cast<ptrdiff_t>(EnabledCount()), std::move(mod));
  SortDisabled();
  Save();
}

void ModList::Move(size_t index, int delta) {
  const size_t enabled = EnabledCount();
  const ptrdiff_t target = static_cast<ptrdiff_t>(index) + delta;
  if (index >= enabled || target < 0 || target >= static_cast<ptrdiff_t>(enabled) || delta == 0) return;
  // Shifts the ones between along, so they keep their order.
  const auto from = mods_.begin() + static_cast<ptrdiff_t>(index);
  const auto to = mods_.begin() + target;
  if (delta > 0) std::rotate(from, from + 1, to + 1);
  else std::rotate(to, from, from + 1);
  Save();
}

void ModList::SetOrder(const std::vector<std::string>& enabled) {
  std::vector<ModInfo> ordered;
  for (const std::string& name : enabled) {
    const auto it = std::find_if(mods_.begin(), mods_.end(), [&](const ModInfo& mod) { return Same(mod.folder, name); });
    if (it == mods_.end()) continue;
    it->enabled = true;
    ordered.push_back(std::move(*it));
    mods_.erase(it);
  }
  for (ModInfo& mod : mods_) mod.enabled = false;
  ordered.insert(ordered.end(), std::make_move_iterator(mods_.begin()), std::make_move_iterator(mods_.end()));
  mods_ = std::move(ordered);
  SortDisabled();
  Save();
}

bool ModList::Rename(size_t index, const std::string& folder, std::string* error) {
  if (index >= mods_.size()) return false;
  ModInfo& mod = mods_[index];
  const std::filesystem::path to = root_ / PathOf(folder);
  std::error_code fs_error;
  if (std::filesystem::exists(to, fs_error) && !std::filesystem::equivalent(to, mod.dir, fs_error)) {
    if (error) *error = "A mod named " + folder + " exists already";
    return false;
  }
  std::filesystem::rename(mod.dir, to, fs_error);
  if (fs_error) {
    if (error) *error = "Could not rename the folder: " + fs_error.message();
    return false;
  }
  if (mod.name == mod.folder) mod.name = folder;
  mod.folder = folder;
  mod.dir = to;
  return Save();
}

void ModList::SortDisabled() {
  const auto first_disabled = mods_.begin() + static_cast<ptrdiff_t>(EnabledCount());
  std::sort(first_disabled, mods_.end(), [](const ModInfo& a, const ModInfo& b) { return Lower(a.name) < Lower(b.name); });
}

std::vector<std::filesystem::path> NativePlugins(const std::filesystem::path& dir) {
  const auto native = [](const std::string& extension) { return std::find(kNativeExtensions.begin(), kNativeExtensions.end(), extension) != kNativeExtensions.end(); };
  std::vector<std::filesystem::path> plugins = FilesWith(dir, native);
  std::vector<std::filesystem::path> nested = FilesWith(dir / "plugins", native);
  plugins.insert(plugins.end(), nested.begin(), nested.end());
  std::sort(plugins.begin(), plugins.end());
  return plugins;
}

std::vector<std::filesystem::path> TexturePack(const std::filesystem::path& dir) {
  return FilesBelow(dir / "textures", [](const std::filesystem::path& file) {
    const std::string extension = Lower(Utf8(file.extension()));
    return extension == ".dds" || extension == ".png";
  });
}

std::vector<std::filesystem::path> LuaScripts(const std::filesystem::path& dir) {
  std::vector<std::filesystem::path> scripts = FilesWith(dir / "scripts", [](const std::string& extension) { return extension == ".lua"; });
  std::sort(scripts.begin(), scripts.end());
  // Then the game assets' own graphs, each compiled beside its asset ("Leaf.graph.lua" for Leaf.json), so it moves,
  // is copied and goes with the asset.
  const std::vector<std::filesystem::path> graphs = FilesBelow(dir / "content", [](const std::filesystem::path& file) { return Lower(Utf8(file.filename())).ends_with(".graph.lua"); });
  scripts.insert(scripts.end(), graphs.begin(), graphs.end());
  return scripts;
}

std::vector<std::filesystem::path> LuaModules(const std::filesystem::path& dir) {
  const std::filesystem::path scripts = dir / "scripts";
  return FilesBelow(scripts, [&scripts](const std::filesystem::path& file) { return Lower(Utf8(file.extension())) == ".lua" && file.parent_path() != scripts; });
}

}  // namespace detip::native::fabric
