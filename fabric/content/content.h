#pragma once

// Content: the classes a game declares and the ones mods make as assets in their content folders
// (docs/native_fabric.md). Every class comes from Object; a class names its parent and keeps only the
// properties it adds and the defaults it changes.
//
// A game class can stand for one of the game's types (fabric::Namespace::Type), so the class and the type are one
// thing to graphs and Lua: what the type's objects are, and where they sit in the hierarchy. A class below it without
// a type of its own says which of the type's objects are one of it.
//
//   fabric::content::DeclareClass({.path = "TiP/Object", .type = "tip.Object", .help = "Any of the game's objects"});
//   fabric::content::DeclareClass({.path = "TiP/Avatar", .parent = "TiP/Object", .type = "tip.Avatar"});
//   fabric::content::DeclareClass({.path = "TiP/Pinata", .parent = "TiP/Avatar", .test = IsPinata});
//
// Properties can also hold the game's enums and structs, and arrays and maps of any of their types:
//
//   fabric::content::DeclareStruct({.path = "TiP/TagRequirement", .fields = {{.name = "tag", .type = {.type = PropertyType::kInt}}, {.name = "requirement", .type = {.type = PropertyType::kEnum, .of = "tip.Requirement"}}}});

#include <any>
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "fabric/game_api.h"

namespace detip::native::fabric::content {

// What a property holds. An asset property is a path to another asset ("MyMod/Thumbs/Rock"), or empty for none; an
// enum property one of an enum's values, by name; a struct property a value of each of the struct's fields; a JSON
// property anything at all, for what no type describes (a list of steps with fields of their own each): the asset type's
// `check` looks at it.
enum class PropertyType { kBool, kInt, kFloat, kString, kText, kAsset, kEnum, kStruct, kJson };

// One value, an ordered list of them, or values each under a key.
enum class Container { kSingle, kArray, kMap };

// A property's or a struct field's type: a property type, in a container.
struct ValueType {
  PropertyType type = PropertyType::kInt;
  // What the type names. kEnum: the enum, a game's by its Lua name ("tip.Weather") or a mod's by its path; kStruct:
  // the struct; kAsset: the class the asset must be, empty for any; kString: a data table whose row names it's one of
  // ("TiP/Effects", the game's effects), empty for any string.
  std::string of;
  Container container = Container::kSingle;
  // A map's keys: bool, int, string, an enum or an asset, with what that names.
  PropertyType key = PropertyType::kString;
  std::string key_of;

