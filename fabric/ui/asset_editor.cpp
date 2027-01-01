#include "fabric/ui/asset_editor.h"

#include <algorithm>
#include <map>
#include <utility>

#include "fabric/names.h"
#include "fabric/report.h"
#include "fabric/ui/forms/forms.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

// In lines of text: the window of an asset that is seen live, and its fields in it.
constexpr float kLiveWidth = 84.0f;
constexpr float kFieldsWidth = 40.0f;

std::map<std::string, MakeForm, std::less<>>& Forms() {
  static std::map<std::string, MakeForm, std::less<>> forms = BuiltInForms();
  return forms;
}

}  // namespace

void AddForm(std::string kind, MakeForm make) { Forms()[Lower(kind)] = std::move(make); }

std::unique_ptr<Form> FormFor(std::string_view kind) {
  if (const auto found = Forms().find(Lower(kind)); found != Forms().end()) return found->second();
  return content::FindAssetTypeByKind(kind) ? MakeGameAssetForm() : MakeAnythingForm();
}

AssetEditor::AssetEditor(Workspace& workspace, Pictures& pictures, std::string path, std::function<void(const std::string& path)> open)
    : workspace_(workspace), context_{.workspace = workspace, .pictures = pictures, .mod = std::string(ModOf(path)), .open = std::move(open)}, path_(std::move(path)) {
  Reload();
}

void AssetEditor::Reload() {
  document_.reset();
  form_.reset();
  check_ = true;
  const auto asset = Entry();
  if (!asset) return;
  stamp_ = asset->stamp;
  if (!asset->json) return;
  document_ = std::make_unique<Document>(*asset->json);
  form_ = FormFor(asset->kind);
  if (live_) live_->Set(asset, document_->now());
}

void AssetEditor::SetLive(std::unique_ptr<LiveView> live) {
  live_ = std::move(live);
  if (const auto asset = Entry(); asset && document_) live_->Set(asset, document_->now());
}

void AssetEditor::SetMade(std::vector<std::string> items, std::function<bool(const std::string& item)> view) {
  made_ = std::move(items);
  view_ = std::move(view);
}

bool AssetEditor::Save() {
  const auto asset = Entry();
  if (!document_ || !asset) return false;
  // Another program wrote the file since it was read: saving once more says it may go.
  if (const uint64_t now = StampOf(asset->file); now != stamp_) {
    stamp_ = now;
    status_.Fail("The file was changed by something else since it was opened. Save again to replace it, or use Reload");
    return false;
  }
  document_->Commit();
  std::string why;
  if (!workspace_.Save(path_, document_->now(), &why)) {
    status_.Fail(why);
    return false;
  }
  document_->MarkSaved();
  stamp_ = StampOf(asset->file);
  check_ = true;
  status_.Say("Saved. The game has it from its next start");
  return true;
}

bool AssetEditor::Draw() {
  const auto asset = Entry();
  if (!asset) return false;
  const std::string title = asset->name + "  (" + asset->label + " in " + std::string(FolderOf(path_)) + ")";
  if (Begin(title)) {
    DrawToolbar();
    DrawProblems();
    if (live_ && document_ && !live_seen_ && live_->Seen()) {
      live_seen_ = true;
      Widen(kLiveWidth);
    }
    const bool live = document_ && live_seen_ && show_live_ && live_->Seen();
    const float status_height = ImGui::GetTextLineHeightWithSpacing();
    const ImVec2 fields(live ? ImGui::GetTextLineHeight() * kFieldsWidth : 0.0f, -status_height);
    if (ImGui::BeginChild(live ? "##fields beside" : "##fields", fields, ImGuiChildFlags_NavFlattened | (live ? ImGuiChildFlags_ResizeX : ImGuiChildFlags_None))) DrawFields(asset);
    ImGui::EndChild();
    if (live) {
      ImGui::SameLine();
      if (ImGui::BeginChild("##live", ImVec2(0.0f, -status_height))) live_->Draw();
      ImGui::EndChild();
    }
    status_.Draw();
    // An edit is one step once nothing is held: a value dragged is one, and so is a text typed.
    if (document_ && !ImGui::IsAnyItemActive() && document_->Commit()) check_ = true;
    if (document_ && std::exchange(check_, false)) problems_ = form_->Problems(context_, *asset, document_->now());
  }
  return End();
}

