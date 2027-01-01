#include "fabric/lua/lua_vm.h"

#include <fstream>
#include <sstream>

#include "fabric/content/avatars.h"
#include "fabric/events.h"
#include "fabric/lua/lua_scripts.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::lua {
namespace {

// What math.random starts from, the same in every run.
constexpr lua_Integer kRandomSeed = 0x5EED;
constexpr std::string_view kScriptsFolder = "/scripts/";
constexpr std::string_view kContentFolder = "/content/";
constexpr std::string_view kGraphScript = ".graph.lua";

std::vector<ScriptMod>& LoadedMods() {
  static std::vector<ScriptMod> loaded;
  return loaded;
}

int Traceback(lua_State* L) {
  if (const char* message = lua_tostring(L, 1)) {
    luaL_traceback(L, L, message, 1);
  } else if (!lua_isnoneornil(L, 1) && !luaL_callmeta(L, 1, "__tostring")) {
    lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
  }
  return 1;
}

int Print(lua_State* L) {
  std::string text;
  const int count = lua_gettop(L);
  for (int i = 1; i <= count; ++i) {
    if (i > 1) text += ' ';
    text += luaL_tolstring(L, i, nullptr);
    lua_pop(L, 1);
  }
  Report(Severity::kInfo, CallerMod(L), {}, std::move(text));
  return 0;
}

void SeedRandom(lua_State* L) {
  lua_getglobal(L, LUA_MATHLIBNAME);
  lua_getfield(L, -1, "randomseed");
  lua_pushinteger(L, kRandomSeed);
  lua_call(L, 1, 0);
  lua_pop(L, 1);
}

lua_State* Create() {
  lua_State* L = luaL_newstate();
  if (!L) return nullptr;
  luaL_openlibs(L);
  SeedRandom(L);
  OpenModules(L);
  lua_newtable(L);
  OpenRex(L);
  OpenContent(L);
  OpenWorldData(L);
  lua_setglobal(L, "rex");
  OpenTimers(L);
  OpenGame(L);
  lua_pushcfunction(L, Print);
  lua_setglobal(L, "print");
  return L;
}

bool RunFile(VM& vm, const std::filesystem::path& path, const std::string& mod) {
  const std::string name = Utf8(path.filename());
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    Error(mod, {}, "{} can't be opened", name);
    return false;
  }
  std::ostringstream source;
  source << file.rdbuf();
  const std::string text = source.str();
  const std::string chunk = "@" + Utf8(path);
  // Text alone: a compiled chunk of another Lua, or a made up one, could do anything.
  if (luaL_loadbufferx(vm.L, text.data(), text.size(), chunk.c_str(), "t") != LUA_OK) {
    Error(mod, {}, "{} isn't Lua: {}", name, lua_tostring(vm.L, -1));
    lua_pop(vm.L, 1);
    return false;
  }
  vm.loading_mod = mod;
  const bool ok = CallProtected(vm.L, 0, 0, name.c_str());
  vm.loading_mod.clear();
  return ok;
}

// The folder of the mod a chunk's file is in: what's before its scripts folder, or for a game asset's graph, compiled
// beside the asset, before its content folder. Empty for a chunk of no mod.
std::string_view ModFolderOf(std::string_view source) {
  if (source.empty() || source.front() != '@') return {};
  size_t folder = source.rfind(kScriptsFolder);
  if (folder == std::string_view::npos && source.ends_with(kGraphScript)) folder = source.find(kContentFolder);
  return folder == std::string_view::npos ? std::string_view() : source.substr(1, folder - 1);
}

}  // namespace

VM& Vm() {
  static VM vm;
  return vm;
}

bool CallProtected(lua_State* L, int nargs, int nresults, const char* what) {
  const int handler = lua_gettop(L) - nargs;
  lua_pushcfunction(L, Traceback);
  lua_insert(L, handler);
  const int status = lua_pcall(L, nargs, nresults, handler);
  lua_remove(L, handler);
  if (status == LUA_OK) return true;
  const char* message = lua_tostring(L, -1);
  Error(CallerMod(L), {}, "{}: {}", what, message ? message : "error");
  lua_pop(L, 1);
  return false;
}

void RegistryTable(lua_State* L, const char* key) {
  lua_getfield(L, LUA_REGISTRYINDEX, key);
  if (lua_istable(L, -1)) return;
  lua_pop(L, 1);
  lua_newtable(L);
  lua_pushvalue(L, -1);
  lua_setfield(L, LUA_REGISTRYINDEX, key);
}

std::string CallerFile(lua_State* L) {
  // The innermost Lua function on the stack that lives in a file of a mod's.
  lua_Debug ar;
  for (int level = 0; lua_getstack(L, level, &ar); ++level) {
    lua_getinfo(L, "S", &ar);
    const std::string_view source(ar.source, ar.srclen);
    if (!ModFolderOf(source).empty()) return std::string(source.substr(1));
  }
  return {};
}

std::string CallerMod(lua_State* L) {
  const VM& vm = Vm();
  if (!vm.loading_mod.empty()) return vm.loading_mod;
  const std::string source = "@" + CallerFile(L);
  const std::string_view folder = ModFolderOf(source);
  return folder.empty() ? "lua" : std::string(folder.substr(folder.rfind('/') + 1));
}

void Start(const std::vector<ModInfo>& mods) {
  VM& vm = Vm();
  std::lock_guard lock(vm.mutex);
  if (vm.L) return;
  std::vector<std::pair<std::string, std::vector<std::filesystem::path>>> scripted;
  for (const ModInfo& mod : mods) {
    if (std::vector<std::filesystem::path> files = LuaScripts(mod.dir); !files.empty()) scripted.emplace_back(mod.folder, std::move(files));
  }
  if (scripted.empty()) return;
  vm.now = 0.0;
  vm.L = Create();
  if (!vm.L) {
    GameError("can't create the Lua VM");
    return;
  }
  // The avatars already there (the saved ones a reload keeps) are new to these scripts: their class graphs start each.
  content::AnnounceAvatars();
  for (const auto& [mod, files] : scripted) {
    ScriptMod& record = LoadedMods().emplace_back(ScriptMod{.name = mod, .files = {}, .error = {}});
    for (const std::filesystem::path& file : files) {
      if (RunFile(vm, file, mod)) record.files.push_back(Utf8(file.filename()));
      else if (record.error.empty()) record.error = Utf8(file.filename()) + " failed";
    }
    Report(Severity::kInfo, mod, {}, std::format("{} of {} scripts ran", record.files.size(), files.size()));
  }
}

void Stop() {
  VM& vm = Vm();
  std::lock_guard lock(vm.mutex);
  if (!vm.L) return;
  events::UnlistenAll(kOwner);
  ResetRex();
  // The avatars the scripts spawned go with them, but for the saved ones; the world data waits for the next VM.
  content::RemoveAllAvatars();
  KeepWorldData(vm.L);
  lua_close(vm.L);
  vm.L = nullptr;
  LoadedMods().clear();
}

bool Running() {
  VM& vm = Vm();
  std::lock_guard lock(vm.mutex);
  return vm.L != nullptr;
}

const std::vector<ScriptMod>& Loaded() { return LoadedMods(); }

void Advance(double seconds) {
  VM& vm = Vm();
  std::lock_guard lock(vm.mutex);
  if (!vm.L) return;
  vm.now += seconds;
  RunSettingWatchers(vm.L);
}

}  // namespace detip::native::fabric::lua
