// A model of the game's, or an animation on the model it was made for, live (body_view.h).

#include <string>

#include "fabric/ui/viewers/body_view.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr std::string_view kClipKind = "anim";

class ModelViewer : public Viewer {
 public:
  void Draw(ViewContext& context, const LibraryItem& item) override {
    if (!started_) Start(context, item);
    if (!view_.open()) return DimText("There is no renderer to draw this with.");
    if (model_.empty()) return DimText("No model of the game's has a name this animation's begins with, so there is nothing to play it on.");
    if (model_ != item.name) {
      ImGui::TextUnformatted("On");
      ImGui::SameLine();
      DrawReference(context, model_);
    }
    DrawBeside([&] { view_.DrawView(); }, [&] { view_.DrawAbout(context); });
  }

 private:
  void Start(ViewContext& context, const LibraryItem& item) {
    started_ = true;
    if (!view_.Open(context.program)) return;
    const Library& library = *context.program.library;
    const bool is_clip = item.kind == kClipKind;
    model_ = is_clip ? library.ModelOf(item.name) : item.name;
    if (model_.empty()) return;
    view_.Show({.models = {model_}, .clips = library.ClipsOf(model_)}, is_clip ? item.name : std::string());
  }

  bool started_ = false;
  std::string model_;
  BodyView view_;
};

}  // namespace

std::unique_ptr<Viewer> MakeModelViewer() { return std::make_unique<ModelViewer>(); }

}  // namespace detip::native::fabric::ui
