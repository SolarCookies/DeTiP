#include "fabric/ui/mods_window.h"

#include <algorithm>
#include <format>
#include <type_traits>

#include "fabric/fabric.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "fabric/settings.h"
#include "fabric/ui/look.h"
#include "fabric/ui/mod_editors.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kDetailShare = 0.42f;  // of the window's width, for the mod picked

std::string ValueText(const SettingValue& value) {
  return std::visit([](const auto& held) -> std::string {
    if constexpr (std::is_same_v<std::decay_t<decltype(held)>, bool>) return held ? "yes" : "no";
    else if constexpr (std::is_same_v<std::decay_t<decltype(held)>, std::string>) return held;
    else return std::format("{}", held);
  }, value);
}

}  // namespace

ModsTab::ModsTab(const Program& program, Workspace& workspace, Editors& editors, std::function<void(const std::string& folder)> show_content, std::function<void(const std::string& path)> open)
    : program_(program), workspace_(workspace), editors_(editors), show_content_(std::move(show_content)), open_(std::move(open)) {}

ModsTab::State ModsTab::StateOf(const ModInfo& mod) const {
  const ImVec4 dim = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
  if (FindLoadedMod(mod.folder)) return mod.enabled ? State{"Loaded", look::kGood, {}} : State{"Loaded, off at the next start", look::kWarning, {}};
  const std::vector<RefusedMod>& refused = RefusedMods();
  const auto found = std::find_if(refused.begin(), refused.end(), [&mod](const RefusedMod& known) { return Same(known.folder, mod.folder); });
  if (!mod.enabled) return {"Off", dim, {}};
  if (found != refused.end()) return {"Not loaded", look::kError, found->reason};
  return {"On at the next start", look::kWarning, {}};
}

bool ModsTab::Waiting() const {
  std::vector<std::string> on;
  for (const ModInfo& mod : workspace_.mods().mods()) {
    if (!mod.enabled) continue;
    const bool refused = std::any_of(RefusedMods().begin(), RefusedMods().end(), [&mod](const RefusedMod& known) { return Same(known.folder, mod.folder); });
    if (!refused) on.push_back(Lower(mod.folder));
  }
  // The order they loaded in puts a mod after those it needs, so only which ones they are is compared.
  std::vector<std::string> loaded;
  for (const ModInfo& mod : LoadedMods()) loaded.push_back(Lower(mod.folder));
  std::sort(on.begin(), on.end());
  std::sort(loaded.begin(), loaded.end());
  return on != loaded;
}

void ModsTab::Draw() {
  const std::vector<ModInfo>& mods = workspace_.mods().mods();
  if (Waiting()) ColourText(look::kWarning, "Which mods are on has changed. The game has it from its next start.");
  else DimText("Mods are read as the game starts. What is changed here counts from the next start.");
  if (mods.empty()) {
    DimText("There are no mods in " + Utf8(workspace_.root()));
    return;
  }
  if (!workspace_.mods().Find(selected_)) selected_ = mods.front().folder;
  const float detail = ImGui::GetContentRegionAvail().x * kDetailShare;
  if (ImGui::BeginChild("##list", ImVec2(-detail, 0.0f), ImGuiChildFlags_ResizeX)) DrawList();
  ImGui::EndChild();
  ImGui::SameLine();
  if (ImGui::BeginChild("##mod", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
    if (const ModInfo* mod = workspace_.mods().Find(selected_)) DrawMod(ModInfo(*mod));
  }
  ImGui::EndChild();
}

void ModsTab::DrawList() {
  ModList& list = workspace_.mods();
  constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV;
  if (!ImGui::BeginTable("mods", 6, kFlags)) return;
  ImGui::TableSetupScrollFreeze(0, 1);
  ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed);
  ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 3.0f);
  ImGui::TableSetupColumn("Version", ImGuiTableColumnFlags_WidthStretch, 1.0f);
  ImGui::TableSetupColumn("Author", ImGuiTableColumnFlags_WidthStretch, 1.5f);
  ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.2f);
  ImGui::TableSetupColumn("Problems", ImGuiTableColumnFlags_WidthStretch, 1.4f);
  ImGui::TableHeadersRow();
  // Done after the loop, as each moves the list's mods about.
  size_t toggled = list.mods().size();
  size_t moved = list.mods().size();
  int by = 0;
  const size_t enabled = list.EnabledCount();
  for (size_t i = 0; i < list.mods().size(); ++i) {
    const ModInfo& mod = list.mods()[i];
    ImGui::PushID(mod.folder.c_str());
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    bool on = mod.enabled;
    if (ImGui::Checkbox("##on", &on)) toggled = i;
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    if (ImGui::Selectable(mod.name.c_str(), Same(mod.folder, selected_), ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) selected_ = mod.folder;
    if (ImGui::BeginPopupContextItem("menu")) {
      if (ImGui::MenuItem("Load it earlier", nullptr, false, mod.enabled && i > 0)) moved = i, by = -1;
      if (ImGui::MenuItem("Load it later", nullptr, false, mod.enabled && i + 1 < enabled)) moved = i, by = 1;
      ImGui::EndPopup();
    }
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(mod.version.c_str());
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(mod.author.c_str());
    ImGui::TableNextColumn();
    const State state = StateOf(mod);
    ImGui::TextColored(state.colour, "%s", state.text.c_str());
    ImGui::TableNextColumn();
    const std::vector<Problem> problems = ProblemsOf(mod.folder);
    const auto errors = std::count_if(problems.begin(), problems.end(), [](const Problem& problem) { return problem.severity == Severity::kError; });
    const auto warnings = static_cast<ptrdiff_t>(problems.size()) - errors;
    if (errors > 0) ImGui::TextColored(look::kError, "%td error%s", errors, errors == 1 ? "" : "s");
    if (errors > 0 && warnings > 0) ImGui::SameLine();
    if (warnings > 0) ImGui::TextColored(look::kWarning, "%td warning%s", warnings, warnings == 1 ? "" : "s");
    ImGui::PopID();
  }
  ImGui::EndTable();
  if (toggled < list.mods().size()) list.SetEnabled(toggled, !list.mods()[toggled].enabled);
  if (moved < list.mods().size()) list.Move(moved, by);
}

