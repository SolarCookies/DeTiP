#include "fabric/content/components.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <numbers>

#include "fabric/json_read.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "fabric/content/classes.h"
#include "fabric/content/types.h"

namespace detip::native::fabric::content {
namespace {

struct Registry {
  std::mutex mutex;
  std::vector<std::shared_ptr<const ComponentType>> components;
  std::vector<std::shared_ptr<const BackingDecl>> backings;
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

// A position, rotation or scale in a file: three numbers, or `fallback` when it isn't there.
std::array<double, 3> ReadTriple(const nlohmann::json& transform, const char* key, const std::array<double, 3>& fallback) {
  const auto found = transform.find(key);
  if (found == transform.end()) return fallback;
  if (!found->is_array() || found->size() != 3 || !std::all_of(found->begin(), found->end(), [](const nlohmann::json& n) { return n.is_number(); })) throw ReadError(std::string("a transform's ") + key + " is three numbers");
  return {(*found)[0].get<double>(), (*found)[1].get<double>(), (*found)[2].get<double>()};
}

Component ReadComponent(const nlohmann::json& entry) {
  if (!entry.is_object()) throw ReadError("a component is an object, not " + entry.dump());
  Component component;
  component.name = Text(entry, "name");
  component.type = Text(entry, "type");
  if (component.name.empty() || component.type.empty()) throw ReadError("a component has a name and a type");
  component.transform = ReadTransform(Fields(entry, "transform"));
  component.properties = Fields(entry, "properties");
  component.children = ReadComponents(List(entry, "children"));
  for (const nlohmann::json& name : List(entry, "exposed")) {
    if (name.is_string()) component.exposed.push_back(name.get<std::string>());
  }
  return component;
}

// The values a component's file sets, each fitted to its property; what fits none is left out and noted.
nlohmann::json FitProperties(const Component& component, const ComponentType& type, std::vector<std::string>& notes) {
  nlohmann::json fitted = nlohmann::json::object();
  for (const auto& [name, value] : component.properties.items()) {
    const std::string at = "component " + component.name + ", " + name + ": ";
    const auto property = std::find_if(type.properties.begin(), type.properties.end(), [&name](const Property& known) { return Same(known.name, name); });
    if (property == type.properties.end()) {
      notes.push_back(at + "a " + type.path + " has no such property, so it's left out");
      continue;
    }
    std::string why;
    nlohmann::json held;
    if (FitValue(LoadedTypes(), property->type, value, &held, &why, &notes)) fitted[property->name] = std::move(held);
    else notes.push_back(at + why + ", so it's left at its default");
  }
  return fitted;
}

// The rotation of pitch, yaw and roll in degrees, yaw first: rows of a 3 by 3 matrix.
using Matrix = std::array<std::array<double, 3>, 3>;

Matrix RotationOf(const std::array<double, 3>& degrees) {
  constexpr double kRadians = std::numbers::pi / 180.0;
  const double cp = std::cos(degrees[0] * kRadians), sp = std::sin(degrees[0] * kRadians);
  const double cy = std::cos(degrees[1] * kRadians), sy = std::sin(degrees[1] * kRadians);
  const double cr = std::cos(degrees[2] * kRadians), sr = std::sin(degrees[2] * kRadians);
  // Yaw about y, then pitch about x, then roll about z.
  const Matrix yaw{{{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}}};
  const Matrix pitch{{{1, 0, 0}, {0, cp, -sp}, {0, sp, cp}}};
  const Matrix roll{{{cr, -sr, 0}, {sr, cr, 0}, {0, 0, 1}}};
  const auto multiply = [](const Matrix& a, const Matrix& b) {
    Matrix out{};
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c) out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
    }
    return out;
  };
  return multiply(multiply(yaw, pitch), roll);
}

std::array<double, 3> DegreesOf(const Matrix& m) {
  constexpr double kDegrees = 180.0 / std::numbers::pi;
  const double pitch = std::asin(std::clamp(-m[1][2], -1.0, 1.0));
  return {pitch * kDegrees, std::atan2(m[0][2], m[2][2]) * kDegrees, std::atan2(m[1][0], m[1][1]) * kDegrees};
}

}  // namespace

