// The `rex` table: events, time, logging and the mods' settings.
//
//   rex.on("tip.garden_loaded", function(garden) ... end)
//   rex.on("frame", function(seconds) ... end)
//   local speed = rex.cvar.number("mymod_speed", 1.5, "My Mod", "How fast it goes")
//
// What the old game's scripts could do to its code and memory (hooks, calls by address, memory) isn't part of the native
// game: those names are here and say so, so a script that uses them stops with a reason and the mod's assets load all
// the same.

#include <set>
#include <span>
#include <variant>

#include "fabric/content/avatars.h"
#include "fabric/content/classes.h"
#include "fabric/events.h"
#include "fabric/fabric.h"
#include "fabric/lua/lua_vm.h"
#include "fabric/report.h"
#include "fabric/settings.h"

namespace detip::native::fabric::lua {
namespace {

constexpr const char* kEventTable = "fabric.events";
constexpr const char* kWatchTable = "fabric.setting_watchers";

// Events -------------------------------------------------------------------------------------------------

std::set<std::string>& Listened() {
  static std::set<std::string> names;
  return names;
}

// Appends the function at `arg` to the list under `name` in a registry table.
void AppendTo(lua_State* L, const char* table, const char* name, int arg) {
  RegistryTable(L, table);
  if (lua_getfield(L, -1, name) != LUA_TTABLE) {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, name);
  }
  lua_pushvalue(L, arg);
  lua_rawseti(L, -2, static_cast<lua_Integer>(lua_rawlen(L, -2)) + 1);
  lua_pop(L, 2);
}

// The avatar an avatar event (content::IsAvatarEvent) is fired for: its id, the event's first value, while it's there;
// 0 for none.
uint32_t FiredFor(std::span<const Value> args) {
  const int64_t* id = args.empty() ? nullptr : std::get_if<int64_t>(&args.front());
  if (!id || *id <= 0 || *id > UINT32_MAX) return 0;
  const uint32_t avatar = static_cast<uint32_t>(*id);
  return content::ClassOfAvatar(avatar).empty() ? 0 : avatar;
}

// Runs the event's Lua listeners. An avatar event's first value, the avatar's id, comes to them as the avatar itself;
// fired for an avatar that isn't there, it reaches none of them.
void DispatchEvent(const std::string& name, std::span<const Value> args, bool avatar_event) {
  const uint32_t avatar = avatar_event ? FiredFor(args) : 0;
  if (avatar_event && avatar == 0) return;
  VM& vm = Vm();
  std::lock_guard lock(vm.mutex);
  if (!vm.L) return;
  lua_State* L = vm.L;
  RegistryTable(L, kEventTable);
  if (lua_getfield(L, -1, name.c_str()) == LUA_TTABLE) {
    const lua_Integer count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer i = 1; i <= count; ++i) {
      lua_rawgeti(L, -1, i);
      for (size_t at = 0; at < args.size(); ++at) {
        if (at == 0 && avatar_event) PushAvatar(L, avatar);
        else PushValue(L, args[at]);
      }
      CallProtected(L, static_cast<int>(args.size()), 0, name.c_str());
    }
  }
  lua_pop(L, 2);
}

// rex.on(name, fn): "frame" with the seconds since the last frame, or any event the game declares.
int On(lua_State* L) {
  const char* name = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  AppendTo(L, kEventTable, name, 2);
  if (Listened().insert(name).second) events::Listen(name, kOwner, [event = std::string(name), avatar = content::IsAvatarEvent(name)](std::span<const Value> args) { DispatchEvent(event, args, avatar); });
  return 0;
}

// Logging and time ---------------------------------------------------------------------------------------

template <Severity severity>
int Say(lua_State* L) {
  std::string text;
  const int count = lua_gettop(L);
  for (int i = 1; i <= count; ++i) {
    if (i > 1) text += ' ';
    text += luaL_tolstring(L, i, nullptr);
    lua_pop(L, 1);
  }
  Report(severity, CallerMod(L), {}, std::move(text));
  return 0;
}

// Seconds the game has run for the scripts. Only differences mean anything.
int Now(lua_State* L) {
  lua_pushnumber(L, Vm().now);
  return 1;
}

