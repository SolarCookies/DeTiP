#pragma once

// What an avatar class is made of (docs/native_fabric.md, Avatars): the backings and component types the game
// declares (fabric/content/content.h), and a class's components as its file holds them. A class file's components are a
// tree, each with a name unique along its class's ancestors, a type, a transform relative to the component above it
// (or the avatar) and values for its type's properties:
//
//   "components": [{"name": "Glow", "type": "TiP/FxEmitter", "transform": {"position": [0, 1.2, 0]},
//                   "properties": {"emitter": "pinata_misc_candleflame"}, "children": []}]
//
// Everything here may be called from any thread.

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include "fabric/content/content.h"

#include "fabric/content/values.h"

namespace detip::native::fabric::content {

// A component of a class, as the file has it.
struct Component {
  std::string name;
  std::string type;
  Transform transform;
  nlohmann::json properties = nlohmann::json::object();  // only the ones the class sets; the rest are their defaults
  std::vector<Component> children;
  // An avatar patch's: the properties something else may set for each object the patch adopts, by name (Trouble in
  // Paradise's palettes set them for the pinatas wearing them).
  std::vector<std::string> exposed;

  bool operator==(const Component&) const = default;
};

// A component type the game declared, its properties as content keeps them.
struct ComponentType {
  std::string path;
  std::string help;
  std::string for_class;  // ComponentDecl::for_class
  bool transform = true;
  std::vector<Property> properties;
  std::function<void(ComponentContext&)> attach;
  std::function<void(ComponentContext&)> tick;
  std::function<void(ComponentContext&)> detach;
  std::function<void(ComponentContext&)> apply;
  std::function<std::optional<Transform>(uint32_t id)> socket;  // ComponentDecl::socket
};

std::shared_ptr<const ComponentType> FindComponentType(std::string_view path);
std::vector<std::string> ComponentTypePaths();

std::shared_ptr<const BackingDecl> FindBacking(std::string_view path);
// The backings for a game class, in the order the game declared them.
std::vector<std::string> BackingsFor(std::string_view game_class);
std::vector<std::string> BackingPaths();

// A class file's "components". A ReadError for a component without a name or a type.
std::vector<Component> ReadComponents(const nlohmann::json& list);

// Finds a component type; its own for a check made while the classes are being loaded.
using ComponentTypeFinder = std::function<std::shared_ptr<const ComponentType>(std::string_view path)>;
// Checks a class's own components as it loads: each name valid and unique among `taken` (the names of its ancestors'
// components, which this adds to), or false with `why`. A component of a type that isn't there, with those on it, and a
// value that doesn't fit a property of its type are left out and noted. The values come back fitted.
bool CheckComponents(std::vector<Component>& components, std::vector<std::string>& taken, const ComponentTypeFinder& find, std::string* why, std::vector<std::string>& notes);

// Whether each component (its children too) may be on avatars of a class whose chain, the class first and then its
// ancestors, is `chain` (ComponentDecl::for_class); false with `why` naming the first that may not.
bool ComponentsFitClass(const std::vector<Component>& components, const std::vector<std::string>& chain, const ComponentTypeFinder& find, std::string* why);

// A component class's type (FindComponentType) from what's known of it: the declared type it's below (none for one
// straight below Component, which does nothing but run its graph) and every property it has at its values. For the
// classes' loader, which knows them under its own lock.
std::shared_ptr<const ComponentType> ComponentClassType(std::string_view path, const std::string& help, const std::vector<std::string>& ancestry, std::vector<Property> properties);

// The value of each of a component's properties, the class's or the type's default, as the type's functions see them.
AvatarValues ComponentValues(const ComponentType& type, const Component& component);

// A transform as files keep it: an object of "position", "rotation" and "scale", each three numbers and each left out
// when it's the default. A ReadError for one that isn't that.
Transform ReadTransform(const nlohmann::json& transform);
nlohmann::ordered_json WriteTransform(const Transform& transform);

// Compose undone: where something at `world` is relative to what it's on, at `parent`.
Transform Relative(const Transform& parent, const Transform& world);

// MatrixOf and TransformOf, a transform as a matrix and back, are in fabric/content/content.h for the game too.

}  // namespace detip::native::fabric::content
