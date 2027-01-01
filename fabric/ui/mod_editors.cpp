#include "fabric/ui/mod_editors.h"

#include <algorithm>
#include <cfloat>
#include <functional>

#include "fabric/content/assets.h"
#include "fabric/content/game_assets.h"
#include "fabric/content/localisation.h"
#include "fabric/names.h"
#include "fabric/ui/fields.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

using content::AssetKind;

// Visits every text of an asset with its key, as the fabric keys them when it translates.
void VisitTexts(Workspace& workspace, const AssetEntry& asset, const std::function<void(const std::string& key, const std::string& text)>& visit) {
  const nlohmann::json json = Plain(*asset.json);
  const auto walk = [&](const content::ValueType& type, const nlohmann::json& value, std::string_view where) { content::WalkTexts(workspace.types(), type, value, content::TextKey(asset.path, where), visit); };
  switch (asset.built_in) {
    case AssetKind::kEnum:
      for (const content::EnumValue& value : content::ReadEnumAsset(json).values) {
        if (!value.display.empty()) visit(content::TextKey(asset.path, value.name), value.display);
      }
      break;
    case AssetKind::kStruct:
      for (const content::Property& field : content::ReadStructAsset(json).fields) walk(field.type, field.value, field.name);
      break;
    case AssetKind::kClass: {
      const content::ClassAsset read = content::ReadClassAsset(json);
      for (const content::Property& property : read.properties) walk(property.type, property.value, property.name);
      for (const content::Property& property : workspace.PropertiesOf(read.parent)) {
        if (const auto value = read.defaults.find(property.name); value != read.defaults.end()) walk(property.type, *value, property.name);
      }
      break;
    }
    case AssetKind::kTable: {
      const content::TableAsset read = content::ReadTableAsset(json);
      for (const auto& [name, row] : read.rows) walk({.type = content::PropertyType::kStruct, .of = read.row}, row, name);
      break;
    }
    case AssetKind::kGame: {
      const auto type = content::FindAssetTypeByKind(asset.kind);
      if (!type) break;
      for (const content::AssetField* field : content::ShownFields(*type, json)) {
        if (const auto value = json.find(field->name()); value != json.end()) walk(field->property.type, *value, field->name());
      }
      break;
    }
    default: break;
  }
}

}  // namespace

MetadataEditor::MetadataEditor(Workspace& workspace, const std::string& folder) : workspace_(workspace), key_(KeyOf(folder)) {
  if (const ModInfo* mod = workspace.mods().Find(folder)) mod_ = *mod;
}

bool MetadataEditor::Save() {
  std::string why;
  std::erase_if(mod_.dependencies, [](const ModDependency& needed) { return needed.mod.empty(); });
  if (!WriteMetadata(mod_, &why)) {
    status_.Fail(why);
    return false;
  }
  changed_ = false;
  workspace_.Refresh();
  status_.Say("Saved. The game has it from its next start");
  return true;
}

bool MetadataEditor::Draw() {
  if (!workspace_.mods().Find(mod_.folder)) return false;
  if (Begin(mod_.name + "  (metadata)")) {
    ImGui::BeginDisabled(!changed_);
    if (ColourButton("Save", look::kPrimary) || (changed_ && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S))) Save();
    ImGui::EndDisabled();
    ImGui::Separator();
    if (!mod_.metadata_error.empty()) ColourText(look::kError, mod_.metadata_error);
    if (BeginFields("metadata")) {
      const auto row = [this](const char* label, const char* help, std::string& text) {
        FieldRow(label, help);
        changed_ |= InputText(label, text);
      };
      row("Name", "As a list of mods shows it", mod_.name);
      row("Description", "", mod_.description);
      row("Version", "Numbers with dots: 1.2.0", mod_.version);
      row("Author", "", mod_.author);
      row("Game version", "The oldest version of the game it works with, empty for any", mod_.min_game_version);
      DrawDependencies();
      EndFields();
    }
    DimText("The language its texts are written in and its namespace are set in mod.toml itself. Comments in that file don't survive saving here.");
    status_.Draw();
  }
  return End();
}

void MetadataEditor::DrawDependencies() {
  RowAction action = RowAction::kNone;
  size_t at = 0;
  for (size_t i = 0; i < mod_.dependencies.size(); ++i) {
    ModDependency& needed = mod_.dependencies[i];
    ImGui::PushID(static_cast<int>(i));
    FieldRow(i == 0 ? "Needs" : "", "The mods whose assets it may use, and the oldest version of each it works with");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
    const auto others = [this] {
      std::vector<std::string> folders;
      for (const ModInfo& mod : workspace_.mods().mods()) {
        if (!Same(mod.folder, mod_.folder)) folders.push_back(mod.folder);
      }
      return AsChoices(std::move(folders));
    };
    changed_ |= Picker("##mod", needed.mod.empty() ? "Pick a mod" : needed.mod, needed.mod, others, {.wrong = !workspace_.mods().Find(needed.mod)});
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
    changed_ |= InputString("##version", needed.version, "Any version");
    ImGui::SameLine();
    if (ImGui::Button("Remove")) {
      action = RowAction::kRemove;
      at = i;
    }
    ImGui::PopID();
  }
  changed_ |= ApplyRowAction(action, at, mod_.dependencies);
  FieldRow(mod_.dependencies.empty() ? "Needs" : "");
  if (ImGui::Button("Add a mod it needs")) {
    mod_.dependencies.push_back({});
    changed_ = true;
  }
}