bool DeclareComponent(ComponentDecl decl) {
  std::string why;
  if (!ValidPath(decl.path, &why)) {
    GameError("the game's component {}: {}", decl.path, why);
    return false;
  }
  // Each type is also a class below Component with its properties, so mods' component classes can be below it.
  ClassDecl as_class{.path = decl.path, .parent = std::string(kComponentClass), .help = decl.help, .properties = decl.properties};
  auto type = std::make_shared<ComponentType>(ComponentType{.path = std::move(decl.path), .help = std::move(decl.help), .for_class = std::move(decl.for_class), .transform = decl.transform, .attach = std::move(decl.attach), .tick = std::move(decl.tick), .detach = std::move(decl.detach), .apply = std::move(decl.apply), .socket = std::move(decl.socket)});
  for (PropertyDecl& property : decl.properties) type->properties.push_back({.name = std::move(property.name), .type = std::move(property.type), .value = ToJson(property.value), .help = std::move(property.help)});
  const auto anything = [](std::string_view, std::string*) { return true; };
  if (!CheckDeclared(type->properties, LoadedTypes(), anything, &why)) {
    GameError("the game's component {}: {}", type->path, why);
    return false;
  }
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    if (std::any_of(registry.components.begin(), registry.components.end(), [&type](const auto& known) { return Same(known->path, type->path); })) {
      GameError("the game's component {} is declared twice", type->path);
      return false;
    }
    registry.components.push_back(std::move(type));
  }
  return DeclareClass(std::move(as_class));
}

bool DeclareBacking(BackingDecl decl) {
  std::string why;
  if (!ValidPath(decl.path, &why)) {
    GameError("the game's backing {}: {}", decl.path, why);
    return false;
  }
  const std::optional<Class> for_class = FindClass(decl.for_class);
  if (!for_class || !for_class->mod.empty()) {
    GameError("the game's backing {} is for {}, which isn't one of the game's classes", decl.path, decl.for_class);
    return false;
  }
  if (!decl.make || !decl.move || !decl.remove) {
    GameError("the game's backing {} lacks one of make, move and remove", decl.path);
    return false;
  }
  decl.for_class = for_class->path;
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  if (std::any_of(registry.backings.begin(), registry.backings.end(), [&decl](const auto& known) { return Same(known->path, decl.path); })) {
    GameError("the game's backing {} is declared twice", decl.path);
    return false;
  }
  registry.backings.push_back(std::make_shared<const BackingDecl>(std::move(decl)));
  return true;
}

namespace {

std::shared_ptr<const ComponentType> FindDeclared(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.components.begin(), registry.components.end(), [path](const auto& known) { return Same(known->path, path); });
  return found != registry.components.end() ? *found : nullptr;
}

}  // namespace

bool ComponentsFitClass(const std::vector<Component>& components, const std::vector<std::string>& chain, const ComponentTypeFinder& find, std::string* why) {
  for (const Component& component : components) {
    const std::shared_ptr<const ComponentType> type = find(component.type);
    if (type && !type->for_class.empty() && std::none_of(chain.begin(), chain.end(), [&type](const std::string& at) { return Same(at, type->for_class); })) {
      if (why) *why = "component " + component.name + " (" + component.type + ") belongs on classes below " + type->for_class;
      return false;
    }
    if (!ComponentsFitClass(component.children, chain, find, why)) return false;
  }
  return true;
}

