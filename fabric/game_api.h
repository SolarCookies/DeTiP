#pragma once

// The game's own modding API: the functions, types, enums, constants and events a game offers its mods. The game declares
// them once, in C++, and every front end hands them on in its own language: Lua sees tables and objects, and a node
// editor its nodes. The fabric itself knows nothing about any one game; it only carries what the game declares.
//
//   fabric::Namespace game("tip");
//   game.Function("version", [] { return std::string("1.0"); });
//   game.Function("garden.money", [] { return ReadMoney(); });
//   game.Constant("max_pinatas", 64);
//   game.Enum("Species", {{"Whirlm", 0}, {"Sparrowmint", 1}});
//
//   fabric::TypeDef& pinata = game.Type("Pinata");
//   pinata.Alive([](uint64_t handle) { return FindPinata(handle) != nullptr; });
//   pinata.Field("species", [](fabric::Object self) { return FindPinata(self.handle)->species; });
//   pinata.Field("happiness", [](fabric::Object self) { return Happiness(self); }, [](fabric::Object self, float value) { SetHappiness(self, value); });
//   pinata.Method("feed", [](fabric::Object self, int64_t item) { Feed(self.handle, item); });
//
//   static const fabric::Event garden_loaded = game.Event("garden_loaded");
//   garden_loaded.Fire(fabric::Object{garden_handle, &garden});
//
// Declare everything before fabric::Start, which is when mods load and read it. Functions run on the thread the mod calls
// from, the one the fabric ticks on and events are fired on: the game's.

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace detip::native::fabric {

class TypeDef;

// One of the game's objects: what it is and the game's handle of it, whatever number the game finds it by again (an id, an
// index and a generation). 0 is "no object". Never a pointer: a mod may keep one long after the object is gone.
struct Object {
  uint64_t handle = 0;
  const TypeDef* type = nullptr;
  explicit operator bool() const { return handle != 0; }
  bool operator==(const Object&) const = default;
};

// What crosses between the game and a mod. The index of each alternative is its ValueType.
using Value = std::variant<std::monostate, bool, int64_t, double, std::string, Object>;
enum class ValueType : uint8_t { kNone, kBool, kInt, kFloat, kString, kObject };

inline ValueType TypeOf(const Value& value) { return static_cast<ValueType>(value.index()); }
const char* ValueTypeName(ValueType type);

// A function a mod can call. Arguments arrive already converted to `params`.
struct FunctionDef {
  std::string name;  // full name, "tip.garden.money"
  std::vector<ValueType> params;
  ValueType result = ValueType::kNone;
  std::function<Value(std::span<const Value>)> invoke;
  // Only reads the game: a node editor makes it a value, worked out where its result is used.
  bool pure = false;
  // What it does, for whoever lists it; empty for none.
  std::string description;
};

namespace detail {

template <typename T>
struct Marshal;

template <>
struct Marshal<bool> {
  static constexpr ValueType kType = ValueType::kBool;
  static bool From(const Value& value) { return std::get<bool>(value); }
};

template <typename T>
  requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
struct Marshal<T> {
  static constexpr ValueType kType = ValueType::kInt;
  static T From(const Value& value) { return static_cast<T>(std::get<int64_t>(value)); }
};

template <typename T>
  requires std::is_floating_point_v<T>
struct Marshal<T> {
  static constexpr ValueType kType = ValueType::kFloat;
  static T From(const Value& value) { return static_cast<T>(std::get<double>(value)); }
};

template <>
struct Marshal<std::string> {
  static constexpr ValueType kType = ValueType::kString;
  static const std::string& From(const Value& value) { return std::get<std::string>(value); }
};

template <>
struct Marshal<std::string_view> {
  static constexpr ValueType kType = ValueType::kString;
  static std::string_view From(const Value& value) { return std::get<std::string>(value); }
};

template <>
struct Marshal<const char*> {
  static constexpr ValueType kType = ValueType::kString;
  static const char* From(const Value& value) { return std::get<std::string>(value).c_str(); }
};

template <>
struct Marshal<Object> {
  static constexpr ValueType kType = ValueType::kObject;
  static Object From(const Value& value) { return std::get<Object>(value); }
};

template <typename T>
Value ToValue(T&& result) {
  using R = std::remove_cvref_t<T>;
  if constexpr (std::is_same_v<R, Value>) return std::forward<T>(result);
  else if constexpr (std::is_same_v<R, bool>) return Value(result);
  else if constexpr (std::is_integral_v<R>) return Value(static_cast<int64_t>(result));
  else if constexpr (std::is_floating_point_v<R>) return Value(static_cast<double>(result));
  else if constexpr (std::is_same_v<R, Object>) return Value(result);
  else return Value(std::string(std::forward<T>(result)));
}

template <typename T>
constexpr ValueType ResultType() {
  using R = std::remove_cvref_t<T>;
  if constexpr (std::is_void_v<R>) return ValueType::kNone;
  else if constexpr (std::is_same_v<R, bool>) return ValueType::kBool;
  else if constexpr (std::is_integral_v<R>) return ValueType::kInt;
  else if constexpr (std::is_floating_point_v<R>) return ValueType::kFloat;
  else if constexpr (std::is_same_v<R, Object>) return ValueType::kObject;
  else return ValueType::kString;
}

template <typename F>
struct Signature : Signature<decltype(&F::operator())> {};
template <typename R, typename... A>
struct Signature<R (*)(A...)> {
  using Result = R;
  using Args = std::tuple<std::remove_cvref_t<A>...>;
};
template <typename C, typename R, typename... A>
struct Signature<R (C::*)(A...) const> : Signature<R (*)(A...)> {};
template <typename C, typename R, typename... A>
struct Signature<R (C::*)(A...)> : Signature<R (*)(A...)> {};

template <typename F, typename... A, size_t... I>
Value Invoke(const F& function, std::span<const Value> args, std::index_sequence<I...>) {
  if constexpr (std::is_void_v<std::invoke_result_t<const F&, A...>>) {
    function(Marshal<A>::From(args[I])...);
    return {};
  } else {
    return ToValue(function(Marshal<A>::From(args[I])...));
  }
}

template <typename F, typename Tuple>
struct Binder;
template <typename F, typename... A>
struct Binder<F, std::tuple<A...>> {
  static FunctionDef Make(std::string name, F function) {
    FunctionDef def;
    def.name = std::move(name);
    def.params = {Marshal<A>::kType...};
    def.result = ResultType<typename Signature<std::decay_t<F>>::Result>();
    def.invoke = [function = std::move(function)](std::span<const Value> args) { return Invoke<F, A...>(function, args, std::index_sequence_for<A...>{}); };
    return def;
  }
};

// Any callable with marshalable arguments: bool, integers, floats, std::string, std::string_view, const char*
// and Object.
template <typename F>
FunctionDef MakeFunction(std::string name, F function) {
  using Fn = std::decay_t<F>;
  return Binder<Fn, typename Signature<Fn>::Args>::Make(std::move(name), std::move(function));
}

}  // namespace detail

// A field of a type: how its value is read and, for one that may be set, written. Both take the object first.
struct FieldDef {
  std::string name;
  FunctionDef get;
  FunctionDef set;  // no `invoke` for a field that's only read
};

// A kind of object the game has, so mods can read and change one by the names of its fields and call its methods.
class TypeDef {
 public:
  explicit TypeDef(std::string name) : name_(std::move(name)) {}
  TypeDef(const TypeDef&) = delete;
  TypeDef& operator=(const TypeDef&) = delete;

  // A field read by `get(object)`, and set by `set(object, value)` when there is one.
  template <typename G>
  TypeDef& Field(std::string name, G get) {
    AddField({name, detail::MakeFunction(name_ + "." + name, std::move(get)), {}});
    return *this;
  }
  template <typename G, typename S>
  TypeDef& Field(std::string name, G get, S set) {
    AddField({name, detail::MakeFunction(name_ + "." + name, std::move(get)), detail::MakeFunction(name_ + "." + name, std::move(set))});
    return *this;
  }
  // A function called on an object of this type. Its first argument is the object.
  template <typename F>
  TypeDef& Method(std::string name, F function) {
    AddMethod(detail::MakeFunction(name_ + ":" + name, std::move(function)), name);
    return *this;
  }
  // A method declared already only reads the game (FunctionDef::pure).
  TypeDef& Pure(std::string_view method);
  // What a method declared already does (FunctionDef::description).
  TypeDef& Describe(std::string_view method, std::string description);

  // Whether a handle names an object of this type that's in the game now. Asked before a field is read or set and before a
  // method is called, so a gone object is an error in the mod rather than one in the game; and to see an object of one
  // type as another (a cast), by the same handle, so types of the same objects share their handles. Unset, every handle
  // but 0 does.
  TypeDef& Alive(std::function<bool(uint64_t handle)> alive);
  bool IsAlive(uint64_t handle) const { return handle != 0 && (!alive_ || alive_(handle)); }

  const std::string& name() const { return name_; }  // full name, "tip.Pinata"
  const std::vector<FieldDef>& fields() const { return fields_; }
  const std::vector<std::pair<std::string, FunctionDef>>& methods() const { return methods_; }
  const FieldDef* FindField(std::string_view name) const;
  const FunctionDef* FindMethod(std::string_view name) const;

 private:
  void AddField(FieldDef field);
  void AddMethod(FunctionDef function, std::string short_name);
  FunctionDef* MethodToChange(std::string_view name);

  std::string name_;
  std::vector<FieldDef> fields_;
  std::vector<std::pair<std::string, FunctionDef>> methods_;
  std::function<bool(uint64_t handle)> alive_;
};

// A named event the game fires and mods listen for. Cheap to copy and to fire with nobody listening.
class Event {
 public:
  explicit Event(std::string_view name);

  void Fire(std::span<const Value> args = {}) const;
  template <typename... A>
  void Fire(A&&... args) const {
    if (!HasListeners()) return;
    const Value values[] = {detail::ToValue(std::forward<A>(args))...};
    Fire(std::span<const Value>(values));
  }
  bool HasListeners() const;
  const std::string& name() const;

  struct Cell;

 private:
  Cell* cell_;
};

// Where a game's declarations live. Names given to it are relative: "garden.money" in namespace "tip" is
// "tip.garden.money". Builders for one name refer to the same namespace.
class Namespace {
 public:
  explicit Namespace(std::string name);

  template <typename F>
  Namespace& Function(std::string name, F function) {
    AddFunction(detail::MakeFunction(Qualify(name), std::move(function)));
    return *this;
  }
  Namespace& Constant(std::string name, Value value);
  Namespace& Enum(std::string name, std::vector<std::pair<std::string, int64_t>> values);
  // A type of object. Asking again for the same name returns the same type.
  TypeDef& Type(std::string name);
  fabric::Event Event(std::string name);
  // Lua run once the declarations are globals, before any mod: conveniences built on them, such as
  // functions taking tables or callbacks.
  Namespace& Lua(std::string source);
  // Where a list of the API shows declarations whose names start with `prefix` ("parts." or "part_"): `title`, a
  // category of its own ("Parts"). The longest matching prefix wins; the rest go under Game.
  Namespace& Category(std::string prefix, std::string title);
  // The names of a function's parameters or an event's values, in order: "id", or "part:Part" for a number as one of the
  // namespace's types ("->Vehicle" types a result). A plain value an event fires may say what it is: "seconds:float",
  // "count:int", "name:string" or "on:bool".
  Namespace& Args(std::string name, std::vector<std::string> names);
  // A list of (label, value) a text argument typed with its name in Args ("flag:crates.Flag") is picked from. An argument typed with an enum is picked from its values the same way.
  Namespace& Choices(std::string name, std::vector<std::pair<std::string, std::string>> choices);
  // A list worked out each time it is shown, from the game as it is then: its flags, its worlds.
  Namespace& Choices(std::string name, std::function<std::vector<std::pair<std::string, std::string>>()> list);
  // A function declared already only reads the game (FunctionDef::pure).
  // Only for functions without effects.
  Namespace& Pure(std::string_view name);
  // What a function declared already does (FunctionDef::description).
  Namespace& Describe(std::string_view name, std::string description);

  const std::string& name() const { return name_; }

 private:
  std::string Qualify(std::string_view name) const { return name_ + "." + std::string(name); }
  void AddFunction(FunctionDef function);
  FunctionDef* FunctionToChange(std::string_view name);

  std::string name_;
};

// What the game declared, for the front ends.
struct EnumDef {
  std::string name;
  std::vector<std::pair<std::string, int64_t>> values;
};

struct ConstantDef {
  std::string name;
  Value value;
};

struct NamespaceDef {
  std::string name;
  std::vector<FunctionDef> functions;
  std::vector<ConstantDef> constants;
  std::vector<EnumDef> enums;
  std::vector<std::unique_ptr<TypeDef>> types;
  std::vector<std::string> events;
  std::vector<std::string> lua;  // run in order, after every namespace's declarations
  std::vector<std::pair<std::string, std::string>> categories;  // name prefix (without the namespace), title
  std::vector<std::pair<std::string, std::vector<std::string>>> args;  // full name, its arguments' names
  std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> choices;  // full name, (label, value)
  std::vector<std::pair<std::string, std::function<std::vector<std::pair<std::string, std::string>>()>>> live_choices;
};

const std::vector<std::unique_ptr<NamespaceDef>>& Namespaces();
const FunctionDef* FindFunction(std::string_view name);
const TypeDef* FindType(std::string_view name);

}  // namespace detip::native::fabric