  bool operator==(const ValueType&) const = default;
};

// A property's value, as a game gives one: none (an empty asset, or a container's or struct's empty value), or a value
// of its type. An enum value is its name.
using PropertyValue = std::variant<std::monostate, bool, int64_t, double, std::string>;

struct PropertyDecl {
  std::string name;
  ValueType type;
  PropertyValue value;
  std::string help;
};

// Whether an object of the class's type is one of the class: is this avatar a pinata. It gets the object as the type
// holds it, on the thread the mod asking runs on.
using ClassTest = std::function<bool(const Object& object)>;

// A game event an avatar class's graph can start with (ClassDecl::events; docs/native_fabric.md, Class graphs):
// the game fires it for one avatar, its Args naming the avatar first ("tip.avatar_interacted(avatar, button)"), and the
// graph of the avatar's class runs it for that avatar as Self. The game fires it with the avatar's id first, as an
// int64 (ComponentContext::avatar, BackingRequest::avatar). Lua gets that value as the avatar
// itself, in a class graph and in a plain rex.on alike; fired with an id no avatar has now, it reaches no Lua at all.
struct ClassEventDecl {
  std::string event;  // its full name ("tip.avatar_interacted")
  std::string title;  // its node's title on a class graph ("On Interact"); the event's own when empty
};

// An avatar's property values, as its backing and components see them: every property of its class, by name, as the
// avatar has it. A value no PropertyValue holds (an array, a map, a struct) is none under its name, and its parts are
// each under the name with a dot and the part: a list's elements by index ("points.0"), a map's entries by key
// ("prompts.A", a key that isn't a string by its JSON), a struct's fields by name ("tint.r"), a struct's own fields the
// same way again. An enum's value is its value's name.
using AvatarValues = std::map<std::string, PropertyValue>;

struct ClassDecl {
  // Under a path of the game's own ("TiP/Pinata").
  std::string path;
  // "Object" or a class declared before it.
  std::string parent = "Object";
  std::string help;
  // The game type the class stands for, by full name ("tip.Avatar"). Empty: its objects are of its parent's type.
  std::string type;
  // For a class without a type of its own, which of its type's objects are one of it. Unset: every one of them that is
  // one of its parent.
  ClassTest test;
  std::vector<PropertyDecl> properties;
  // Game events its avatars' class graphs can start with, beside the fabric's own (spawned, ticked, removed); a class
  // has its ancestors' too. Each is declared with Namespace::Event, its Args naming the avatar first.
  std::vector<ClassEventDecl> events;
};

// Declares one of the game's classes. Before fabric::Start, after the types it names; false (logged) for a bad
// name, a taken path, an unknown parent or an unknown type.
bool DeclareClass(ClassDecl decl);

// A struct of the game's: a named set of typed fields, each with a default, which mods use as they use their own
// structs and can't change. The game's enums are the ones it declares through its API (Namespace::Enum), named as
// Lua names them ("tip.Weather").
struct StructDecl {
  // Under a path of the game's own ("TiP/TagRequirement").
  std::string path;
  std::string help;
  std::vector<PropertyDecl> fields;
};

// Declares one of the game's structs. Before fabric::Start, after the enums and structs its fields name; false
// (logged) for a bad name, a taken path or a field of a type that isn't there.
bool DeclareStruct(StructDecl decl);

// The fabric's own struct of a colour in linear light, the sRGB curve undone (r, g, b and a, each 0 to 1 for a colour in
// range). Declared by fabric::Start, under the path the old mod system gave it, which mods' files name.
inline constexpr std::string_view kLinearColourStruct = "Rex" "Fabric/LinearColour";

// A language the game's texts come in: its code, as its files name it ("french"), and its name as the player reads it.
struct LanguageDecl {
  std::string code;
  std::string name;
};

// Declares the game's languages, the first being the one a mod writes in when it doesn't say, and how to tell which one
// the game shows now (from any thread; empty when it can't say yet). Mods' texts translate into it
// (docs/native_fabric.md, Localisation). Before fabric::Start.
void DeclareLanguages(std::vector<LanguageDecl> languages, std::function<std::string()> current);

// One of the game's own texts (docs/native_fabric.md, The game's texts).
struct GameText {
  // How the game finds it, the same in every language: what a language asset keys its text by.
  std::string id;
  // Its name, where the game's API knows one; empty where it doesn't.
  std::string label;
  // As the language the game shows has it.
  std::string text;
};

// The texts the game keeps together (in Trouble in Paradise, a loctext asset), under the group's name.
struct GameTextGroup {
  std::string name;
  std::vector<GameText> texts;
};

// How a game lets mods change its own texts, with language assets: what its texts are, and how to show the mods'.
struct GameTextsDecl {
  // Lists every text as the language the game shows has it. The fabric calls it when the texts are first read, and
  // again after GameTextsChanged, on whatever thread reads them. False when it can't now (off the thread the game's
  // data lives on, or before its data is there): the texts stay as they were until the game calls FillGameTexts.
  std::function<bool(std::vector<GameTextGroup>& groups)> list;
  // The mods' texts in place of the game's: by language code, then by text id. Given again whenever they change (mods
  // loaded, a language asset saved), from any thread; a language the game doesn't show now waits until it does.
  std::function<void(std::map<std::string, std::map<std::string, std::string>> texts)> apply;
};

// Declares how mods change the game's texts. Before fabric::Start; at most one.
void DeclareGameTexts(GameTextsDecl decl);

// The game's texts changed (a language loaded): they're listed again the next time they're read. Any thread.
void GameTextsChanged();

// Lists the game's texts now, from where its `list` can run; false when it still can't. For a game whose `list`
// refused a reader on another thread.
bool FillGameTexts();

// Builds a game table's rows, one row at a time: Row starts one, and the rest fill its fields. A field left alone is
// its default.
class TableRows {
 public:
  virtual ~TableRows() = default;
  // A row under `name`, which follows the asset name rules and is the table's only row of that name.
  virtual void Row(std::string name) = 0;
  // Sets a field of the row to one value: for a struct field, its fields go in as "field.inner".
  virtual void Set(std::string_view field, PropertyValue value) = 0;
  // Adds a value to an array field.
  virtual void Add(std::string_view field, PropertyValue value) = 0;
  // Puts a value under a key in a map field; for a map of structs, `inner` names the struct's field it sets.
  virtual void Put(std::string_view field, PropertyValue key, PropertyValue value, std::string_view inner = {}) = 0;
};

// A data table of the game's (docs/native_fabric.md, The game's tables): rows of one of its structs, made from
// the game's data rather than a file, which mods read as they read their own tables and can't change.
struct TableDecl {
  // Under a path of the game's own ("TiP/Pinatas").
  std::string path;
  std::string help;
  // The struct each row is, declared before.
  std::string row;
  // Fills the rows as the game is now. The fabric calls it when the table is read and its rows are out of date (never
  // made, or TableChanged said so), on whatever thread reads it. False when it can't now (off the thread the game's
  // data lives on, or before the data is there): the rows stay as they were until the game calls FillTable.
  std::function<bool(TableRows& rows)> rows;
  // A text or string field of the row struct naming a row as a player knows it ("title": "Sunflower Seed" for the row
  // sunflower), which pickers show in place of the row's name; empty for none.
  std::string label;
};

// Declares one of the game's tables. Before fabric::Start, after its row struct; false (logged) for a bad name, a
// taken path or a struct that isn't there.
bool DeclareTable(TableDecl decl);

// What a game table describes changed (a price set, a requirement moved): its rows are made again the next time it's
// read. Any thread.
void TableChanged(std::string_view path);

// Makes a game table's rows now, from where its `rows` can run; false when it still can't. For a game whose `rows`
// refused a reader on another thread.
bool FillTable(std::string_view path);

// One row of a data table, the game's or a loaded mod's, by its name: its fields as a JSON object in text, every field of
// the table's struct there. None for a table or a row that isn't there, as for a game table whose rows aren't made yet
// (they're made first when they're out of date and the game can make them now). Any thread.
std::optional<std::string> FindTableRow(std::string_view table, std::string_view row);

// A list of strings a game offers for a string to be picked from (docs/native_fabric.md, String lists): named by a
// kString's ValueType::of as a data table is, its editors' pickers offer its strings in its order. Unlike a table it has
// no rows of a struct, so it can mix what no table holds together (Trouble in Paradise's effects: the mods' FX Emitter
// assets by path first, then the game's effects by name). `list` makes it each time a picker opens, on the UI thread.
struct StringListDecl {
  // Under a path of the game's own ("TiP/AnyEffect").
  std::string path;
  std::string help;
  std::function<std::vector<std::string>()> list;
  // A string's name as a player knows it, which pickers show in place of the string; empty for none. Unset for none.
  // On the UI thread, every frame a field holding one of its strings is drawn, so it reads something made already.
  std::function<std::string(std::string_view value)> label;
};

// Declares one of the game's string lists. Before fabric::Start; false (logged) for a bad path, a taken one (a
// table's, class's or struct's too) or no list.
bool DeclareStringList(StringListDecl decl);

// What a string of ValueType::of `of` is picked from: a string list's strings, or a table's row names; empty for
// neither. Any thread, though a string list is made on the thread asking.
std::vector<std::string> StringChoices(std::string_view of);

// A string to pick, with its name as a player knows it (TableDecl::label, StringListDecl::label), empty for none.
struct StringChoice {
  std::string value;
  std::string label;
};

// StringChoices with their labels.
std::vector<StringChoice> LabelledStringChoices(std::string_view of);

// The label of one string of `of`, empty when it has none or isn't one of them.
std::string StringChoiceLabel(std::string_view of, std::string_view value);

// Where something is: a position, a rotation (pitch, yaw and roll, in degrees, turned yaw first, then pitch, then
// roll) and a scale, in the game's units and axes, y up.
struct Transform {
  std::array<double, 3> position{0.0, 0.0, 0.0};
  std::array<double, 3> rotation{0.0, 0.0, 0.0};
  std::array<double, 3> scale{1.0, 1.0, 1.0};
  bool operator==(const Transform&) const = default;
};

// A transform as a 4 x 4 matrix of row vectors, as the game keeps one: the x, y and z axes scaled, then the position.
std::array<float, 16> MatrixOf(const Transform& transform);
// A matrix of MatrixOf's layout as a transform, its axes' lengths as the scale.
Transform TransformOf(const std::array<float, 16>& matrix);
// Where something at `local` is in the world, when what it's on is at `parent`.
Transform Compose(const Transform& parent, const Transform& local);

// What a backing is made as: the avatar it is for, where, and the avatar's values as its class and whoever spawned it
// give them.
struct BackingRequest {
  uint32_t avatar = 0;  // its id, which the game names it by from now on (AvatarEntered)
  std::string path;     // its class
  Transform at;
  AvatarValues values;
};

// What the game makes in the world for an avatar of a mod's class (docs/native_fabric.md, Avatars): a backing
// is offered to the mod classes whose nearest game class is `for_class`, the first one declared for a class being the
// one its mod classes get when they name none. Every function runs on the thread the avatar is spawned and ticked on,
// the game's, and any may throw to refuse, with the reason as its message.
//
// The game's object leads and the avatar follows: the game says when the object enters its world, ticks, is moved and
// leaves (AvatarEntered and the three after it), as those happen to it. Nothing here is asked each frame.
struct BackingDecl {
  // Under a path of the game's own ("TiP/Place").
  std::string path;
  std::string help;
  // The game class it's for ("TiP/Avatar").
  std::string for_class;
  // Makes it; its handle, never 0. It enters the world when the game says so, now or later.
  std::function<uint64_t(const BackingRequest& request)> make;
  std::function<void(uint64_t handle, const Transform& to)> move;
  // Takes it out of the world. The avatar is gone already: what the game says of it from here on is not heard.
  std::function<void(uint64_t handle)> remove;
  // The game's object it is, the same for as long as it's there; unset, or none, for one that's only a place.
  std::function<Object(uint64_t handle)> object;
  // One of the avatar's values was set on it: the backing shows them as they are now. Unset for a backing that only
  // reads them as it's made.
  std::function<void(uint64_t handle, const AvatarValues& values)> apply;
  // What it makes is a thing of the game's own, which the game saves with its world and makes again on its own
  // (ObjectOfClass): the fabric neither saves its avatars nor takes them out when the scripts are loaded again.
  bool of_the_game = false;
};

// Declares one of the game's backings. Before fabric::Start, after the class it's for; false (logged) for a bad
// path, a taken one, an unknown class or a missing function.
bool DeclareBacking(BackingDecl decl);

struct PatchTargetDecl {
  // What a patch's file names it by ("tag").
  std::string kind;
  std::string help;
  // The game class the objects are ("TiP/Avatar"): the class of the avatars adopting them.
  std::string for_class;
  // Every key there is.
  std::function<std::vector<std::string>()> keys;
  // Where the object is now, into `at`; false once it's gone from the world.
  std::function<bool(const Object& object, Transform& at)> where;
  // What a patch may change of the object itself (its file's "values"), each with its value on an object no patch changes.
  std::vector<PropertyDecl> properties;
  // Shows them on the object, every one of the properties by its name. Called on the thread avatars tick on when they
  // change, back to the declared ones too, and never for an object that left. Needed with `properties`.
  std::function<void(const Object& object, const AvatarValues& values)> apply;
};

// Declares one. Before fabric::Start; false (logged) for a taken kind, an unknown class or a missing function.
bool DeclarePatchTarget(PatchTargetDecl decl);
// The kinds the game declared, in order.
std::vector<std::string> PatchTargetKinds();
// Every key of a kind's objects (PatchTargetDecl::keys), empty for a kind nobody declared.
std::vector<std::string> PatchTargetKeys(std::string_view kind);
// What a patch may change of a kind's objects (PatchTargetDecl::properties), empty for a kind nobody declared.
std::vector<PropertyDecl> PatchTargetProperties(std::string_view kind);

// A key a loaded patch names, as its file has it.
struct PatchedKey {
  std::string patch;  // the patch's path
  std::string key;
};
// Those of a kind, so the game need only say the objects something is put on (ObjectEntered). They change when the mods'
// files are loaded again, which PatchesLoaded counts.
std::vector<PatchedKey> PatchedKeys(std::string_view kind);
uint64_t PatchesLoaded();
// One of the game's objects is in the world with these keys of a target's kind: the patches naming one of them adopt it
// on the next tick. Saying it again with other keys adopts it again as they say; with none, that kind's patches come
// off it. An object has keys of each kind on their own: a pinata by its tag, and by the pattern it wears, keeps both
// kinds' patches. Any thread.
//
// With `values`, the object's own values for its patches' exposed properties (PatchExposedProperties), each JSON text by
// its key ("MyMod/FirePatch/Fire/colour"), in place of the patch's: a pinata's palette's colour for its fire. Saying it
// again with other values adopts it again.
void ObjectEntered(std::string_view kind, const Object& object, std::vector<std::string> keys, std::map<std::string, std::string> values = {});

// A property of a component of a loaded avatar patch its file lists under "exposed": what else may set it for each object
// the patch adopts (ObjectEntered's `values`).
struct ExposedProperty {
  std::string key;        // the patch, the component and the property: "MyMod/FirePatch/Fire/colour"
  std::string patch;      // the patch's path
  std::string component;  // the component's name
  std::string name;       // the property's
  ValueType type;
  std::string value;      // its value in the patch (its type's default where the patch sets none), JSON text
  std::string help;
};
// Every exposed property of the loaded patches of `kind` naming one of `keys`, the patches in load order, each one's
// components in order. Any thread.
std::vector<ExposedProperty> PatchExposedProperties(std::string_view kind, const std::vector<std::string>& keys);
// Sets an exposed property on the components the patches of `kind` put on one object, on that object alone and as it
// is now (the component's apply shows it, or it's attached again): a value that changes while it's adopted (a palette's
// graph fading a fire's colour). `key` is the property's ("MyMod/FirePatch/Fire/colour"), or without the patch
// ("Fire/colour") for the first of its patches with that component. `value` is JSON text, or plain text for a string
// ("#FF4020"). False, with `why`, for an object no such patch has adopted, a component it doesn't have, a property that
// isn't exposed or a value that doesn't fit. On the thread avatars tick on.
bool SetExposedValue(std::string_view kind, const Object& object, std::string_view key, std::string_view value, std::string* why = nullptr);
// It's leaving the world: its patches' avatars of every kind go at once, their components detached while the object can
// still be read. On the thread avatars tick on; from any other thread they go on the next tick, as `where` finds it
// gone.
void ObjectLeft(const Object& object);

// Avatars for the game (docs/native_fabric.md, Avatars): what a game's own code needs to turn its objects into
// mods' avatars and back. Spawning, removing and saving are for the thread the avatars tick on; the rest any thread.

// An avatar to spawn.
struct SpawnRequest {
  std::string path;  // its class
  Transform at;
  // The values it has of its own rather than its class's, by property: a JSON object as text, empty for none.
  std::string values;
  // The world it's in, empty for the one the player is in (SetWorld).
  std::string world;
  // It's one of its level's (a map edit's Spawn): made each time the level is, so it's never saved, and it stays
  // through a reload of the scripts.
  bool of_level = false;
  // It's saved with its world (SetAvatarSaved).
  bool saved = false;
};

// Spawns an avatar; its id, or 0 with `why`: a class that isn't an avatar class, or a backing that refused. `dropped`
// is told of each of its own values that couldn't be used, which its class's then stands in for. Its components attach
// and its spawned event fires as its backing enters the world (AvatarEntered).
uint32_t SpawnAvatar(const SpawnRequest& request, std::string* why, std::vector<std::string>* dropped = nullptr);

// What the game says of an object a backing made, by its avatar's id, as it happens to the object. All on the thread the
// avatars tick on; for an id that isn't there (removed since) nothing happens.
//
// It's in the world now: the avatar's components attach, and its spawned event fires once the player is in its world too
// (SetWorld). A level's avatars are there while their level still loads, and their scripts wait till it has.
void AvatarEntered(uint32_t id);
// The game has made one of its objects of a mod's class on its own (out of a save, bought, grown): the avatar it is from now
// on, whose backing, the one the class has, knows the object by `handle`, in `world`. Its id, or 0 with `why`. It enters its
// world when the game says so (AvatarEntered), as one a backing was asked for.
uint32_t ObjectOfClass(std::string_view path, uint64_t handle, const Transform& at, std::string_view world, std::string* why);

// It's somewhere else than its backing was made at or last moved to.
void AvatarMoved(uint32_t id, const Transform& at);
// It ticked, `seconds` of its world's time: its components tick, then its tick event fires.
void AvatarTicked(uint32_t id, double seconds);
// It leaves the world, still whole: the avatar's removed event fires, its components detach and it's gone. `with_world`
// when the world itself goes (the game leaves the garden): a saved avatar then comes back with the next visit.
void AvatarLeft(uint32_t id, bool with_world);

// Removes it, its removed event fired, its components detached and its backing removed; false for one that isn't there.
bool RemoveAvatar(uint32_t id);
// Whether the avatar is saved with its world (WorldSaveData): spawned again where it was when the world it's in is
// entered again. False for one that isn't there, for an adopted one (an avatar patch's) and for one of its level's.
bool SetAvatarSaved(uint32_t id, bool saved);
// The avatar whose backing is the game's object, or 0.
uint32_t AvatarOfObject(const Object& object);
// The class of an avatar that's there (removed or gone with its world, it isn't), or empty. For a component's id, its
// type (a component class or the game's type).
std::string ClassOfAvatar(uint32_t id);
// Whether the class `path` is `base` or comes from it, ignoring case.
bool IsA(std::string_view path, std::string_view base);
// The values an avatar of the class is made with when it's given none of its own: each of its properties as the class and
// those above it set it. None for a class that isn't there. Any thread.
std::optional<AvatarValues> ClassValues(std::string_view path);

// The fabric's own events of avatars (docs/native_fabric.md, Class graphs), fired on the thread the avatar is
// spawned, ticked or removed on, each with the avatar's id first: spawned once its components are attached, tick each
// time its object ticks, after its components (with the seconds since the last), removed before its components detach. Lua gets
// the avatar itself, as for a class event.
inline constexpr std::string_view kAvatarSpawned = "avatar_spawned";
inline constexpr std::string_view kAvatarTick = "avatar_tick";
inline constexpr std::string_view kAvatarRemoved = "avatar_removed";

// The class every class is below.
inline constexpr std::string_view kObjectClass = "Object";

// The class every component type is below (docs/native_fabric.md, Component classes). Each component type the
// game declares is also a class below it, with the type's properties, and a mod's class below one of those is a
// component class: usable wherever its game type is, with its own defaults, its own properties and a class graph.
inline constexpr std::string_view kComponentClass = "Component";

// The fabric's own events of components, fired for each component of an avatar on the thread its avatar ticks on, each
// with the component's own id first (ComponentContext::id), which Lua and class graphs get as the component: attached
// once every component of its avatar is attached, tick every frame after it ticked (with the seconds since the last),
// detached before it detaches. A component class's graph runs them, Self the component.
inline constexpr std::string_view kComponentAttached = "component_attached";
inline constexpr std::string_view kComponentTick = "component_tick";
inline constexpr std::string_view kComponentDetached = "component_detached";

// What a component's functions are given: the avatar, where the component is, its values, and room for its own state.
struct ComponentContext {
  uint32_t avatar = 0;      // the avatar's id, as Lua has it
  uint32_t id = 0;          // the component's own, as its events are fired with
  std::string type;         // its type: the game's, or a component class below it
  std::string avatar_class;
  Object object;            // the game's object its avatar is (its backing's, an adopted one's), or none
  std::string patched_by;   // the kind of the patch that put it there (PatchTargetDecl::kind), empty for a class's
  std::string name;         // the component's name in its class
  Transform world;          // where it is in the world now: the avatar's place and the components above it
  // The component it hangs on: the nearest one above it that the game places itself (ComponentDecl::socket), or 0 for its
  // avatar; and where it is on that, the components between them counted in.
  uint32_t on = 0;
  Transform local;
  uint32_t above = 0;       // the component straight above it, or 0 for its avatar, and where it is on that
  Transform own;
  std::map<std::string, PropertyValue> properties;  // each of its type's properties, as the class sets it
  double seconds = 0.0;     // since the last tick; 0 when attached and detached
  bool idle = false;        // set by `tick` when it has nothing left to do: it isn't called again until its values are set
  std::any state;           // the component's own, kept from call to call for as long as the avatar is there
};

// A kind of component the game offers (docs/native_fabric.md, Components): its properties, whether it has a
// place of its own, and what it does when its avatar is spawned, every tick while it's there, and when it goes. Each
// function runs on the game's thread and may throw: a throw is logged, and a tick that throws isn't called again.
struct ComponentDecl {
  // Under a path of the game's own ("TiP/FxEmitter").
  std::string path;
  std::string help;
  // The class it belongs on: only classes below it (or it) may have it. Empty for any class. An avatar patch may put it
  // on the game's own objects whatever this says: the component checks what it's on as it attaches.
  std::string for_class;
  // Whether it has a transform, relative to the component above it or to the avatar.
  bool transform = true;
  std::vector<PropertyDecl> properties;
  std::function<void(ComponentContext& context)> attach;
  std::function<void(ComponentContext& context)> tick;
  std::function<void(ComponentContext& context)> detach;
  // Shows a value set on one avatar's component while it's there (a graph's Set node, Lua's component:set), its
  // context's properties the new ones and its state kept. Unset: the component is detached and attached again with
  // them, and the components on it with it, so any component can be changed, as one of its own does it more smoothly.
  std::function<void(ComponentContext& context)> apply;
  // Where the game puts it in the world now, for a component the game places itself rather than its avatar (a socket on
  // a bone, which moves as the model is animated): given the component's id, its place, or none for where its avatar and
  // the components above it put it (no such bone). Its own transform is then an offset from there, and the components on it
  // follow it. Asked once a tick, before its avatar's components tick, and once it has attached; on the thread avatars tick
  // on. Unset for a component its avatar places.
  std::function<std::optional<Transform>(uint32_t id)> socket;
};

// Declares one of the game's components. Before fabric::Start; false (logged) for a bad path, a taken one, or a
// property of a type that isn't there.
bool DeclareComponent(ComponentDecl decl);

// A world of the game's (docs/native_fabric.md, Map edits): a place it loads, which mods' map edits change as its level
// is made (WorldEdits): avatars spawned in it, and what a game's own kinds of edit do (a model replaced, an actor taken
// away).
struct WorldDecl {
  // Under a path of the game's own ("TiP/TitleScreen").
  std::string path;
  std::string help;
};

// Declares one of the game's worlds. Before fabric::Start; false (logged) for a bad path or a taken one.
bool DeclareWorld(WorldDecl decl);

// The world the player is in now, by its path, or empty for none of its declared worlds (between worlds, loading): what an
// avatar is spawned in when nobody says. A mod's world (docs/native_fabric.md, Worlds) may be given where the game is in
// the world it's built on. The avatars waiting in it start their scripts, so this is said once what the world's save has is
// back (RestoreWorldSave), on the thread the avatars tick on.
void SetWorld(std::string_view path);

// The game's world a world comes down to: itself for one of the game's, and for a mod's the game's world at the end of
// its bases; empty for no world the fabric knows or one not built on the game's. Any thread.
std::string GameWorldOf(std::string_view path);

// One object of a world as a map edit entry has it (docs/native_fabric.md, Worlds): its name, its kind (Spawn, with
// the class it spawns, or one of the game's kinds), its place and its values (a JSON object, as text). A template's own
// objects come to a world made from it in this shape, and a world's own objects go back to the game in it.
struct WorldObject {
  std::string name;
  std::string kind;
  std::string spawn;
  Transform transform;
  std::string values;
};

// The game's world a mod's world is made from as a level of its own (docs/native_fabric.md, Worlds): the template
// of the first world made from one in its chain, which the game loads without the template's own objects; empty for a
// world only built on bases, one of the game's, or none. Any thread.
std::string TemplateOf(std::string_view path);

// Every loaded mod's world made from a template, by its path, in load order: the worlds a game gives levels of their own.
// Any thread.
std::vector<std::string> TemplateWorlds();

// A world made from a template's own objects, in order: what a game puts in the level it loads the world as. Empty for a world not made from a template or one not loaded.
// Any thread.
std::vector<WorldObject> WorldObjects(std::string_view world);

// The kinds of a world made from a template's objects it owns: those its file lists under "owns" and those it has
// objects of. The game shows only the world's own objects of these, none for one it has none of, and its template's of
// the rest. Each with how many objects of it the world has. Any thread.
struct OwnedKind {
  std::string kind;
  size_t objects = 0;
};
std::vector<OwnedKind> WorldOwnedKinds(std::string_view world);

// A count that changes whenever what WorldObjects and WorldOwnedKinds give may have changed (the content
// loaded), for a game to work out again only then. Any thread.
uint64_t MapEditsRevision();

// The model file of a loaded mod's mesh asset ("MyMod/Town"; docs/native_fabric.md, Meshes): the binary glTF
// beside it, for the game to read. None, with `why`, for a path that isn't one. Any thread.
std::optional<std::filesystem::path> MeshModelOf(std::string_view path, std::string* why = nullptr);
// The picture file of a loaded mod's texture asset ("MyMod/Icon"): the PNG, JPEG, BMP, TGA or GIF beside it, for the game
// to decode. None, with `why`, for a path that isn't one. Any thread.
std::optional<std::filesystem::path> TexturePictureOf(std::string_view path, std::string* why = nullptr);

// The mods' part of a world's save (docs/native_fabric.md, Saved with the world): the avatars spawned to be saved
// (rex.content.spawn's `saved`), each as a record of its class, the world it's in, where it is and the values it has of
// its own. The game writes WorldSaveData into its save as it saves a world, and gives RestoreWorldSave what it read back
// before the player enters it. All on the thread the avatars tick on.
//
// Every saved avatar is either in the world or a record: the ones in a world that isn't there now (a trap area the player
// has left), and the ones whose class isn't loaded (its mod gone or turned off). Both go into every save as they are, so
// a mod turned off for a while finds its avatars again.
std::string WorldSaveData();
// Takes the records in `data`, as WorldSaveData gave it, in place of those there are; empty for a world saved without
// any (a new one, or one saved without mods). `world` is the world the save is of: a record that names none (an old
// save's) is its.
void RestoreWorldSave(std::string_view data, std::string_view world);
// Spawns the records of `world`, as the player enters it. Gives how many.
size_t SpawnSavedAvatars(std::string_view world);

// A part of a world's save the game keeps for itself beside the mods' avatars and data (docs/native_fabric.md,
// Saved with the world): what it adds to its worlds for mods that isn't an avatar, such as Trouble in Paradise's mod
// packets poured on the ground. `save` gives the part as JSON text, empty for nothing to keep; `restore` gets what the
// world loaded with, empty for none (RestoreWorldSave). Both on the thread the avatars tick on. A part
// a save holds that no declaration names is kept as it came and saved again.
struct WorldSavePartDecl {
  std::string name;
  std::function<std::string()> save;
  std::function<void(std::string_view json)> restore;
};

// Declares a part. Before fabric::Start; false (logged) for a bad name, a taken one or a missing function.
bool DeclareWorldSavePart(WorldSavePartDecl decl);
// A save's `data`, as WorldSaveData gave it or empty, with one part changed and the rest as it is: `change` gets the part's
// JSON, empty for none, and gives the new one. For a save that is kept while no mod runs, whose parts aren't restored. Data
// that can't be read is given back unchanged.
std::string WithWorldSavePart(std::string_view data, std::string_view part, const std::function<std::string(std::string_view json)>& change);

// Game asset types (docs/native_fabric.md, Game asset types): kinds of asset a game adds beside the fabric's own,
// each a set of typed fields its files hold at their top level. The fabric knows nothing of what they mean: it reads,
// checks, translates and lists them, and the game reads them back. A file of a kind nobody declared is kept and
// reported (content/asset_registry.h), so a feature may declare its kinds in its own time.
//
// A field can show only while another field holds one of some values, so one asset type can hold several shapes (a
// packet's shop level and price only while it's sold in the shop). Two fields may even share a name under conditions
// that never hold together, each typing the value its own way (a packet's look, a struct of its base's). A field
// hidden by its condition isn't loaded or checked.
struct AssetFieldDecl {
  std::string name;
  ValueType type;
  // The default, for a single value; none is the type's empty value (an enum's first value, a struct's defaults).
  PropertyValue value;
  // As messages name it; the name when empty.
  std::string label;
  std::string help;
  // Shown only while the field `when_field`, declared before it, holds one of `when_values`: an enum value's name, a
  // bool's "true" or "false", a number as text. Empty `when_field`: always shown.
  std::string when_field;
  std::vector<std::string> when_values;
};

// One asset of a game asset type, as the game reads it.
struct GameAsset {
  std::string path;  // "TiP/Sand", "MyMod/RedSand"
  std::string mod;   // the mod it's from, empty for the game's own
  // Every field shown for it, as a JSON object of the fields by name: its value, or the field's default, each fitted to
  // its type (a struct with every field, an empty asset null) and its texts translated into the language the game
  // shows. The JSON is text, so a game reads it with whatever it parses JSON with.
  std::string json;
  // Its single fields as values (an enum's by its name), the containers and structs none: for reading the simple
  // fields without parsing the JSON.
  AvatarValues values;
};

// An event a game asset's own graph starts with (AssetTypeDecl::events).
struct AssetEventDecl {
  std::string event;  // its full name ("tip.star_leaf_pressed")
  std::string title;  // its node's title on the asset's graph ("On Pressed"); the event's own when empty
};

struct AssetTypeDecl {
  // The class its assets are, under a path of the game's own ("TiP/Packet"): an asset property of it picks one.
  std::string path;
  // What its files say under "asset" ("packet"): unique, and none of the fabric's own kinds.
  std::string kind;
  // How messages name it ("Packet").
  std::string label;
  std::string help;
  std::vector<AssetFieldDecl> fields;
  // What's wrong with an asset, given as GameAsset::json has it but untranslated: each problem a line, the first the
  // reason it isn't loaded. Unset or empty for nothing wrong. Any thread.
  std::function<std::vector<std::string>(const std::string& json)> check;
  // What's doubtful about an asset that loads all the same (a palette missing a colour, another asset it names not
  // loaded), given as `check` is: each a line, reported as a warning. Unlike `check`, it may read other assets, as it runs
  // once everything has loaded. Unset or empty for nothing.
  std::function<std::vector<std::string>(const std::string& json)> warn;
  // The game's own assets of the type, read only, listed first and in this order. Each gives its path (under the game's
  // own) and its JSON; `mod` and `values` are filled in.
  std::vector<GameAsset> built_in;
  // Game events the game fires for one asset of the type, by full name ("tip.star_leaf_pressed"), each declared with
  // Namespace::Event and its Args naming the asset's path first. An asset's own script, compiled beside its
  // file (Leaf.graph.lua for Leaf.json) and run with the mod, listens for them.
  std::vector<AssetEventDecl> events;
  // Whether what its assets say can change what the game does (a price, a packet, a requirement) rather than only how it
  // looks, sounds or reads. Those that can are part of the mod set's identity (fabric/mod_set.h), which a recording and
  // an online session compare, so say false only for a kind no part of the simulation ever reads.
  bool simulation = true;
  // For a kind only some of whose assets can (a variant that is a plain recolour, and one with a requirement): whether
  // this one does, given as `check` is, once everything has loaded, so it may read other assets. Unset: `simulation`
  // says it for all of them.
  std::function<bool(const std::string& json)> affects_simulation;
};

// Declares one of the game's asset types. Before fabric::Start, after the types its fields name; false (logged)
// for a bad path, a taken path or kind, a field of a type that isn't there, a condition on a field that isn't declared
// before it.
bool DeclareAssetType(AssetTypeDecl decl);

// Every asset of a type: the game's own in their order, then the loaded mods', by mod load order, then by path. Any
// thread.
std::vector<GameAsset> GameAssets(std::string_view type);
// One asset of any game asset type, the game's or a loaded mod's; none for a path that isn't one. Any thread.
std::optional<GameAsset> FindGameAsset(std::string_view path);
// Goes up whenever a type's assets are loaded again (a mod turned on or off, a file changed), for a game keeping what
// it made of them. Any thread.
uint64_t GameAssetsRevision(std::string_view type);

// What a world's file says beside what the fabric reads of it (base, template, help, objects, owns): the fields the game has
// for one, such as its title and its weather. Each holds for the worlds built on it too, until one gives its own. Before
// fabric::Start, once.
void DeclareWorldFields(std::vector<AssetFieldDecl> fields);
std::vector<AssetFieldDecl> WorldFields();

// A loaded mod's world as the game takes it into its own levels. `built_on` is the worlds it's built on or made from, nearest
// first, down to the game's; empty for one that doesn't come down to one of them (its author has been told).
struct LoadedWorld {
  std::string mod;
  std::string path;
  std::vector<std::string> built_on;
  std::string json;  // the declared fields its file or, where that has none, the nearest world it's built on gives
};
// Every one of them, in load order. Any thread.
std::vector<LoadedWorld> LoadedWorlds();

// A kind of map edit the game offers beside the fabric's own Spawn: a model swapped, an actor removed. The game makes its
// edits as it makes the level (WorldEdits).
struct MapEditKindDecl {
  // Under a path of the game's own ("TiP/ReplaceModel").
  std::string path;
  std::string help;
  // Whether an edit of it has a place in the world (a transform).
  bool transform = false;
  std::vector<PropertyDecl> properties;
};

// Declares one of the game's kinds of map edit. Before fabric::Start, after the types its properties name; false
// (logged) for a bad path, a taken one, or a property of a type that isn't there.
bool DeclareMapEditKind(MapEditKindDecl decl);

// The fabric's own kind of map edit: an avatar of a mod's class (WorldEdit::spawn).
inline constexpr std::string_view kSpawnEdit = "Spawn";

// An edit of a world for the game to make as it makes the world's level.
struct WorldEdit {
  std::string mod;
  std::string path;  // the map edit it's in
  std::string name;  // its own name there
  std::string kind;  // kSpawnEdit, or one of the game's kinds
  Transform at;
  AvatarValues values;             // each of its kind's properties, as the edit gives it or by default
  std::vector<std::string> given;  // the names of those the edit gives
  // A Spawn's: the class it spawns an avatar of, and the values it gives that avatar (SpawnRequest::values).
  std::string spawn;
  std::string spawn_values;

  bool Gives(std::string_view property) const;
};

// The edits of a world, in the order they're made: those of the worlds it's built on before its own, every mod's
// in load order and each one's in order. What went wrong with them before is forgotten: the level is being made again.
// Any thread.
std::vector<WorldEdit> WorldEdits(std::string_view world);

// Says what went wrong making one: to its mod's author, and to whoever shows the edit (MapEditProblem). Any thread.
void WorldEditProblem(const WorldEdit& edit, const std::string& why);

}  // namespace detip::native::fabric::content