std::shared_ptr<const ComponentType> ComponentClassType(std::string_view path, const std::string& help, const std::vector<std::string>& ancestry, std::vector<Property> properties) {
  // What its nearest game type does, with every property the class has, at the class's values. One straight below
  // Component does nothing of its own: its graph is all it does.
  std::shared_ptr<ComponentType> type;
  for (const std::string& ancestor : ancestry) {
    if (const std::shared_ptr<const ComponentType> base = FindDeclared(ancestor)) {
      type = std::make_shared<ComponentType>(*base);
      break;
    }
  }
  if (!type) type = std::make_shared<ComponentType>();
  type->path = std::string(path);
  if (!help.empty()) type->help = help;
  // Object's own (its thumbnail) are the class asset's, not each component's.
  std::erase_if(properties, [](const Property& property) { return property.declared_by == kObjectClass; });
  type->properties = std::move(properties);
  return type;
}

std::shared_ptr<const ComponentType> FindComponentType(std::string_view path) {
  if (std::shared_ptr<const ComponentType> declared = FindDeclared(path)) return declared;
  const std::optional<Class> found = IsComponentClass(path) ? FindClass(path) : std::nullopt;
  if (!found || found->mod.empty()) return nullptr;
  return ComponentClassType(found->path, found->help, AncestryOf(found->path), Properties(found->path));
}

std::vector<std::string> ComponentTypePaths() {
  std::vector<std::string> paths;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    for (const auto& known : registry.components) paths.push_back(known->path);
  }
  for (const std::string& path : ClassPaths()) {
    const std::optional<Class> found = FindClass(path);
    if (found && !found->mod.empty() && IsComponentClass(path)) paths.push_back(path);
  }
  return paths;
}

std::shared_ptr<const BackingDecl> FindBacking(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.backings.begin(), registry.backings.end(), [path](const auto& known) { return Same(known->path, path); });
  return found != registry.backings.end() ? *found : nullptr;
}

std::vector<std::string> BackingsFor(std::string_view game_class) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<std::string> paths;
  for (const auto& known : registry.backings) {
    if (Same(known->for_class, game_class)) paths.push_back(known->path);
  }
  return paths;
}

std::vector<std::string> BackingPaths() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<std::string> paths;
  for (const auto& known : registry.backings) paths.push_back(known->path);
  return paths;
}

std::vector<Component> ReadComponents(const nlohmann::json& list) {
  if (!list.is_array()) throw ReadError("\"components\" is a list");
  std::vector<Component> components;
  for (const nlohmann::json& entry : list) components.push_back(ReadComponent(entry));
  return components;
}

Transform ReadTransform(const nlohmann::json& transform) {
  if (!transform.is_object()) throw ReadError("a transform is an object");
  const Transform none;
  return {.position = ReadTriple(transform, "position", none.position), .rotation = ReadTriple(transform, "rotation", none.rotation), .scale = ReadTriple(transform, "scale", none.scale)};
}

nlohmann::ordered_json WriteTransform(const Transform& transform) {
  // Only what differs from where it would be without one.
  nlohmann::ordered_json written = nlohmann::ordered_json::object();
  const Transform none;
  if (transform.position != none.position) written["position"] = transform.position;
  if (transform.rotation != none.rotation) written["rotation"] = transform.rotation;
  if (transform.scale != none.scale) written["scale"] = transform.scale;
  return written;
}

bool CheckComponents(std::vector<Component>& components, std::vector<std::string>& taken, const ComponentTypeFinder& find, std::string* why, std::vector<std::string>& notes) {
  std::vector<Component> checked;
  for (Component& component : components) {
    std::string reason;
    if (!ValidName(component.name, &reason)) {
      if (why) *why = "component " + component.name + ": " + reason;
      return false;
    }
    if (std::any_of(taken.begin(), taken.end(), [&component](const std::string& name) { return Same(name, component.name); })) {
      if (why) *why = "two components are named " + component.name;
      return false;
    }
    taken.push_back(component.name);
    const std::shared_ptr<const ComponentType> type = find(component.type);
    if (!type) {
      notes.push_back("component " + component.name + " is a " + component.type + ", which is no component type or component class, so it's left out");
      continue;
    }
    component.type = type->path;
    component.properties = FitProperties(component, *type, notes);
    if (!type->transform && component.transform != Transform{}) {
      notes.push_back("component " + component.name + " is a " + type->path + ", which has no transform, so its own is left out");
      component.transform = {};
    }
    if (!CheckComponents(component.children, taken, find, why, notes)) return false;
    checked.push_back(std::move(component));
  }
  components = std::move(checked);
  return true;
}