// Settings ------------------------------------------------------------------------------------------------

void PushSetting(lua_State* L, const SettingValue& value) {
  std::visit([L](const auto& held) {
    using T = std::decay_t<decltype(held)>;
    if constexpr (std::is_same_v<T, bool>) lua_pushboolean(L, held);
    else if constexpr (std::is_same_v<T, int64_t>) lua_pushinteger(L, held);
    else if constexpr (std::is_same_v<T, double>) lua_pushnumber(L, held);
    else lua_pushlstring(L, held.data(), held.size());
  }, value);
}

int CvarGet(lua_State* L) {
  const char* name = luaL_checkstring(L, 1);
  if (const std::optional<SettingValue> value = GetSetting(name)) {
    PushSetting(L, *value);
    return 1;
  }
  if (lua_gettop(L) < 2) return luaL_error(L, "unknown cvar '%s'", name);
  lua_pushvalue(L, 2);
  return 1;
}

int CvarSet(lua_State* L) {
  const char* name = luaL_checkstring(L, 1);
  SettingValue value;
  if (lua_isboolean(L, 2)) value = lua_toboolean(L, 2) != 0;
  else if (lua_isinteger(L, 2)) value = static_cast<int64_t>(lua_tointeger(L, 2));
  else if (lua_type(L, 2) == LUA_TNUMBER) value = static_cast<double>(lua_tonumber(L, 2));
  else value = std::string(luaL_checkstring(L, 2));
  std::string why;
  if (!SetSetting(name, value, &why)) return luaL_error(L, "could not set cvar '%s': %s", name, why.c_str());
  return 0;
}

int CvarExists(lua_State* L) {
  lua_pushboolean(L, GetSetting(luaL_checkstring(L, 1)).has_value());
  return 1;
}

// rex.cvar.list(category): the mods' settings' names, those of one category when it's given.
int CvarList(lua_State* L) {
  const std::string category = luaL_optstring(L, 1, "");
  lua_newtable(L);
  lua_Integer index = 0;
  for (const ModSetting& setting : ModSettings()) {
    if (!category.empty() && setting.category != category) continue;
    lua_pushstring(L, setting.name.c_str());
    lua_rawseti(L, -2, ++index);
  }
  return 1;
}

// rex.cvar.boolean, int32, int64, uint32, uint64, number and string: (name, default, category, description).
template <SettingType type>
int CvarDefine(lua_State* L) {
  const char* name = luaL_checkstring(L, 1);
  // There already: one of the game's of the same name, or this one again after a reload. Its value stands.
  if (!GetSetting(name)) {
    ModSetting setting{.name = name, .mod = CallerMod(L), .category = luaL_optstring(L, 3, "Scripts"), .help = luaL_optstring(L, 4, ""), .type = type, .fallback = {}, .value = {}};
    if constexpr (type == SettingType::kBool) setting.fallback = lua_toboolean(L, 2) != 0;
    else if constexpr (type == SettingType::kString) setting.fallback = std::string(luaL_optstring(L, 2, ""));
    else if constexpr (type == SettingType::kNumber) setting.fallback = static_cast<double>(luaL_optnumber(L, 2, 0.0));
    else setting.fallback = static_cast<int64_t>(luaL_optinteger(L, 2, 0));
    std::string why;
    if (!AddModSetting(std::move(setting), &why)) return luaL_error(L, "could not register cvar '%s': %s", name, why.c_str());
  }
  lua_settop(L, 1);
  return CvarGet(L);
}

// rex.cvar.on_change(name, fn): fn(name, value) on the first frame after the setting changed.
int CvarOnChange(lua_State* L) {
  const char* name = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  AppendTo(L, kWatchTable, name, 2);
  return 0;
}

constexpr luaL_Reg kCvarFuncs[] = {
    {"get", CvarGet}, {"set", CvarSet}, {"exists", CvarExists}, {"list", CvarList}, {"on_change", CvarOnChange},
    {"boolean", CvarDefine<SettingType::kBool>}, {"int32", CvarDefine<SettingType::kInt32>}, {"int64", CvarDefine<SettingType::kInt64>},
    {"uint32", CvarDefine<SettingType::kUint32>}, {"uint64", CvarDefine<SettingType::kUint64>}, {"number", CvarDefine<SettingType::kNumber>},
    {"string", CvarDefine<SettingType::kString>},
    {nullptr, nullptr},
};

