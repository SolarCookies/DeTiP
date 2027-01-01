// The forms of the assets that say what something is: a class, an enum, a struct and a data table.

#include <algorithm>
#include <string>
#include <vector>

#include "fabric/content/assets.h"
#include "fabric/content/classes.h"
#include "fabric/names.h"
#include "fabric/ui/forms/forms.h"
#include "fabric/ui/forms/parts.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

class ClassForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry& asset, Json& json) override {
    Workspace& workspace = context.workspace;
    if (!BeginFields("class")) return false;
    const std::string parent = ParentOf(json);
    bool changed = PickRow(json, "parent", "Parent", "The class it comes from: it has everything that one has, and is used wherever that one is", [&] {
      std::vector<std::string> classes = workspace.Classes(context.mod);
      std::erase_if(classes, [&](const std::string& path) { return workspace.IsA(path, asset.path); });
      return AsChoices(std::move(classes));
    }, {.wrong = !workspace.Exists(parent)});
    changed |= HelpRow(json);
    const std::vector<std::string> backings = Backings(workspace, parent);
    if (!backings.empty()) changed |= PickRow(json, "backing", "Made as", "What the game makes in the world for one of it", [&backings] { return AsChoices(backings); }, {.none = "As its parent is"});
    const std::vector<content::Property> inherited = workspace.PropertiesOf(parent);
    if (!inherited.empty() && BeginGroup(context, {.label = "Values it inherits", .help = "What the classes above it gave a value to. Blue is what this class changes"}, {})) {
      changed |= EditUnder(json, "defaults", Json::object(), [&](Json& values) { return EditMembers(context, values, inherited); });
      EndGroup(context);
    }
    if (BeginGroup(context, {.label = "Properties", .help = "What each one of the class has a value of its own for"}, Summary(json.value("properties", Json::array())))) {
      changed |= EditUnder(json, "properties", Json::array(), [&](Json& list) { return EditDeclarations(context, list, "property"); });
      EndGroup(context);
    }
    if ((!backings.empty() || json.contains("components")) && BeginGroup(context, {.label = "Components", .help = "What is on it in the world: a light, an effect, a model"}, Summary(json.value("components", Json::array())))) {
      changed |= EditUnder(json, "components", Json::array(), [&](Json& list) { return EditComponents(context, list, false); });
      EndGroup(context);
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext& context, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadClassAsset, problems);
    if (const std::string parent = ParentOf(json); !context.workspace.Exists(parent)) problems.push_back("There is no class " + parent + " for it to come from");
    CheckNames(json, "properties", "property", problems);
    CheckNames(json, "components", "component", problems);
    if (const Json* values = FindMember(json, "defaults"); values && values->is_object()) {
      for (const content::Property& property : context.workspace.PropertiesOf(ParentOf(json))) {
        if (const Json* value = FindMember(*values, property.name)) CheckPaths(context, property, *value, problems);
      }
    }
    return problems;
  }

 private:
  static std::string ParentOf(const Json& json) {
    const std::string parent = TextMember(json, "parent");
    return parent.empty() ? std::string(content::kObjectClass) : parent;
  }

  // What the game can make one of the class as, from the nearest class above it that it makes anything for.
  static std::vector<std::string> Backings(const Workspace& workspace, const std::string& parent) {
    std::string at = parent;
    for (auto asset = workspace.Find(at); asset && asset->json; asset = workspace.Find(at)) {
      const std::string above = ParentOf(*asset->json);
      if (Same(above, at)) break;
      at = above;
    }
    for (const std::string& path : content::AncestryOf(at)) {
      if (std::vector<std::string> backings = content::BackingsFor(path); !backings.empty()) return backings;
    }
    return {};
  }
};

class EnumForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("enum")) return false;
    bool changed = HelpRow(json);
    if (BeginGroup(context, {.label = "Values", .help = "What a value of it can be, the first being the one it starts as"}, Summary(json.value("values", Json::array())))) {
      changed |= EditUnder(json, "values", Json::array(), [&](Json& list) { return EditElements(context, list, "Add a value", [&](const Row& row, Json& value, size_t) { return EditValue(context, row, value); }, [&list] { return NewValue(list); }); });
      EndGroup(context);
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadEnumAsset, problems);
    CheckNames(json, "values", "value", problems);
    if (json.value("values", Json::array()).empty()) problems.push_back("An enum needs a value");
    return problems;
  }

 private:
  static Json NewValue(const Json& list) {
    const auto taken = [&list](const std::string& name) { return std::any_of(list.begin(), list.end(), [&name](const Json& value) { return Same(TextMember(value, "name"), name); }); };
    return Json{{"name", FreeName("Value", taken)}};
  }

  static RowEdit EditValue(FieldContext& context, const Row& row, Json& value) {
    RowEdit edit;
    const std::string name = TextMember(value, "name");
    Row shown = row;
    shown.label = name;
    if (!BeginGroup(context, shown, TextMember(value, "display"), &edit.action, false)) return edit;
    edit.changed = TextRow(value, "name", "Name", "As values and scripts name it");
    edit.changed |= TextRow(value, "display", "Shown as", "As the player reads it, the name when empty");
    edit.changed |= HelpRow(value);
    EndGroup(context);
    return edit;
  }
};

class StructForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("struct")) return false;
    bool changed = HelpRow(json);
    if (BeginGroup(context, {.label = "Fields"}, Summary(json.value("fields", Json::array())))) {
      changed |= EditUnder(json, "fields", Json::array(), [&](Json& list) { return EditDeclarations(context, list, "field"); });
      EndGroup(context);
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadStructAsset, problems);
    CheckNames(json, "fields", "field", problems);
    return problems;
  }
};

class TableForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    Workspace& workspace = context.workspace;
    if (!BeginFields("table")) return false;
    const std::string row_struct = TextMember(json, "row");
    bool changed = PickRow(json, "row", "Rows are", "The struct each row is a value of", [&] { return AsChoices(workspace.Structs(context.mod)); }, {.wrong = !workspace.FindStruct(row_struct)});
    changed |= HelpRow(json);
    if (workspace.FindStruct(row_struct)) {
      // Rows are kept as a map is, each a name and its value.
      const content::ValueType rows = RowsOf(row_struct);
      ImGui::PushID("rows");
      Json* held = FindMember(json, "rows");
      Json fresh = Json::array();
      const RowEdit edit = EditRow(context, {.label = "Rows"}, rows, held ? *held : fresh);
      if (edit.changed && !held) json["rows"] = std::move(fresh);
      changed |= edit.changed;
      ImGui::PopID();
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext& context, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadTableAsset, problems);
    const std::string row_struct = TextMember(json, "row");
    if (!context.workspace.FindStruct(row_struct)) problems.push_back(row_struct.empty() ? "Pick the struct its rows are" : "There is no struct " + row_struct);
    const Json rows = json.value("rows", Json::array());
    if (!problems.empty() || !rows.is_array()) return problems;
    for (const Json& row : rows) {
      const std::string name = row[0].get<std::string>();
      std::string why;
      nlohmann::json fitted;
      if (!ValidName(name, &why) || !content::FitValue(context.workspace.types(), {.type = content::PropertyType::kStruct, .of = row_struct}, Plain(row[1]), &fitted, &why)) problems.push_back("Row " + name + ": " + why);
    }
    CheckPaths(context, {.name = "rows", .type = RowsOf(row_struct)}, rows, problems);
    return problems;
  }

 private:
  static content::ValueType RowsOf(const std::string& row_struct) { return {.type = content::PropertyType::kStruct, .of = row_struct, .container = content::Container::kMap, .key = content::PropertyType::kString}; }
};

}  // namespace

std::unique_ptr<Form> MakeClassForm() { return std::make_unique<ClassForm>(); }
std::unique_ptr<Form> MakeEnumForm() { return std::make_unique<EnumForm>(); }
std::unique_ptr<Form> MakeStructForm() { return std::make_unique<StructForm>(); }
std::unique_ptr<Form> MakeTableForm() { return std::make_unique<TableForm>(); }

}  // namespace detip::native::fabric::ui