TranslationsEditor::TranslationsEditor(Workspace& workspace, const std::string& folder) : workspace_(workspace), folder_(folder), key_(KeyOf(folder)) {
  const ModInfo* mod = workspace.mods().Find(folder);
  for (const content::Language& language : content::Languages()) {
    if (mod && language.code != content::OwnLanguage(*mod)) {
      Read(language.code);
      break;
    }
  }
}

std::filesystem::path TranslationsEditor::File() const {
  const ModInfo* mod = workspace_.mods().Find(folder_);
  return (mod ? mod->dir : workspace_.root() / PathOf(folder_)) / content::kLocalisationFolder / PathOf(language_ + std::string(content::kAssetExtension));
}

void TranslationsEditor::Read(const std::string& language) {
  language_ = language;
  changed_ = false;
  std::error_code error;
  std::string why;
  const bool there = std::filesystem::exists(File(), error);
  std::optional<Json> read = there ? ReadJsonFile(File(), &why) : std::nullopt;
  if (there && !read) status_.Fail(why);
  table_ = read && read->is_object() ? *std::move(read) : Json{{"language", language}, {"texts", Json::object()}};
}

void TranslationsEditor::Collect() {
  if (revision_ == workspace_.revision()) return;
  revision_ = workspace_.revision();
  lines_.clear();
  for (const auto& asset : workspace_.assets()) {
    if (!Same(asset->mod, folder_) || !asset->json) continue;
    try {
      VisitTexts(workspace_, *asset, [this](const std::string& key, const std::string& text) {
        const bool known = std::any_of(lines_.begin(), lines_.end(), [&key](const Line& line) { return line.key == key; });
        if (!text.empty() && !known) lines_.push_back({.key = key, .source = text});
      });
    } catch (const std::exception&) {
      // Its own editor says what is wrong with it; it has no texts to translate until then.
    }
  }
}

bool TranslationsEditor::Save() {
  std::string why;
  if (!WriteJsonFile(File(), table_, &why)) {
    status_.Fail(why);
    return false;
  }
  changed_ = false;
  status_.Say("Saved. The game has it from its next start");
  return true;
}

bool TranslationsEditor::Draw() {
  const ModInfo* mod = workspace_.mods().Find(folder_);
  if (!mod) return false;
  Collect();
  if (Begin(mod->name + "  (translations)")) {
    ImGui::BeginDisabled(!changed_);
    if (ColourButton("Save", look::kPrimary) || (changed_ && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S))) Save();
    ImGui::EndDisabled();
    ImGui::SameLine();
    // Another language is another file, so this one is saved first.
    ImGui::BeginDisabled(changed_);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
    if (ImGui::BeginCombo("##language", content::LanguageName(language_).c_str())) {
      for (const content::Language& language : content::Languages()) {
        if (language.code != content::OwnLanguage(*mod) && ImGui::Selectable(language.name.c_str(), language.code == language_)) Read(language.code);
      }
      ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    InputString("##search", search_, "Search");
    ImGui::SameLine();
    ImGui::Checkbox("Only what's left to do", &only_open_);
    ImGui::Separator();
    if (language_.empty()) DimText("The game has no other language to translate into.");
    else if (lines_.empty()) DimText("None of the mod's assets has a text to translate.");
    Json* texts = FindMember(table_, "texts");
    if (!texts || !texts->is_object()) texts = &(table_["texts"] = Json::object());
    if (!language_.empty() && ImGui::BeginChild("##texts", ImVec2(0.0f, -ImGui::GetTextLineHeightWithSpacing()), ImGuiChildFlags_NavFlattened) && BeginFields("texts")) {
      for (const Line& line : lines_) DrawLine(line, *texts);
      EndFields();
    }
    if (!language_.empty()) ImGui::EndChild();
    status_.Draw();
  }
  return End();
}

void TranslationsEditor::DrawLine(const Line& line, Json& texts) {
  Json* held = FindMember(texts, line.key);
  std::string text = held ? TextMember(*held, "text") : std::string();
  const bool old = held && TextMember(*held, "source") != line.source;
  if (only_open_ && held && !old && !text.empty()) return;
  if (!Matches(line.source, search_) && !Matches(text, search_) && !Matches(line.key, search_)) return;
  ImGui::PushID(line.key.c_str());
  FieldRow(Summary(Json(line.source)), line.key + "\n\n" + line.source);
  if (InputText("##text", text)) {
    if (text.empty()) texts.erase(line.key);
    else texts[line.key] = Json{{"source", line.source}, {"text", text}};
    changed_ = true;
  } else if (old) {
    ColourText(look::kWarning, "Made from an older text: " + TextMember(*held, "source"));
    if (ImGui::SmallButton("It still holds")) {
      (*held)["source"] = line.source;
      changed_ = true;
    }
  }
  ImGui::PopID();
}

}  // namespace detip::native::fabric::ui
