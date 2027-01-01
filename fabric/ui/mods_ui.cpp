#include "fabric/ui/mods_ui.h"

#include <algorithm>
#include <chrono>
#include <utility>

#include "fabric/ui/asset_editor.h"
#include "fabric/ui/look.h"
#include "fabric/ui/viewers/asset_view.h"
#include "fabric/ui/viewers/thing_window.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kWidthShare = 0.62f;  // of the screen, as it first opens
constexpr float kHeightShare = 0.8f;
constexpr ImVec2 kPlace{0.03f, 0.06f};

// The milliseconds since it was last asked, or made.
class Lap {
 public:
  double operator()() {
    const auto last = std::exchange(last_, std::chrono::steady_clock::now());
    return std::chrono::duration<double, std::milli>(last_ - last).count();
  }

 private:
  std::chrono::steady_clock::time_point last_ = std::chrono::steady_clock::now();
};

}  // namespace

ModsUi::ModsUi(Program program, std::filesystem::path mods_folder)
    : program_(std::move(program)), workspace_(std::move(mods_folder)), pictures_(program_), thumbnails_(program_, pictures_), files_(program_.library),
      browser_(program_, workspace_, files_, pictures_, thumbnails_, editors_, {.asset = [this](const std::string& path) { Edit(path); }, .item = [this](const std::string& name) { View(name); }, .thing = [this](const std::string& path) { ViewThing(path); }}),
      mods_(program_, workspace_, editors_, [this](const std::string& folder) { ShowContent(folder); }, [this](const std::string& path) { Edit(path); }) {}

void ModsUi::Opened() {
  workspace_.Refresh();
  pictures_.Refresh();
}

void ModsUi::ShowContent(std::string_view folder) {
  browser_.Navigate(folder);
  tab_ = Tab::kContent;
}

bool ModsUi::Edit(const std::string& path) {
  if (!workspace_.Find(path)) return false;
  editors_.Open(path, [&] {
    auto editor = std::make_unique<AssetEditor>(workspace_, pictures_, path, [this](const std::string& other) { Edit(other); });
    if (program_.library) editor->SetMade(program_.library->MadeOf(path), [this](const std::string& item) { return View(item); });
    if (program_.library && program_.make_stage) editor->SetLive(MakeAssetView(ForViewer()));
    return editor;
  });
  return true;
}

ViewContext ModsUi::ForViewer() {
  const auto search = [this](const std::string& text) {
    ShowContent(ContentBrowser::kLibrary);
    browser_.Search(text);
  };
  return {.program = program_, .files = files_, .pictures = pictures_, .workspace = workspace_, .open_item = [this](const std::string& name) { View(name); }, .open_thing = [this](const std::string& path) { ViewThing(path); }, .open_asset = [this](const std::string& path) { Edit(path); }, .search = search};
}

bool ModsUi::View(const std::string& name) {
  const LibraryItem* item = files_.Ready() ? files_.Find(name) : nullptr;
  if (item) editors_.Open(ItemWindow::KeyOf(item->name), [&] { return std::make_unique<ItemWindow>(ForViewer(), *item); });
  return item != nullptr;
}

bool ModsUi::ViewThing(const std::string& path) {
  const Thing* thing = files_.Ready() && files_.ThingsReady() ? files_.FindThing(path) : nullptr;
  if (thing) editors_.Open(ThingWindow::KeyOf(thing->path), [&] { return std::make_unique<ThingWindow>(ForViewer(), *thing); });
  return thing != nullptr;
}

bool ModsUi::Draw(ImFont* font, float text_size) {
  const look::Scope look(font, text_size);
  Lap lap;
  pictures_.Frame();
  times_.pictures = lap();
  bool open = true;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos(ImVec2(display.x * kPlace.x, display.y * kPlace.y), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(display.x * kWidthShare, display.y * kHeightShare), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("Mods###mods", &open, ImGuiWindowFlags_NoCollapse)) {
    if (ImGui::BeginTabBar("##tabs")) {
      const Tab asked = std::exchange(tab_, Tab::kNone);
      const auto flags = [asked](Tab tab) { return asked == tab ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None; };
      if (ImGui::BeginTabItem("Mods", nullptr, flags(Tab::kMods))) {
        mods_.Draw();
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Content", nullptr, flags(Tab::kContent))) {
        browser_.Draw();
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
  }
  ImGui::End();
  times_.main = lap();
  editors_.Draw();
  times_.editors = lap();
  thumbnails_.Frame();
  times_.thumbnails = lap();
  return open;
}

}  // namespace detip::native::fabric::ui
