#include "fabric/ui/pieces.h"

#include <algorithm>
#include <utility>

#include "fabric/content/classes.h"
#include "fabric/content/components.h"
#include "fabric/content/content.h"
#include "fabric/names.h"

namespace detip::native::fabric::ui {
namespace {

// Properties as an object of their values, with those `set` gives in place of theirs.
Json ValuesOf(const Workspace& workspace, const std::vector<content::Property>& properties, const Json* set) {
  Json values = Json::object();
  for (const content::Property& property : properties) {
    const Json* given = set ? FindMember(*set, property.name) : nullptr;
    values[property.name] = given ? *given : workspace.DefaultOf(property);
  }
  return values;
}

content::Transform TransformIn(const Json& component) {
  const Json* transform = FindMember(component, "transform");
  if (!transform) return {};
  try {
    return content::ReadTransform(Plain(*transform));
  } catch (const ReadError&) {
    return {};  // the form says what is wrong with it
  }
}

void Hang(const Workspace& workspace, const Library& library, const Json* components, std::string_view from, int on, int depth, Hung& to) {
  if (!components || !components->is_array()) return;
  for (const Json& component : *components) {
    if (!component.is_object()) continue;
    const std::string type = TextMember(component, "type");
    const std::optional<ComponentShape> shape = workspace.FindComponent(type);
    StagePiece piece;
    if (shape) piece = library.PieceOf(workspace.GameClassOf(type), ValuesOf(workspace, shape->properties, FindMember(component, "properties")));
    else piece.note = type.empty() ? "It has no type." : "There is no component type " + type + ".";
    piece.name = TextMember(component, "name");
    piece.on = on;
    piece.at = TransformIn(component);
    to.of.push_back({.name = piece.name, .type = type, .from = std::string(from), .depth = depth});
    to.pieces.push_back(std::move(piece));
    Hang(workspace, library, FindMember(component, "children"), from, static_cast<int>(to.pieces.size()) - 1, depth + 1, to);
  }
}

}  // namespace

void HangComponents(const Workspace& workspace, const Library& library, std::string_view from, const Json& json, Hung& to) {
  std::vector<std::shared_ptr<const AssetEntry>> above;
  for (auto parent = workspace.Find(TextMember(json, "parent")); parent && parent->json && !Same(parent->path, from); parent = workspace.Find(TextMember(*parent->json, "parent"))) {
    if (std::ranges::find(above, parent) != above.end()) break;
    above.push_back(parent);
  }
  for (auto parent = above.rbegin(); parent != above.rend(); ++parent) Hang(workspace, library, FindMember(*(*parent)->json, "components"), (*parent)->path, -1, 0, to);
  Hang(workspace, library, FindMember(json, "components"), from, -1, 0, to);
}

std::string WhyNotPutOn(std::string_view target) { return content::PatchTargetKeys(target).empty() ? "The game doesn't put patches on its own things yet, so this is seen here alone." : ""; }

AssetBody BodyOf(const Workspace& workspace, const Library& library, const AssetEntry& asset, const Json& json) {
  if (asset.built_in != content::AssetKind::kClass) return library.BodyOfAsset(asset.path, asset.type, json);
  const std::string parent = TextMember(json, "parent");
  return library.BodyOfAsset(asset.path, workspace.GameClassOf(parent), ValuesOf(workspace, workspace.PropertiesOf(parent), FindMember(json, "defaults")));
}

}  // namespace detip::native::fabric::ui
