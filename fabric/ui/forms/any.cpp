// The forms for the kinds of asset the fabric doesn't know itself: those of the game's asset types, drawn from the fields
// the type declares, and those nobody knows, drawn from what the file holds.

#include <algorithm>
#include <string>
#include <vector>

#include "fabric/content/game_assets.h"
#include "fabric/names.h"
#include "fabric/ui/forms/forms.h"
#include "fabric/ui/forms/parts.h"
#include "fabric/ui/look.h"
#include "fabric/ui/shapes.h"

namespace detip::native::fabric::ui {
namespace {

constexpr std::string_view kKindKey = "asset";

class GameAssetForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry& asset, Json& json) override {
    const auto type = content::FindAssetTypeByKind(asset.kind);
    if (!type) return false;
    if (!type->help.empty()) DimText(type->help);
    if (!BeginFields("game_asset")) return false;
    bool changed = false;
    // A field shown while another holds one of some values comes and goes as that one is changed; its value stays.
    for (const content::AssetField* field : content::ShownFields(*type, Plain(json))) {
      if (const ShapeRef shape = ShapeOf(asset.kind, field->name())) changed |= EditShapedMember(context, json, {.name = field->name(), .label = field->Label(), .help = field->property.help, .shape = shape, .start = context.workspace.DefaultOf(field->property)});
      else changed |= EditMember(context, json, field->property, field->Label());
    }
    EndFields();
    DrawKept(*type, json);
    return changed;
  }

  std::vector<std::string> Problems(FieldContext& context, const AssetEntry& asset, const Json& json) override {
    std::vector<std::string> problems;
    const auto type = content::FindAssetTypeByKind(asset.kind);
    if (!type) return problems;
    const nlohmann::json values = Plain(json);
    const std::string fitted = content::FittedValues(context.workspace.types(), *type, values, &problems).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    for (const auto& look : {type->check, type->warn}) {
      if (!look) continue;
      const std::vector<std::string> found = look(fitted);
      problems.insert(problems.end(), found.begin(), found.end());
    }
    for (const content::AssetField* field : content::ShownFields(*type, values)) {
      if (const Json* value = FindMember(json, field->name())) CheckPaths(context, field->property, *value, problems);
    }
    return problems;
  }

 private:
  // What the file has that no field of the type names, which is kept as it is.
  static void DrawKept(const content::AssetType& type, const Json& json) {
    std::string names;
    for (const auto& [name, value] : json.items()) {
      if (Same(name, kKindKey) || std::any_of(type.fields.begin(), type.fields.end(), [&name](const content::AssetField& field) { return Same(field.name(), name); })) continue;
      names += (names.empty() ? "" : ", ") + name;
    }
    if (!names.empty()) DimText("Also in the file, unknown to this version and kept as it is: " + names);
  }
};

class AnythingForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry& asset, Json& json) override {
    ColourText(look::kWarning, asset.kind.empty() ? "The file doesn't say what kind of asset it is." : "Nothing in this version knows what a " + asset.kind + " is, so the game doesn't use it. Its values are shown as they are.");
    if (!BeginFields("anything")) return false;
    const bool changed = EditFreeMembers(context, json, kKindKey);
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json&) override { return {}; }
};

}  // namespace

std::unique_ptr<Form> MakeGameAssetForm() { return std::make_unique<GameAssetForm>(); }
std::unique_ptr<Form> MakeAnythingForm() { return std::make_unique<AnythingForm>(); }

std::map<std::string, MakeForm, std::less<>> BuiltInForms() {
  return {{"class", MakeClassForm}, {"enum", MakeEnumForm}, {"struct", MakeStructForm}, {"table", MakeTableForm}, {"language", MakeLanguageForm}, {"texture", MakeTextureForm},
          {"mesh", MakeMeshForm}, {"material", MakeMaterialForm}, {"map_edit", MakeMapEditForm}, {"world", MakeWorldForm}, {"avatar_patch", MakeAvatarPatchForm}};
}

}  // namespace detip::native::fabric::ui