void AssetEditor::DrawFields(const std::shared_ptr<const AssetEntry>& asset) {
  if (!document_) {
    ColourText(look::kError, asset->problem);
    DimText("Mend it in a text editor, then use Reload.");
  } else if (show_file_) {
    DrawFile();
  } else if (form_->Draw(context_, *asset, document_->now())) {
    document_->Touch();
    if (live_) live_->Set(asset, document_->now());
  }
  context_.open_all.reset();
}

void AssetEditor::DrawToolbar() {
  const bool typing = ImGui::IsAnyItemActive();
  ImGui::BeginDisabled(!Changed());
  if (ColourButton("Save", look::kPrimary) || (Changed() && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S))) Save();
  ImGui::EndDisabled();
  ImGui::SetItemTooltip("Ctrl+S");
  ImGui::SameLine();
  ImGui::BeginDisabled(!document_ || !document_->CanUndo());
  if (ImGui::Button("Undo") || (document_ && !typing && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_Repeat))) {
    document_->Undo();
    check_ = true;
    if (live_) live_->Set(Entry(), document_->now());
  }
  ImGui::EndDisabled();
  ImGui::SetItemTooltip("Ctrl+Z");
  ImGui::SameLine();
  ImGui::BeginDisabled(!document_ || !document_->CanRedo());
  if (ImGui::Button("Redo") || (document_ && !typing && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, ImGuiInputFlags_Repeat))) {
    document_->Redo();
    check_ = true;
    if (live_) live_->Set(Entry(), document_->now());
  }
  ImGui::EndDisabled();
  ImGui::SetItemTooltip("Ctrl+Y");
  ImGui::SameLine();
  if (ImGui::Button("Reload")) {
    workspace_.Refresh();
    Reload();
    status_.Say("Read again from its file");
  }
  ImGui::SetItemTooltip("Read the file again, forgetting what isn't saved");
  ImGui::SameLine();
  ImGui::BeginDisabled(!document_);
  ImGui::Checkbox("As a file", &show_file_);
  ImGui::EndDisabled();
  ImGui::SetItemTooltip("What the file says, to read or copy");
  ImGui::SameLine();
  if (ImGui::Button("Open all")) OpenAll(true);
  ImGui::SameLine();
  if (ImGui::Button("Close all")) OpenAll(false);
  if (live_seen_) {
    ImGui::SameLine();
    ImGui::Checkbox("Live view", &show_live_);
    ImGui::SetItemTooltip("As it is in the game, with what isn't saved yet");
  }
  for (size_t i = 0; i < made_.size(); ++i) {
    ImGui::SameLine();
    ImGui::PushID(static_cast<int>(i));
    if (ImGui::Button("See it") && !view_(made_[i])) status_.Say("The game's files are still being listed. Ask again in a moment");
    ImGui::SetItemTooltip("As it was when the game started: %s", made_[i].c_str());
    ImGui::PopID();
  }
  ImGui::Separator();
}

void AssetEditor::DrawProblems() {
  for (const std::string& problem : problems_) ColourText(look::kWarning, problem);
  // What the fabric said of it as the game started, which is about the file as it was then.
  for (const Problem& problem : ProblemsOf(context_.mod)) {
    if (!Same(problem.asset, path_)) continue;
    ColourText(problem.severity == Severity::kError ? look::kError : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "As the game started: " + problem.text);
  }
}

void AssetEditor::DrawFile() {
  std::string text = document_->now().dump(2, ' ', false, Json::error_handler_t::replace);
  ImGui::InputTextMultiline("##file", text.data(), text.size() + 1, ImVec2(-FLT_MIN, -FLT_MIN), ImGuiInputTextFlags_ReadOnly);
}

}  // namespace detip::native::fabric::ui
