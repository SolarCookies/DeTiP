#include "fabric/ui/viewers/viewer.h"

#include <format>
#include <map>
#include <utility>

#include "fabric/names.h"
#include "fabric/ui/look.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr size_t kUsesShown = 200;

std::map<std::string, MakeViewer, std::less<>>& Viewers() {
  static std::map<std::string, MakeViewer, std::less<>> viewers = {{"texture", MakeTextureViewer}, {"model", MakeModelViewer}, {"accessorymodel", MakeModelViewer}, {"anim", MakeModelViewer}, {"fxemitter", MakeEffectViewer}, {"xwavebank", MakeSoundViewer}};
  return viewers;
}

// A file that has no viewer yet: what is known of it without reading it.
class FileViewer : public Viewer {
 public:
  void Draw(ViewContext&, const LibraryItem& item) override {
    std::error_code error;
    const uintmax_t size = std::filesystem::file_size(item.file, error);
    DimText("There is no viewer for this kind of file yet.");
    if (!BeginFields("file")) return;
    FieldRow("Kind");
    ImGui::TextUnformatted(item.kind.c_str());
    FieldRow("File");
    ImGui::TextWrapped("%s", item.file.empty() ? "Not installed" : Utf8(item.file.filename()).c_str());
    if (!error) {
      FieldRow("Size");
      ImGui::TextUnformatted(std::format("{:.1f} KB", static_cast<double>(size) / 1024.0).c_str());
    }
    EndFields();
  }
};

}  // namespace

void AddViewer(std::string kind, MakeViewer make) { Viewers()[Lower(kind)] = std::move(make); }

std::unique_ptr<Viewer> ViewerFor(const LibraryItem& item) {
  if (const auto found = Viewers().find(Lower(item.kind)); found != Viewers().end()) return found->second();
  const std::string extension = Lower(Utf8(item.file.extension()));
  if (extension == ".json") return MakeTreeViewer();
  if (extension == ".csv") return MakeTableViewer();
  return std::make_unique<FileViewer>();
}

bool DrawReference(const ViewContext& context, const std::string& name) {
  if (const LibraryItem* item = name.empty() ? nullptr : context.files.Find(name)) {
    if (ImGui::TextLink(name.c_str())) context.open_item(item->name);
    return true;
  }
  if (!name.starts_with("aid_") || !name.ends_with("*")) return false;
  if (ImGui::TextLink(name.c_str())) context.search(name.substr(0, name.size() - 1));
  ImGui::SetItemTooltip("Every file whose name begins so");
  return true;
}

ItemWindow::ItemWindow(ViewContext context, const LibraryItem& item) : context_(std::move(context)), item_(item), key_(KeyOf(item.name)), viewer_(ViewerFor(item)) {}

bool ItemWindow::Draw() {
  if (Begin(item_.name)) {
    DimText(item_.made ? "Made for a mod as the game started: " + item_.kind : "The game's own " + item_.kind + ", to look at");
    if (ImGui::Button("Copy its name")) ImGui::SetClipboardText(item_.name.c_str());
    ImGui::SameLine();
    ImGui::Checkbox("What uses it", &show_uses_);
    ImGui::SetItemTooltip("The first time, every file of the game is looked through, which takes a while");
    for (const Thing* thing : context_.files.ThingsWith(item_.name)) {
      ImGui::SameLine();
      if (ImGui::TextLink(thing->path.c_str())) context_.open_thing(thing->path);
    }
    ImGui::Separator();
    if (show_uses_) DrawUses();
    if (ImGui::BeginChild("##file")) viewer_->Draw(context_, item_);
    ImGui::EndChild();
  }
  return End();
}

void ItemWindow::DrawUses() {
  LibraryFiles& files = context_.files;
  files.FindUses();
  if (!files.KnowsUses()) {
    ImGui::ProgressBar(files.UsesProgress(), ImVec2(-1.0f, 0.0f), "Looking through the game's files");
    return;
  }
  const std::vector<uint32_t>* uses = files.UsesOf(item_.name);
  if (!uses) {
    DimText("No file names it. The game's code may, or a pattern of names in a file.");
  } else if (ImGui::BeginChild("##uses", ImVec2(0.0f, ImGui::GetTextLineHeightWithSpacing() * 6.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY)) {
    for (size_t i = 0; i < std::min(uses->size(), kUsesShown); ++i) {
      const LibraryItem& user = files.items()[(*uses)[i]];
      if (ImGui::TextLink(user.name.c_str())) context_.open_item(user.name);
    }
    if (uses->size() > kUsesShown) DimText(std::format("and {} more", uses->size() - kUsesShown));
  }
  if (uses) ImGui::EndChild();
  ImGui::Separator();
}

}  // namespace detip::native::fabric::ui