// The parts that aren't here ------------------------------------------------------------------------------

// Its upvalues are the name and why.
int NotHere(lua_State* L) { return luaL_error(L, "%s isn't in the native game: %s", lua_tostring(L, lua_upvalueindex(1)), lua_tostring(L, lua_upvalueindex(2))); }

void PushNotHere(lua_State* L, const std::string& name, const char* why) {
  lua_pushstring(L, name.c_str());
  lua_pushstring(L, why);
  lua_pushcclosure(L, NotHere, 2);
}

// Reading any field of a table that isn't here. Its upvalues are the table's name and why.
int NotHereIndex(lua_State* L) {
  const char* key = luaL_tolstring(L, 2, nullptr);
  return luaL_error(L, "%s.%s isn't in the native game: %s", lua_tostring(L, lua_upvalueindex(1)), key, lua_tostring(L, lua_upvalueindex(2)));
}

void PushNotHereTable(lua_State* L, const char* name, const char* why) {
  lua_newtable(L);
  lua_newtable(L);
  lua_pushstring(L, name);
  lua_pushstring(L, why);
  lua_pushcclosure(L, NotHereIndex, 2);
  lua_setfield(L, -2, "__index");
  lua_setmetatable(L, -2);
}

constexpr const char* kNoHooks = "it has no code to hook or call by address. Use the game's events and functions (rex.on, tip)";
constexpr const char* kNoMemory = "its memory isn't the console's. Use the game's functions and objects (tip)";
constexpr const char* kNotYet = "it isn't there yet";

constexpr luaL_Reg kRexFuncs[] = {
    {"on", On}, {"now", Now}, {"log", Say<Severity::kInfo>}, {"info", Say<Severity::kInfo>}, {"warn", Say<Severity::kWarning>}, {"error", Say<Severity::kError>}, {"debug", Say<Severity::kDebug>},
    {nullptr, nullptr},
};

}  // namespace

void OpenRex(lua_State* L) {
  luaL_setfuncs(L, kRexFuncs, 0);
  lua_pushstring(L, GameVersion().c_str());
  lua_setfield(L, -2, "version");
  luaL_newlib(L, kCvarFuncs);
  lua_setfield(L, -2, "cvar");
  for (const char* name : {"hook", "hook_after", "unhook", "hooks", "hookable", "call", "midasm", "unmidasm", "midasms"}) {
    PushNotHere(L, "rex." + std::string(name), kNoHooks);
    lua_setfield(L, -2, name);
  }
  PushNotHereTable(L, "rex.mem", kNoMemory);
  lua_setfield(L, -2, "mem");
  PushNotHereTable(L, "rex.switch", kNoHooks);
  lua_setfield(L, -2, "switch");
  PushNotHereTable(L, "rex.input", kNotYet);
  lua_setfield(L, -2, "input");
  PushNotHereTable(L, "rex.draw", kNotYet);
  lua_setfield(L, -2, "draw");
  PushNotHere(L, "rex.screen_text", kNotYet);
  lua_setfield(L, -2, "screen_text");
}

void ResetRex() { Listened().clear(); }

void RunSettingWatchers(lua_State* L) {
  const std::vector<std::string> changed = TakeChangedSettings();
  if (changed.empty()) return;
  RegistryTable(L, kWatchTable);
  for (const std::string& name : changed) {
    const std::optional<SettingValue> value = GetSetting(name);
    if (lua_getfield(L, -1, name.c_str()) == LUA_TTABLE && value) {
      const lua_Integer count = static_cast<lua_Integer>(lua_rawlen(L, -1));
      for (lua_Integer i = 1; i <= count; ++i) {
        lua_rawgeti(L, -1, i);
        lua_pushstring(L, name.c_str());
        PushSetting(L, *value);
        CallProtected(L, 2, 0, "cvar watcher");
      }
    }
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
}

}  // namespace detip::native::fabric::lua