void ModsTab::DrawMod(const ModInfo& mod) {
  ImGui::SeparatorText(mod.name.c_str());
  std::string line = mod.folder;
  if (!mod.version.empty()) line += "  " + mod.version;
  if (!mod.author.empty()) line += "  by " + mod.author;
  DimText(line);
  const State state = StateOf(mod);
  ColourText(state.colour, state.why.empty() ? state.text : state.text + ": " + state.why);
  if (!mod.metadata_error.empty()) ColourText(look::kError, mod.metadata_error);
  if (!mod.description.empty()) ImGui::TextWrapped("%s", mod.description.c_str());
  for (const ModDependency& needed : mod.dependencies) {
    const ModInfo* there = workspace_.mods().Find(needed.mod);
    ColourText(there && there->enabled ? ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled) : look::kWarning, "Needs " + needed.mod + (needed.version.empty() ? "" : " " + needed.version) + (!there ? ", which isn't installed" : !there->enabled ? ", which is off" : ""));
  }
  ImGui::Spacing();
  if (ColourButton("Its content", look::kPrimary)) show_content_(mod.folder);
  ImGui::SameLine();
  if (ImGui::Button("Metadata")) editors_.Open(MetadataEditor::KeyOf(mod.folder), [&] { return std::make_unique<MetadataEditor>(workspace_, mod.folder); });
  ImGui::SameLine();
  if (ImGui::Button("Translations")) editors_.Open(TranslationsEditor::KeyOf(mod.folder), [&] { return std::make_unique<TranslationsEditor>(workspace_, mod.folder); });
  if (program_.show_folder) {
    ImGui::SameLine();
    if (ImGui::Button("Folder")) program_.show_folder(mod.dir);
    ImGui::SetItemTooltip("Show it in the file manager");
  }
  DrawProblems(mod);
  DrawSettings(mod);
}

void ModsTab::DrawProblems(const ModInfo& mod) {
  const std::vector<Problem> problems = ProblemsOf(mod.folder);
  if (problems.empty()) return;
  ImGui::SeparatorText("Problems since the game started");
  for (size_t i = 0; i < problems.size(); ++i) {
    const Problem& problem = problems[i];
    ImGui::PushID(static_cast<int>(i));
    if (!problem.asset.empty() && workspace_.Find(problem.asset)) {
      if (ImGui::TextLink(problem.asset.c_str())) open_(problem.asset);
    } else if (!problem.asset.empty()) {
      ImGui::TextUnformatted(problem.asset.c_str());
    }
    ColourText(problem.severity == Severity::kError ? look::kError : look::kWarning, problem.times > 1 ? std::format("{} ({} times)", problem.text, problem.times) : problem.text);
    ImGui::PopID();
  }
}

void ModsTab::DrawSettings(const ModInfo& mod) {
  std::vector<ModSetting> settings = ModSettings();
  std::erase_if(settings, [&mod](const ModSetting& setting) { return !Same(setting.mod, mod.folder); });
  if (settings.empty()) return;
  ImGui::SeparatorText("Settings");
  DimText("To read only for now. They are kept in settings.json in the mods folder.");
  if (!BeginFields("settings")) return;
  for (const ModSetting& setting : settings) {
    FieldRow(setting.name, setting.help);
    ImGui::TextUnformatted(ValueText(setting.value).c_str());
  }
  EndFields();
}

}  // namespace detip::native::fabric::ui
