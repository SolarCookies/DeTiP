#include "fabric/ui/viewers/thing_window.h"

#include <algorithm>
#include <utility>

#include "fabric/names.h"
#include "fabric/ui/look.h"
#include "fabric/ui/pieces.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

// In lines of text.
constexpr float kPicture = 4.0f;
constexpr float kWidth = 72.0f;

}  // namespace

ThingWindow::ThingWindow(ViewContext context, const Thing& thing) : context_(std::move(context)), thing_(thing), key_(KeyOf(thing.path)) {
  const Library& library = *context_.program.library;
  if (!view_.Open(context_.program)) return;
  ThingBody body = library.BodyOf(thing_.path);
  const auto asset = thing_.asset.empty() ? nullptr : context_.workspace.Find(thing_.asset);
  // One that hides the item it is made after is only what is on it.
  if (asset && asset->json) {
    if (const AssetBody as = BodyOf(context_.workspace, library, *asset, *asset->json); as.seen && as.thing.empty()) body.models.clear();
  }
  const std::string clip = ClipAtRest(body.clips);
  view_.Show(std::move(body), clip);
  HangOn();
  if (has_body_) Widen(kWidth);
}

void ThingWindow::HangOn() {
  const Workspace& workspace = context_.workspace;
  const Library& library = *context_.program.library;
  revision_ = workspace.revision();
  look_ = view_.look() ? view_.look()->asset : std::string();
  Hung hung;
  if (const auto asset = thing_.asset.empty() ? nullptr : workspace.Find(thing_.asset); asset && asset->json) HangComponents(workspace, library, asset->path, *asset->json, hung);
  patches_.clear();
  for (const auto& asset : workspace.assets()) {
    if (asset->built_in != content::AssetKind::kAvatarPatch || !asset->json) continue;
    const std::string target = TextMember(*asset->json, "target");
    const Json* keys = FindMember(*asset->json, "keys");
    const auto for_this = [&](const Json& key) { return key.is_string() && library.IsPatched(target, key.get_ref<const std::string&>(), thing_.path, look_); };
    if (!keys || !keys->is_array() || std::ranges::none_of(*keys, for_this)) continue;
    patches_.push_back({.path = asset->path, .why = WhyNotPutOn(target)});
    if (!left_off_.contains(asset->path)) HangComponents(workspace, library, asset->path, *asset->json, hung);
  }
  has_body_ = !view_.body().models.empty() || !hung.pieces.empty();
  view_.Hang(std::move(hung));
}

bool ThingWindow::Draw() {
  if (Begin(thing_.name + "  (" + std::string(FolderOf(thing_.path)) + ")")) {
    if (view_.open() && (revision_ != context_.workspace.revision() || look_ != (view_.look() ? view_.look()->asset : std::string()))) HangOn();
    DrawHead();
    if (has_body_) {
      const auto about = [this] {
        DrawPatches();
        view_.DrawAbout(context_);
        if (PanelSection("Files", thing_.parts.size(), false)) DrawFiles();
      };
      DrawBeside([this] { view_.DrawView(); }, about);
    } else {
      DimText("It has no model of its own.");
      if (PanelSection("Files", thing_.parts.size())) DrawFiles();
    }
  }
  return End();
}

void ThingWindow::DrawHead() {
  const float side = ImGui::GetTextLineHeight() * kPicture;
  const LibraryItem* icon = context_.files.Find(thing_.icon);
  if (const std::optional<Shown> picture = icon ? context_.pictures.Get(icon->file) : std::nullopt) {
    DrawPicture(*ImGui::GetWindowDrawList(), *picture, ImGui::GetCursorScreenPos(), side);
    ImGui::Dummy(ImVec2(side, side));
    ImGui::SameLine();
  }
  ImGui::BeginGroup();
  ImGui::TextUnformatted(thing_.name.c_str());
  ImGui::SameLine();
  if (ImGui::TextLink(thing_.key.c_str())) ImGui::SetClipboardText(thing_.key.c_str());
  ImGui::SetItemTooltip("Its name for mods. Click to copy it");
  if (!thing_.asset.empty()) {
    ImGui::TextUnformatted("Made by");
    ImGui::SameLine();
    if (ImGui::TextLink(thing_.asset.c_str())) context_.open_asset(thing_.asset);
  }
  DimText("To look at: what is tried here changes neither the game nor a mod.");
  ImGui::EndGroup();
  ImGui::Separator();
}

void ThingWindow::DrawPatches() {
  if (!PanelSection("Mods put on it", patches_.size())) return;
  bool changed = false;
  for (const Patch& patch : patches_) {
    ImGui::PushID(patch.path.c_str());
    bool on = !left_off_.contains(patch.path);
    if (ImGui::Checkbox("##on", &on)) {
      on ? static_cast<void>(left_off_.erase(patch.path)) : static_cast<void>(left_off_.insert(patch.path));
      changed = true;
    }
    ImGui::SetItemTooltip("Whether it is seen here");
    ImGui::SameLine();
    if (ImGui::TextLink(patch.path.c_str())) context_.open_asset(patch.path);
    ImGui::PopID();
  }
  const auto left_out = std::ranges::find_if(patches_, [](const Patch& patch) { return !patch.why.empty(); });
  if (left_out != patches_.end()) ColourText(look::kWarning, left_out->why);
  if (changed) HangOn();
}

void ThingWindow::DrawFiles() {
  if (!BeginFields("parts")) return;
  for (const Thing::Part& part : thing_.parts) {
    ImGui::PushID(&part);
    FieldRow(part.label);
    if (!DrawReference(context_, part.item)) ColourText(look::kWarning, part.item + ", which isn't installed");
    ImGui::PopID();
  }
  EndFields();
}

}  // namespace detip::native::fabric::ui
