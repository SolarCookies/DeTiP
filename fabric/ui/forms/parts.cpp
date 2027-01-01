#include "fabric/ui/forms/parts.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <optional>
#include <set>

#include "fabric/content/assets.h"
#include "fabric/content/components.h"
#include "fabric/content/map_edits.h"
#include "fabric/json_read.h"
#include "fabric/names.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kDragSpeed = 0.05f;

// The row of an entry of a list, which opens to what it holds: its name, and `kind` beside it.
bool BeginNamed(FieldContext& context, const Row& row, const Json& entry, const std::string& kind, RowEdit& edit) {
  Row named = row;
  const std::string name = TextMember(entry, "name");
  named.label = name.empty() ? std::string_view("(no name)") : std::string_view(name);
  return BeginGroup(context, named, kind, &edit.action, false);
}

bool NameRow(Json& entry) {
  std::string name = TextMember(entry, "name");
  std::string why;
  FieldRow("Name");
  const bool changed = InputString("##name", name);
  if (changed) entry["name"] = name;
  if (!ValidName(name, &why)) ColourText(look::kError, why);
  return changed;
}

Json NewNamed(const Json& list, const char* base) {
  const auto taken = [&list](const std::string& name) { return std::any_of(list.begin(), list.end(), [&name](const Json& entry) { return Same(TextMember(entry, "name"), name); }); };
  return Json{{"name", FreeName(base, taken)}};
}

RowEdit EditDeclaration(FieldContext& context, const Row& row, Json& entry) {
  RowEdit edit;
  std::optional<content::Property> read;
  std::string why;
  try {
    read = content::ReadDeclared(Plain(entry));
  } catch (const ReadError& error) {
    why = error.what();
  }
  if (!BeginNamed(context, row, entry, read ? content::Describe(read->type) : why, edit)) return edit;
  edit.changed = NameRow(entry);
  content::ValueType type = read ? read->type : content::ValueType{};
  if (EditTypeRows(context, type)) {
    // The type's keys anew in their place, and a default of the old type gone.
    for (const char* key : {"of", "asset_class", "container", "key", "key_of", "default"}) entry.erase(key);
    content::WriteType(type, entry);
    edit.changed = true;
  } else if (read) {
    Json* held = FindMember(entry, "default");
    const bool set = held && !held->is_null();
    Json standing = set ? *held : context.workspace.DefaultOf({.type = read->type});
    const RowEdit value = EditRow(context, {.label = "Default", .set = set}, read->type, standing);
    if (value.action == RowAction::kReset) entry.erase("default");
    else if (value.changed) entry["default"] = std::move(standing);
    edit.changed |= value.changed || value.action == RowAction::kReset;
  }
  edit.changed |= HelpRow(entry);
  EndGroup(context);
  return edit;
}

RowEdit EditComponent(FieldContext& context, const Row& row, Json& entry, bool exposable);

// The names of the properties something else may set, as a tick beside each.
bool EditExposed(FieldContext& context, Json& entry, const std::vector<content::Property>& properties) {
  if (properties.empty() || !BeginGroup(context, {.label = "Exposed", .help = "The properties that what the patch is put on may set for itself: a palette's colour for a flame"}, {}, nullptr, false)) return false;
  const bool changed = EditUnder(entry, "exposed", Json::array(), [&](Json& names) {
    bool ticked = false;
    for (const content::Property& property : properties) {
      const auto held = std::find_if(names.begin(), names.end(), [&property](const Json& name) { return name.is_string() && Same(name.get_ref<const std::string&>(), property.name); });
      bool on = held != names.end();
      FieldRow(Readable(property.name), property.help);
      if (!ImGui::Checkbox(("##" + property.name).c_str(), &on)) continue;
      if (on) names.push_back(property.name);
      else names.erase(held);
      ticked = true;
    }
    return ticked;
  });
  EndGroup(context);
  return changed;
}

