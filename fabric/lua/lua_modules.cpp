// `require` as mods have it: a file of the mod's own, looked for in its scripts folder (from a game asset's graph, in the
// folder of the asset first), run once and kept for that mod. Two mods may each have a util.lua. The standard libraries
// are there under their names; native modules never are.
//
//   local util = require("lib.util")    -- mods/MyMod/scripts/lib/util.lua, or lib/util/init.lua

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include "fabric/lua/lua_vm.h"
#include "fabric/names.h"

namespace detip::native::fabric::lua {
namespace {

// The modules loaded, by the mod's folder and the module's name.
constexpr const char* kModules = "fabric.modules";

// The folders a file's `require` looks in.
std::vector<std::filesystem::path> SearchFolders(const std::string& file) {
  constexpr std::string_view kScripts = "/scripts/";
  constexpr std::string_view kContent = "/content/";
  std::vector<std::filesystem::path> folders;
  if (const size_t scripts = file.rfind(kScripts); scripts != std::string::npos) {
    folders.push_back(PathOf(file.substr(0, scripts + kScripts.size())));
  } else if (const size_t content = file.find(kContent); content != std::string::npos) {
    folders.push_back(PathOf(file).parent_path());
    folders.push_back(PathOf(file.substr(0, content) + std::string(kScripts)));
  }
  return folders;
}

// "lib.util" as a path in a folder; empty for a name that would lead out of it.
std::string ModulePath(std::string name) {
  std::replace(name.begin(), name.end(), '.', '/');
  const bool plain = std::none_of(name.begin(), name.end(), [](char c) { return c == ':' || c == '\\'; });
  return plain && !name.starts_with('/') && name.find("//") == std::string::npos ? name : std::string();
}

int Require(lua_State* L) {
  const std::string name = luaL_checkstring(L, 1);
  lua_settop(L, 1);
  lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
  if (lua_getfield(L, 2, name.c_str()) != LUA_TNIL) return 1;
  lua_settop(L, 1);

  const std::string key = CallerMod(L) + ":" + name;
  RegistryTable(L, kModules);
  if (lua_getfield(L, 2, key.c_str()) != LUA_TNIL) return 1;
  lua_pop(L, 1);
  const std::string inside = ModulePath(name);
  if (inside.empty()) return luaL_error(L, "module '%s' isn't a name of a mod's file", name.c_str());
  for (const std::filesystem::path& folder : SearchFolders(CallerFile(L))) {
    for (const char* ending : {".lua", "/init.lua"}) {
      const std::filesystem::path file = folder / PathOf(inside + ending);
      std::ifstream in(file, std::ios::binary);
      if (!in) continue;
      std::ostringstream text;
      text << in.rdbuf();
      const std::string source = text.str();
      const std::string chunk = "@" + Utf8(file);
      if (luaL_loadbufferx(L, source.data(), source.size(), chunk.c_str(), "t") != LUA_OK) return lua_error(L);
      lua_pushvalue(L, 1);
      lua_call(L, 1, 1);
      if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
      }
      lua_pushvalue(L, -1);
      lua_setfield(L, 2, key.c_str());
      return 1;
    }
  }
  return luaL_error(L, "module '%s' isn't in the mod's scripts folder", name.c_str());
}

}  // namespace

void OpenModules(lua_State* L) {
  lua_pushcfunction(L, Require);
  lua_setglobal(L, "require");
  // Nothing of `package` finds files outside a mod or loads native code.
  lua_pushnil(L);
  lua_setglobal(L, "package");
}

}  // namespace detip::native::fabric::lua
