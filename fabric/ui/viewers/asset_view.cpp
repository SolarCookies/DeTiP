#include "fabric/ui/viewers/asset_view.h"

#include <utility>

#include "fabric/ui/look.h"
#include "fabric/ui/pieces.h"
#include "fabric/ui/viewers/body_view.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

using content::AssetKind;

constexpr float kPictureShare = 0.62f;  // of the height there is

// The kinds that may be something to see: the rest don't have the game's files listed for them.
bool MayBeSeen(AssetKind kind) { return kind == AssetKind::kClass || kind == AssetKind::kAvatarPatch || kind == AssetKind::kMesh || kind == AssetKind::kGame; }

class AssetView : public LiveView {
 public:
  explicit AssetView(ViewContext context) : context_(std::move(context)) {}

  void Set(std::shared_ptr<const AssetEntry> asset, const Json& json) override {
    if (!asset || !MayBeSeen(asset->built_in)) return;
    asset_ = std::move(asset);
    json_ = json;
    changed_ = true;
  }

  bool Seen() override {
    if (asset_ && changed_ && context_.files.Ready() && context_.files.ThingsReady()) Take();
    return shown_.seen;
  }

  void Draw() override {
    if (!shown_.thing.empty()) {
      ImGui::TextUnformatted(asset_->built_in == AssetKind::kAvatarPatch ? "On" : "Seen as");
      ImGui::SameLine();
      if (ImGui::TextLink(shown_.thing.c_str())) context_.open_thing(shown_.thing);
    }
    if (!shown_.note.empty()) DimText(shown_.note);
    if (!not_put_on_.empty()) ColourText(look::kWarning, not_put_on_);
    if (view_.body().models.empty() && hung_nothing_) return DimText("There is nothing on it to see.");
    if (ImGui::BeginChild("##picture", ImVec2(0.0f, ImGui::GetContentRegionAvail().y * kPictureShare), ImGuiChildFlags_ResizeY, ImGuiWindowFlags_NoScrollbar)) view_.DrawView();
    ImGui::EndChild();
    if (ImGui::BeginChild("##about")) view_.DrawAbout(context_);
    ImGui::EndChild();
  }

 private:
  // What was edited, on the stage. Only what is another than it was is read again.
  void Take() {
    changed_ = false;
    const Library& library = *context_.program.library;
    AssetBody body = BodyOf(context_.workspace, library, *asset_, json_);
    if (!body.seen || !view_.Open(context_.program)) {
      shown_ = {};
      return;
    }
    Hung hung;
    HangComponents(context_.workspace, library, asset_->path, json_, hung);
    hung_nothing_ = hung.pieces.empty();
    view_.Hang(std::move(hung));
    const bool another = !shown_.seen || body.thing != shown_.thing || body.model != shown_.model;
    if (another) {
      ThingBody whole = !body.thing.empty() ? library.BodyOf(body.thing) : ThingBody();
      if (!body.model.empty()) whole = {.models = {body.model}, .clips = library.ClipsOf(body.model)};
      const std::string clip = ClipAtRest(whole.clips);
      view_.Show(std::move(whole), clip);
    }
    if (another || body.look != shown_.look) view_.PutOnLook(body.look);
    not_put_on_ = asset_->built_in == AssetKind::kAvatarPatch ? WhyNotPutOn(TextMember(json_, "target")) : std::string();
    shown_ = std::move(body);
  }

  ViewContext context_;
  std::shared_ptr<const AssetEntry> asset_;
  Json json_;
  bool changed_ = false;
  BodyView view_;
  AssetBody shown_;
  std::string not_put_on_;
  bool hung_nothing_ = true;
};

}  // namespace

std::unique_ptr<LiveView> MakeAssetView(ViewContext context) { return std::make_unique<AssetView>(std::move(context)); }

}  // namespace detip::native::fabric::ui
