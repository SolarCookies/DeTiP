#include "fabric/fabric.h"

#include <algorithm>

#include "fabric/content/asset_registry.h"
#include "fabric/content/assets.h"
#include "fabric/content/avatars.h"
#include "fabric/content/classes.h"
#include "fabric/content/content.h"
#include "fabric/content/game_assets.h"
#include "fabric/content/game_texts.h"
#include "fabric/content/localisation.h"
#include "fabric/content/map_edits.h"
#include "fabric/content/patches.h"
#include "fabric/content/world_saves.h"
#include "fabric/events.h"
#include "fabric/lua/lua_scripts.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "fabric/settings.h"

namespace detip::native::fabric {
namespace {

struct State {
  Options options;
  bool running = false;
  std::vector<ModInfo> loaded;
  std::vector<RefusedMod> refused;
  ModSet set;
};

State& Get() {
  static State state;
  return state;
}

// The fabric's own declarations, once for the program.
void DeclareOwn() {
  static const bool declared = [] {
    using enum content::PropertyType;
    const auto channel = [](const char* name, double value) { return content::PropertyDecl{.name = name, .type = {.type = kFloat}, .value = value, .help = {}}; };
    content::DeclareStruct({.path = std::string(content::kLinearColourStruct), .help = "A colour in linear light", .fields = {channel("r", 1.0), channel("g", 1.0), channel("b", 1.0), channel("a", 1.0)}});
    content::SetModDataSource({.save = lua::SaveWorldData, .restore = lua::RestoreWorldData});
    return true;
  }();
  (void)declared;
}

// What a mod has that this version does nothing with.
void ReportUnused(const ModInfo& mod) {
  if (!mod.metadata_error.empty()) Warn(mod.folder, {}, "{}", mod.metadata_error);
  if (const size_t plugins = NativePlugins(mod.dir).size(); plugins != 0) Warn(mod.folder, {}, "its {} native plugin files were made for another program and aren't loaded", plugins);
  if (const size_t pictures = TexturePack(mod.dir).size(); pictures != 0) Warn(mod.folder, {}, "its texture pack of {} pictures isn't shown yet", pictures);
}

// Everything the mods have but their scripts, each kind after the ones it uses.
void LoadContent(const std::vector<ModInfo>& mods) {
  content::ScanAssets(mods);
  content::LoadTranslations(mods);
  content::LoadModClasses(mods);  // with the enums, structs and tables
  content::LoadLanguageAssets();
  content::LoadGameAssets();
  content::LoadMapEdits();
  content::LoadPatches();
  content::CheckAssetFiles();
  content::WarnOfGameAssets();
}

}  // namespace

bool Start(Options options) {
  State& state = Get();
  if (state.running) {
    GameError("the mods are loaded already");
    return false;
  }
  DeclareOwn();
  const bool again = !state.loaded.empty();
  state = {.options = std::move(options)};
  ModList list(state.options.mods_dir);
  list.Scan();
  const std::vector<ModInfo> enabled(list.mods().begin(), list.mods().begin() + static_cast<ptrdiff_t>(list.EnabledCount()));
  if (!enabled.empty()) Info("{} mods in {}, {} of them on", list.mods().size(), Utf8(list.root()), enabled.size());
  state.loaded = LoadableMods(enabled, state.options.game_version, &state.refused);
  for (const RefusedMod& mod : state.refused) Error(mod.folder, {}, "it can't load: it {}", mod.reason);
  if (state.loaded.empty()) {
    if (again) LoadContent({});
    return false;
  }
  AssignNamespaces(state.loaded);
  for (const ModInfo& mod : state.loaded) ReportUnused(mod);
  OpenSettings(state.options.mods_dir);
  LoadContent(state.loaded);
  state.running = true;
  lua::Start(state.loaded);
  state.set = MakeModSet(state.loaded);
  Info("{} mods loaded with {} assets{}", state.loaded.size(), content::Assets().size(), state.set.hash != 0 ? "; what they change of the game is " + HashText(state.set.hash) : std::string());
  return true;
}

void Stop() {
  State& state = Get();
  if (!state.running) return;
  lua::Stop();
  state.running = false;
}

bool Running() { return Get().running; }

void Tick(double seconds) {
  if (!Get().running) return;
  static const Event frame("frame");
  content::TickPatches();
  content::TickAvatars(seconds);
  lua::Advance(seconds);
  frame.Fire(seconds);
}

const std::vector<ModInfo>& LoadedMods() { return Get().loaded; }

const std::vector<RefusedMod>& RefusedMods() { return Get().refused; }

const ModInfo* FindLoadedMod(std::string_view folder) {
  const std::vector<ModInfo>& mods = Get().loaded;
  const auto found = std::find_if(mods.begin(), mods.end(), [folder](const ModInfo& mod) { return Same(mod.folder, folder); });
  return found != mods.end() ? &*found : nullptr;
}

const ModSet& LoadedModSet() { return Get().set; }

const std::string& GameVersion() { return Get().options.game_version; }

}  // namespace detip::native::fabric
