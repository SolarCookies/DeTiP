// A particle effect of the game's, played over and over in a viewport, with what its file says beside it.

#include <algorithm>

#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/viewport.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kPanelWidth = 22.0f;  // in letters' heights

class EffectViewer : public Viewer {
 public:
  void Draw(ViewContext& context, const LibraryItem& item) override {
    if (!started_) {
      started_ = true;
      if (viewport_.Open(context.program)) viewport_.stage()->ShowEffect(item.name);
    }
    if (!viewport_.stage()) return DimText("There is no renderer to draw this with.");
    viewport_.DrawTools();
    ImGui::SameLine();
    if (ImGui::Button("Again")) viewport_.stage()->Restart();
    ImGui::SetItemTooltip("Starts it from the beginning. It also starts again by itself once it's over");
    ImGui::SameLine();
    ImGui::TextDisabled("%u particles", viewport_.stage()->Particles());
    const float panel = ImGui::GetFontSize() * kPanelWidth;
    if (ImGui::BeginChild("##picture", ImVec2(std::max(ImGui::GetContentRegionAvail().x - panel, panel), 0.0f), ImGuiChildFlags_ResizeX, ImGuiWindowFlags_NoScrollbar)) viewport_.Draw(ImVec2(0.0f, 0.0f));
    ImGui::EndChild();
    ImGui::SameLine();
    if (ImGui::BeginChild("##file")) file_->Draw(context, item);
    ImGui::EndChild();
  }

 private:
  bool started_ = false;
  Viewport viewport_;
  std::unique_ptr<Viewer> file_ = MakeTreeViewer();
};

}  // namespace

std::unique_ptr<Viewer> MakeEffectViewer() { return std::make_unique<EffectViewer>(); }

}  // namespace detip::native::fabric::ui
