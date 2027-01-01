// The forms of the assets that change a world: a map edit, a world of a mod's and an avatar patch.

#include <string>
#include <vector>

#include "fabric/content/assets.h"
#include "fabric/content/map_edits.h"
#include "fabric/names.h"
#include "fabric/ui/forms/forms.h"
#include "fabric/ui/forms/parts.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

ChoiceSource WorldChoices(FieldContext& context) {
  return [&context] { return AsChoices(context.workspace.Worlds(context.mod)); };
}

class MapEditForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("map_edit")) return false;
    const std::string world = TextMember(json, "world");
    bool changed = PickRow(json, "world", "World", "Where its edits are made, each time the game enters it", WorldChoices(context), {.wrong = !context.workspace.Exists(world)});
    changed |= HelpRow(json);
    if (BeginGroup(context, {.label = "Edits", .help = "Made in this order"}, Summary(json.value("edits", Json::array())))) {
      changed |= EditUnder(json, "edits", Json::array(), [&](Json& list) { return EditEntries(context, list); });
      EndGroup(context);
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext& context, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadMapEditAsset, problems);
    const std::string world = TextMember(json, "world");
    if (!context.workspace.Exists(world)) problems.push_back(world.empty() ? "Pick the world it changes" : "There is no world " + world);
    CheckNames(json, "edits", "edit", problems);
    return problems;
  }
};

class WorldForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("world")) return false;
    const bool from_template = json.contains("template");
    FieldRow("Made from", "A template's level is loaded without its own objects, and this world's put in their place. A base is entered as it is, with this world's map edits besides its own");
    int shape = from_template ? 0 : 1;
    bool changed = ImGui::RadioButton("A template", &shape, 0);
    ImGui::SameLine();
    changed |= ImGui::RadioButton("A base", &shape, 1);
    if (changed) {
      const std::string named = TextMember(json, from_template ? "template" : "base");
      json.erase(from_template ? "template" : "base");
      json[from_template ? "base" : "template"] = named;
    }
    const char* key = json.contains("template") ? "template" : "base";
    changed |= PickRow(json, key, "World", "", WorldChoices(context), {.wrong = !context.workspace.Exists(TextMember(json, key))});
    changed |= HelpRow(json);
    if ((json.contains("template") || json.contains("objects")) && BeginGroup(context, {.label = "Objects"}, Summary(json.value("objects", Json::array())))) {
      changed |= EditUnder(json, "objects", Json::array(), [&](Json& list) { return EditEntries(context, list); });
      EndGroup(context);
    }
    if (json.contains("template") || json.contains("owns")) {
      const auto kinds = [] { return AsChoices(content::MapEditKindPaths()); };
      if (BeginGroup(context, {.label = "Owns", .help = "The kinds of its template's objects it has in place of the template's: one listed here and not among its objects is a kind the world has none of"}, Summary(json.value("owns", Json::array())), nullptr, false)) {
        changed |= EditUnder(json, "owns", Json::array(), [&](Json& list) { return EditNames(context, list, "Add a kind", kinds); });
        EndGroup(context);
      }
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext& context, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadWorldAsset, problems);
    const std::string from = TextMember(json, json.contains("template") ? "template" : "base");
    if (!context.workspace.Exists(from)) problems.push_back(from.empty() ? "Pick the world it is made from" : "There is no world " + from);
    CheckNames(json, "objects", "object", problems);
    return problems;
  }
};

class AvatarPatchForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("avatar_patch")) return false;
    const std::string target = TextMember(json, "target");
    bool changed = PickRow(json, "target", "Put on", "What its keys name: the game's objects by their tag, or by the pattern they wear", [] { return AsChoices(content::PatchTargetKinds()); });
    if (BeginGroup(context, {.label = "Keys", .help = "Which of them"}, Summary(json.value("keys", Json::array())))) {
      const auto keys = [&target] { return AsChoices(content::PatchTargetKeys(target)); };
      changed |= EditUnder(json, "keys", Json::array(), [&](Json& list) { return EditNames(context, list, "Add a key", keys); });
      EndGroup(context);
    }
    changed |= HelpRow(json);
    if (BeginGroup(context, {.label = "Components"}, Summary(json.value("components", Json::array())))) {
      changed |= EditUnder(json, "components", Json::array(), [&](Json& list) { return EditComponents(context, list, true); });
      EndGroup(context);
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadAvatarPatchAsset, problems);
    if (TextMember(json, "target").empty()) problems.push_back("Pick what it is put on");
    if (json.value("keys", Json::array()).empty()) problems.push_back("It has no keys, so it is put on nothing");
    CheckNames(json, "components", "component", problems);
    return problems;
  }
};

}  // namespace

std::unique_ptr<Form> MakeMapEditForm() { return std::make_unique<MapEditForm>(); }
std::unique_ptr<Form> MakeWorldForm() { return std::make_unique<WorldForm>(); }
std::unique_ptr<Form> MakeAvatarPatchForm() { return std::make_unique<AvatarPatchForm>(); }

}  // namespace detip::native::fabric::ui
