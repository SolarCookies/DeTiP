// The game's namespaces in Lua. Each is a global table; dotted names nest inside it.
//
//   tip.version()                      -- a function
//   tip.max_pinatas, tip.Species.Whirlm -- constants and enums
//   local p = tip.Pinata(handle)        -- an object of a game type, or nil when no such object is there
//   p.happiness = p.happiness + 1       -- fields read and write the game's
//   p:feed(3)                           -- methods
//   p.valid                             -- false once the game destroyed it
//   p.handle                            -- the number the game knows it by

#include <exception>
#include <string>

#include "fabric/lua/lua_vm.h"
#include "fabric/report.h"

namespace detip::native::fabric::lua {
namespace {

constexpr const char* kObjectMeta = "fabric.object";

struct ObjectUD {
  Object object;
};

ObjectUD* TestObject(lua_State* L, int arg) { return static_cast<ObjectUD*>(luaL_testudata(L, arg, kObjectMeta)); }

const Object& CheckSelf(lua_State* L) { return static_cast<ObjectUD*>(luaL_checkudata(L, 1, kObjectMeta))->object; }

const char* NameOf(const Object& object) { return object.type ? object.type->name().c_str() : "object"; }

// Runs one of the game's functions, turning what it throws to refuse into a Lua error.
template <typename F>
auto Guarded(lua_State* L, const std::string& name, F&& run) {
  std::string failure;
  try {
    return run();
  } catch (const std::exception& error) {
    failure = error.what();
  }
  luaL_error(L, "%s: %s", name.c_str(), failure.c_str());
  return decltype(run())();
}

bool IsThere(lua_State* L, const Object& object) {
  return object && (!object.type || Guarded(L, object.type->name(), [&object] { return object.type->IsAlive(object.handle); }));
}

void PushObject(lua_State* L, const Object& object) {
  if (!object) {
    lua_pushnil(L);
    return;
  }
  static_cast<ObjectUD*>(lua_newuserdatauv(L, sizeof(ObjectUD), 0))->object = object;
  luaL_setmetatable(L, kObjectMeta);
}

// Accepts an object that's still there, a handle, or nil for none.
Object CheckObject(lua_State* L, int arg) {
  if (lua_isnoneornil(L, arg)) return {};
  // An avatar of a mod's class goes to the game as its backing's object.
  if (Object backing; AvatarObject(L, arg, backing)) {
    if (!backing) luaL_error(L, "the avatar has no object of the game's: it's gone, or its backing is only a place");
    return backing;
  }
  if (const ObjectUD* held = TestObject(L, arg)) {
    if (!IsThere(L, held->object)) luaL_error(L, "%s is gone", NameOf(held->object));
    return held->object;
  }
  return {.handle = static_cast<uint64_t>(luaL_checkinteger(L, arg)), .type = nullptr};
}

Value CheckValue(lua_State* L, int arg, ValueType type) {
  switch (type) {
    case ValueType::kNone: return {};
    case ValueType::kBool: return Value(lua_toboolean(L, arg) != 0);
    case ValueType::kInt:
      // An object where an integer goes is its handle, for functions that take handles (Namespace::Args types).
      if (TestObject(L, arg)) return Value(static_cast<int64_t>(CheckObject(L, arg).handle));
      return Value(static_cast<int64_t>(luaL_checkinteger(L, arg)));
    case ValueType::kFloat: return Value(static_cast<double>(luaL_checknumber(L, arg)));
    case ValueType::kString: {
      // With its length: a string can hold zero bytes (binary data), which a C string would end at.
      size_t length = 0;
      const char* text = luaL_checklstring(L, arg, &length);
      return Value(std::string(text, length));
    }
    case ValueType::kObject: return Value(CheckObject(L, arg));
  }
  return {};
}

// Calls a game function with the values from `first` on as its arguments; its result.
Value Call(lua_State* L, const FunctionDef& function, int first) {
  std::vector<Value> args;
  args.reserve(function.params.size());
  for (size_t i = 0; i < function.params.size(); ++i) args.push_back(CheckValue(L, first + static_cast<int>(i), function.params[i]));
  return Guarded(L, function.name, [&] { return function.invoke(args); });
}

// A game function: upvalue 1 is its FunctionDef.
int CallFunction(lua_State* L) {
  const Value result = Call(L, *static_cast<const FunctionDef*>(lua_touserdata(L, lua_upvalueindex(1))), 1);
  if (TypeOf(result) == ValueType::kNone) return 0;
  PushValue(L, result);
  return 1;
}

void PushFunction(lua_State* L, const FunctionDef& function) {
  lua_pushlightuserdata(L, const_cast<FunctionDef*>(&function));
  lua_pushcclosure(L, CallFunction, 1);
}

// Objects ------------------------------------------------------------------------------------------------

int ObjectIndex(lua_State* L) {
  const Object self = CheckSelf(L);
  const std::string_view key = luaL_checkstring(L, 2);
  if (key == "handle") {
    lua_pushinteger(L, static_cast<lua_Integer>(self.handle));
    return 1;
  }
  if (key == "valid") {
    lua_pushboolean(L, IsThere(L, self));
    return 1;
  }
  if (key == "type") {
    if (self.type) lua_pushstring(L, NameOf(self));
    else lua_pushnil(L);
    return 1;
  }
  if (const FunctionDef* method = self.type ? self.type->FindMethod(key) : nullptr) {
    PushFunction(L, *method);
    return 1;
  }
  const FieldDef* field = self.type ? self.type->FindField(key) : nullptr;
  if (!field) return luaL_error(L, "%s has no field '%s'", NameOf(self), lua_tostring(L, 2));
  PushValue(L, Call(L, field->get, 1));
  return 1;
}

int ObjectNewIndex(lua_State* L) {
  const Object self = CheckSelf(L);
  const FieldDef* field = self.type ? self.type->FindField(luaL_checkstring(L, 2)) : nullptr;
  if (!field) return luaL_error(L, "%s has no field '%s'", NameOf(self), lua_tostring(L, 2));
  if (!field->set.invoke) return luaL_error(L, "field '%s' can't be set", field->name.c_str());
  lua_remove(L, 2);  // the key: what's left is the object and the value, the setter's arguments
  Call(L, field->set, 1);
  return 0;
}

int ObjectEq(lua_State* L) {
  const ObjectUD* a = TestObject(L, 1);
  const ObjectUD* b = TestObject(L, 2);
  lua_pushboolean(L, a && b && a->object == b->object);
  return 1;
}

int ObjectToString(lua_State* L) {
  const Object self = CheckSelf(L);
  if (IsThere(L, self)) lua_pushfstring(L, "%s(%I)", NameOf(self), static_cast<LUAI_UACINT>(self.handle));
  else lua_pushfstring(L, "%s(gone)", NameOf(self));
  return 1;
}

// Types --------------------------------------------------------------------------------------------------

// tip.Pinata(value): the object a handle or another object stands for as one of the type, nil when none is there.
// Upvalue 1 is the TypeDef, and argument 1 the type's table itself, from __call.
int ConstructObject(lua_State* L) {
  PushObject(L, AsObject(L, 2, *static_cast<const TypeDef*>(lua_touserdata(L, lua_upvalueindex(1)))));
  return 1;
}

void PushType(lua_State* L, const TypeDef& type) {
  lua_newtable(L);
  lua_pushstring(L, type.name().c_str());
  lua_setfield(L, -2, "name");
  lua_newtable(L);
  lua_pushlightuserdata(L, const_cast<TypeDef*>(&type));
  lua_pushcclosure(L, ConstructObject, 1);
  lua_setfield(L, -2, "__call");
  lua_setmetatable(L, -2);
}

// Sets the value on top of the stack at `name` ("tip.garden.money") under the globals, making the tables
// on the way, and pops it.
void SetPath(lua_State* L, std::string_view name) {
  const int value = lua_gettop(L);
  lua_pushglobaltable(L);
  size_t start = 0;
  for (size_t dot = name.find('.'); dot != std::string_view::npos; start = dot + 1, dot = name.find('.', start)) {
    const std::string part(name.substr(start, dot - start));
    lua_getfield(L, -1, part.c_str());
    if (!lua_istable(L, -1)) {
      lua_pop(L, 1);
      lua_newtable(L);
      lua_pushvalue(L, -1);
      lua_setfield(L, -3, part.c_str());
    }
    lua_remove(L, -2);
  }
  lua_pushvalue(L, value);
  lua_setfield(L, -2, std::string(name.substr(start)).c_str());
  lua_settop(L, value - 1);
}

}  // namespace

void PushValue(lua_State* L, const Value& value) {
  switch (TypeOf(value)) {
    case ValueType::kNone: lua_pushnil(L); return;
    case ValueType::kBool: lua_pushboolean(L, std::get<bool>(value)); return;
    case ValueType::kInt: lua_pushinteger(L, std::get<int64_t>(value)); return;
    case ValueType::kFloat: lua_pushnumber(L, std::get<double>(value)); return;
    case ValueType::kString: lua_pushlstring(L, std::get<std::string>(value).data(), std::get<std::string>(value).size()); return;
    case ValueType::kObject: PushObject(L, std::get<Object>(value)); return;
  }
}

Object AsObject(lua_State* L, int arg, const TypeDef& type) {
  Object object;
  if (Object backing; AvatarObject(L, arg, backing)) object = backing;
  else if (const ObjectUD* held = TestObject(L, arg)) object = held->object;
  else if (lua_isinteger(L, arg)) object.handle = static_cast<uint64_t>(lua_tointeger(L, arg));
  object.type = &type;
  return IsThere(L, object) ? object : Object{};
}

void OpenGame(lua_State* L) {
  luaL_newmetatable(L, kObjectMeta);
  lua_pushcfunction(L, ObjectIndex);
  lua_setfield(L, -2, "__index");
  lua_pushcfunction(L, ObjectNewIndex);
  lua_setfield(L, -2, "__newindex");
  lua_pushcfunction(L, ObjectEq);
  lua_setfield(L, -2, "__eq");
  lua_pushcfunction(L, ObjectToString);
  lua_setfield(L, -2, "__tostring");
  lua_pop(L, 1);

  for (const auto& ns : Namespaces()) {
    if (ns->name == "rex") {
      GameError("the game namespace \"rex\" is the fabric's own; rename it");
      continue;
    }
    for (const FunctionDef& function : ns->functions) {
      PushFunction(L, function);
      SetPath(L, function.name);
    }
    for (const ConstantDef& constant : ns->constants) {
      PushValue(L, constant.value);
      SetPath(L, constant.name);
    }
    for (const EnumDef& enumeration : ns->enums) {
      lua_createtable(L, 0, static_cast<int>(enumeration.values.size()));
      for (const auto& [name, value] : enumeration.values) {
        lua_pushinteger(L, value);
        lua_setfield(L, -2, name.c_str());
      }
      SetPath(L, enumeration.name);
    }
    for (const auto& type : ns->types) {
      PushType(L, *type);
      SetPath(L, type->name());
    }
  }
  // Each namespace's Lua sees every namespace's globals.
  for (const auto& ns : Namespaces()) {
    for (const std::string& source : ns->lua) {
      const std::string chunk = "=" + ns->name;
      if (luaL_loadbuffer(L, source.data(), source.size(), chunk.c_str()) != LUA_OK) {
        GameError("the {} namespace's Lua: {}", ns->name, lua_tostring(L, -1));
        lua_pop(L, 1);
        continue;
      }
      CallProtected(L, 0, 0, chunk.c_str() + 1);
    }
  }
}

}  // namespace detip::native::fabric::lua