AvatarValues ComponentValues(const ComponentType& type, const Component& component) {
  AvatarValues values;
  for (const Property& property : type.properties) {
    const auto set = component.properties.find(property.name);
    PutValue(values, property.name, property.type, set != component.properties.end() ? *set : property.value);
  }
  return values;
}

Transform Compose(const Transform& parent, const Transform& local) {
  const Matrix rotation = RotationOf(parent.rotation);
  Transform world;
  for (int r = 0; r < 3; ++r) {
    double offset = 0.0;
    for (int c = 0; c < 3; ++c) offset += rotation[r][c] * local.position[c] * parent.scale[c];
    world.position[r] = parent.position[r] + offset;
    world.scale[r] = parent.scale[r] * local.scale[r];
  }
  const Matrix local_rotation = RotationOf(local.rotation);
  Matrix combined{};
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) combined[r][c] = rotation[r][0] * local_rotation[0][c] + rotation[r][1] * local_rotation[1][c] + rotation[r][2] * local_rotation[2][c];
  }
  world.rotation = DegreesOf(combined);
  return world;
}

Transform Relative(const Transform& parent, const Transform& world) {
  const Matrix rotation = RotationOf(parent.rotation);
  Transform local;
  for (int c = 0; c < 3; ++c) {
    // The offset turned back into the parent's axes, then unscaled: Compose's position read backwards.
    double along = 0.0;
    for (int r = 0; r < 3; ++r) along += rotation[r][c] * (world.position[r] - parent.position[r]);
    local.position[c] = parent.scale[c] != 0.0 ? along / parent.scale[c] : 0.0;
    local.scale[c] = parent.scale[c] != 0.0 ? world.scale[c] / parent.scale[c] : world.scale[c];
  }
  const Matrix world_rotation = RotationOf(world.rotation);
  Matrix relative{};
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) relative[r][c] = rotation[0][r] * world_rotation[0][c] + rotation[1][r] * world_rotation[1][c] + rotation[2][r] * world_rotation[2][c];
  }
  local.rotation = DegreesOf(relative);
  return local;
}

std::array<float, 16> MatrixOf(const Transform& transform) {
  const Matrix rotation = RotationOf(transform.rotation);
  std::array<float, 16> matrix{};
  for (int axis = 0; axis < 3; ++axis) {
    for (int r = 0; r < 3; ++r) matrix[axis * 4 + r] = static_cast<float>(rotation[r][axis] * transform.scale[axis]);
    matrix[12 + axis] = static_cast<float>(transform.position[axis]);
  }
  matrix[15] = 1.0f;
  return matrix;
}

Transform TransformOf(const std::array<float, 16>& matrix) {
  Transform transform;
  Matrix rotation{};
  for (int axis = 0; axis < 3; ++axis) {
    const double x = matrix[axis * 4], y = matrix[axis * 4 + 1], z = matrix[axis * 4 + 2];
    const double length = std::sqrt(x * x + y * y + z * z);
    transform.scale[axis] = length;
    for (int r = 0; r < 3; ++r) rotation[r][axis] = length > 0.0 ? matrix[axis * 4 + r] / length : (r == axis ? 1.0 : 0.0);
    transform.position[axis] = matrix[12 + axis];
  }
  transform.rotation = DegreesOf(rotation);
  return transform;
}

}  // namespace detip::native::fabric::content