RowEdit EditComponent(FieldContext& context, const Row& row, Json& entry, bool exposable) {
  RowEdit edit;
  const std::string type = TextMember(entry, "type");
  if (!BeginNamed(context, row, entry, type, edit)) return edit;
  edit.changed = NameRow(entry);
  const std::optional<ComponentShape> shape = context.workspace.FindComponent(type);
  edit.changed |= PickRow(entry, "type", "Type", shape ? shape->help : "What kind of component it is", [&] { return AsChoices(context.workspace.Components(context.mod)); }, {.wrong = !shape});
  if (!shape || shape->transform) edit.changed |= EditTransform(context, entry);
  if (shape && (!shape->properties.empty() || entry.contains("properties")) && BeginGroup(context, {.label = "Properties"}, {})) {
    edit.changed |= EditUnder(entry, "properties", Json::object(), [&](Json& values) { return EditMembers(context, values, shape->properties); });
    EndGroup(context);
  }
  if (exposable && shape) edit.changed |= EditExposed(context, entry, shape->properties);
  if (BeginGroup(context, {.label = "On it", .help = "Components placed relative to this one"}, Summary(entry.value("children", Json::array())))) {
    edit.changed |= EditUnder(entry, "children", Json::array(), [&](Json& children) { return EditComponents(context, children, exposable); });
    EndGroup(context);
  }
  EndGroup(context);
  return edit;
}

RowEdit EditEntry(FieldContext& context, const Row& row, Json& entry) {
  RowEdit edit;
  Workspace& workspace = context.workspace;
  const std::string written = TextMember(entry, "kind");
  const std::string kind = written.empty() ? std::string(content::kSpawnEdit) : written;
  const bool spawn = kind == content::kSpawnEdit;
  if (!BeginNamed(context, row, entry, spawn ? TextMember(entry, "class") : kind, edit)) return edit;
  edit.changed = NameRow(entry);
  const auto known = spawn ? nullptr : content::FindMapEditKind(kind);
  std::string picked = kind;
  FieldRow("Kind", spawn ? "Places an avatar of one of the mods' classes" : known ? known->help : "", true);
  const auto kinds = [] {
    std::vector<std::string> paths = content::MapEditKindPaths();
    paths.insert(paths.begin(), std::string(content::kSpawnEdit));
    return AsChoices(std::move(paths));
  };
  if (Picker("##kind", kind, picked, kinds, {.wrong = !spawn && !known})) {
    entry["kind"] = picked;
    edit.changed = true;
  }
  std::vector<content::Property> properties;
  if (spawn) {
    std::string path = TextMember(entry, "class");
    FieldRow("Class", "What is spawned");
    if (EditAsset(context, "##class", path, content::kObjectClass)) {
      SetTextMember(entry, "class", path);
      edit.changed = true;
    }
    properties = workspace.PropertiesOf(path);
    // The picture an asset list shows for the class, which no one avatar has.
    std::erase_if(properties, [](const content::Property& property) { return property.declared_by == content::kObjectClass; });
  } else if (known) {
    properties = known->properties;
  }
  if (spawn || !known || known->transform) edit.changed |= EditTransform(context, entry);
  if ((!properties.empty() || entry.contains("values")) && BeginGroup(context, {.label = "Values"}, {})) {
    edit.changed |= EditUnder(entry, "values", Json::object(), [&](Json& values) { return EditMembers(context, values, properties); });
    EndGroup(context);
  }
  EndGroup(context);
  return edit;
}

RowEdit EditPicked(FieldContext& context, const Row& row, Json& name, const ChoiceSource& choices) {
  return EditField(context, row, [&] {
    std::string text = name.is_string() ? name.get<std::string>() : std::string();
    if (!Picker("##name", text.empty() ? "Pick one" : text, text, choices, {.free = true})) return false;
    name = text;
    return true;
  });
}

}  // namespace

bool TextRow(Json& object, const char* key, std::string_view label, std::string_view help) {
  std::string text = TextMember(object, key);
  FieldRow(label, help);
  if (!InputText(key, text)) return false;
  SetTextMember(object, key, text);
  return true;
}

bool HelpRow(Json& object) { return TextRow(object, "help", "Help", "What it is, for whoever picks it in an editor"); }

bool PickRow(Json& object, const char* key, std::string_view label, std::string_view help, const ChoiceSource& choices, const PickerOptions& options) {
  std::string picked = TextMember(object, key);
  FieldRow(label, help);
  if (!Picker(key, picked.empty() ? (options.none ? options.none : "Pick one") : picked, picked, choices, options)) return false;
  SetTextMember(object, key, picked);
  return true;
}

bool EditUnder(Json& object, const char* key, const Json& empty, const std::function<bool(Json& held)>& edit) {
  Json* held = FindMember(object, key);
  if (held && held->type() != empty.type()) {
    FieldRow(Readable(key));
    ColourText(look::kError, "The file has something else here: " + Summary(*held));
    if (!ImGui::SmallButton("Replace it")) return false;
    *held = empty;
    return true;
  }
  if (held) return edit(*held);
  Json fresh = empty;
  if (!edit(fresh)) return false;
  if (!fresh.empty()) object[key] = std::move(fresh);
  return true;
}

