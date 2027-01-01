#pragma once

// The Lua VM shared by the Lua sources.
//
// One VM runs every Lua mod, on the thread the fabric ticks on and the game fires its events on. An event may be fired
// from another thread too, so every way into the VM takes `mutex` first.

#include <mutex>
#include <string>
#include <string_view>

// Lua is compiled as C++, so its errors unwind C++ frames as exceptions; its headers are included without lua.hpp's
// extern "C".
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

#include "fabric/game_api.h"

namespace detip::native::fabric::lua {

struct VM {
  lua_State* L = nullptr;
  std::recursive_mutex mutex;
  // The mod whose file is loading; outside a load, the mod is found from the calling function's source.
  std::string loading_mod;
  // The seconds ticked so far (rex.now).
  double now = 0.0;
};

VM& Vm();

// The owner of every listener Lua makes, so a reload drops them all at once.
inline constexpr std::string_view kOwner = "lua";

// The parts of the API, each installed into the `rex` table on top of the stack. rex itself (lua_rex.cpp):
void OpenRex(lua_State* L);
// rex.content, the classes (lua_content.cpp).
void OpenContent(lua_State* L);
// rex.world_data (lua_world_data.cpp).
void OpenWorldData(lua_State* L);
// rex.after, rex.every and rex.cancel (lua_timers.cpp), once the `rex` global is set.
void OpenTimers(lua_State* L);
// The game's namespaces, as globals (lua_game.cpp).
void OpenGame(lua_State* L);
// Lua's own `require` made to find a mod's files alone (lua_modules.cpp).
void OpenModules(lua_State* L);

// Drops what rex keeps beside the VM (its listeners' names). The VM is still open.
void ResetRex();
// Runs the setting watchers whose setting changed since the last call. Under the lock.
void RunSettingWatchers(lua_State* L);
// Keeps the mods' world data tables beside the VM before it closes, so a reload gives them back.
void KeepWorldData(lua_State* L);

// Whether the value at `arg` is an avatar of a mod's class; with its backing's game object, none for a gone avatar or
// a backing that's only a place.
bool AvatarObject(lua_State* L, int arg, Object& object);
// Pushes the handle of an avatar of a mod's class, by its id, as rex.content gives one.
void PushAvatar(lua_State* L, uint32_t id);
// A game value as Lua sees it: objects become proxies, none becomes nil.
void PushValue(lua_State* L, const Value& value);
// The value at `arg` as an object of `type`: an object or its handle, where one of `type` is there. None for anything
// else, nil, or a gone object.
Object AsObject(lua_State* L, int arg, const TypeDef& type);

// lua_pcall with a traceback. Reports and pops the error; true on success.
bool CallProtected(lua_State* L, int nargs, int nresults, const char* what);
// The table at registry[key], made if it isn't there, pushed.
void RegistryTable(lua_State* L, const char* key);
// The file of a mod the calling Lua function lives in, as its chunk names it; empty for none.
std::string CallerFile(lua_State* L);
// The mod a Lua function belongs to: the one loading, or the one whose file the caller lives in. "lua" for neither.
std::string CallerMod(lua_State* L);

}  // namespace detip::native::fabric::lua