bool EditDeclarations(FieldContext& context, Json& list, const std::string& noun) {
  const auto make = [&list] {
    Json entry = NewNamed(list, "new_value");
    entry["type"] = "float";
    return entry;
  };
  return EditElements(context, list, "Add a " + noun, [&](const Row& row, Json& entry, size_t) { return EditDeclaration(context, row, entry); }, make);
}

bool EditComponents(FieldContext& context, Json& list, bool exposable) {
  const auto make = [&] {
    Json entry = NewNamed(list, "NewComponent");
    const std::vector<std::string> types = context.workspace.Components(context.mod);
    entry["type"] = types.empty() ? std::string() : types.front();
    return entry;
  };
  return EditElements(context, list, "Add a component", [&](const Row& row, Json& entry, size_t) { return EditComponent(context, row, entry, exposable); }, make);
}

bool EditEntries(FieldContext& context, Json& list) {
  const auto make = [&list] {
    Json entry = NewNamed(list, "NewEdit");
    entry["kind"] = content::kSpawnEdit;
    return entry;
  };
  return EditElements(context, list, "Add an entry", [&](const Row& row, Json& entry, size_t) { return EditEntry(context, row, entry); }, make);
}

bool EditNames(FieldContext& context, Json& list, std::string_view add, const ChoiceSource& choices) {
  return EditElements(context, list, add, [&](const Row& row, Json& name, size_t) { return EditPicked(context, row, name, choices); }, [] { return Json(""); });
}

bool EditTransform(FieldContext& context, Json& object) {
  static constexpr struct {
    const char* key;
    const char* label;
    const char* help;
  } kParts[] = {{"position", "Position", "In the game's units, y up"}, {"rotation", "Rotation", "Pitch, yaw and roll, in degrees"}, {"scale", "Scale", ""}};
  if (!BeginGroup(context, {.label = "Place"}, {}, nullptr, true)) return false;
  const bool changed = EditUnder(object, "transform", Json::object(), [&](Json& transform) {
    bool moved = false;
    for (const auto& part : kParts) {
      const double none = std::string_view(part.key) == "scale" ? 1.0 : 0.0;
      std::array<double, 3> triple{none, none, none};
      Json* held = FindMember(transform, part.key);
      if (held && held->is_array() && held->size() == 3 && std::all_of(held->begin(), held->end(), [](const Json& number) { return number.is_number(); })) triple = held->get<std::array<double, 3>>();
      FieldRow(part.label, part.help);
      if (!ImGui::DragScalarN(part.key, ImGuiDataType_Double, triple.data(), 3, kDragSpeed, nullptr, nullptr, "%.6g", ImGuiSliderFlags_NoRoundToFormat)) continue;
      transform[part.key] = triple;
      moved = true;
    }
    return moved;
  });
  EndGroup(context);
  return changed;
}

void CheckNames(const Json& json, const char* key, const std::string& noun, std::vector<std::string>& problems) {
  const Json* list = FindMember(json, key);
  if (!list || !list->is_array()) return;
  std::set<std::string> taken;
  for (const Json& entry : *list) {
    const std::string name = TextMember(entry, "name");
    std::string why;
    if (!ValidName(name, &why)) problems.push_back("The " + noun + " \"" + name + "\": " + why);
    else if (!taken.insert(Lower(name)).second) problems.push_back("Two of them are named " + name);
  }
}

void CheckReads(const Json& json, const std::function<void(const nlohmann::json& json)>& read, std::vector<std::string>& problems) {
  try {
    read(Plain(json));
  } catch (const std::exception& error) {
    problems.push_back(error.what());
  }
}

void CheckPaths(FieldContext& context, const content::Property& property, const Json& value, std::vector<std::string>& problems) {
  nlohmann::json plain = Plain(value);
  content::WalkValues(context.workspace.types(), property.type, plain, [&](const content::ValueType& type, nlohmann::json& held) {
    if (type.type != content::PropertyType::kAsset || !held.is_string() || held.get_ref<const std::string&>().empty()) return;
    const std::string& path = held.get_ref<const std::string&>();
    if (!context.workspace.Exists(path)) problems.push_back(Readable(property.name) + ": nothing is at " + path);
    else if (!context.workspace.MayUse(context.mod, path)) problems.push_back(Readable(property.name) + ": the mod doesn't depend on " + std::string(ModOf(path)) + ", so it can't use " + path);
  });
}

}  // namespace detip::native::fabric::ui
