// A texture of the game's: any of its levels and faces, all of its channels or one alone, at any size.

#include <algorithm>
#include <format>
#include <string>

#include "fabric/ui/look.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr const char* kChannels[] = {"All", "Red", "Green", "Blue", "Alpha", "Without alpha"};
enum Channel : int { kAll, kRed, kGreen, kBlue, kAlpha, kOpaque };

struct ReadLevel {
  std::optional<TextureShape> shape;
  std::optional<Image> image;
  std::string why;
};

// One channel as grey, or every colour with nothing let through.
Image Only(Image image, int channel) {
  if (channel == kAll) return image;
  for (size_t at = 0; at + 3 < image.rgba.size(); at += 4) {
    if (channel != kOpaque) image.rgba[at] = image.rgba[at + 1] = image.rgba[at + 2] = image.rgba[at + static_cast<size_t>(channel - kRed)];
    image.rgba[at + 3] = 255;
  }
  return image;
}

class TextureViewer : public Viewer {
 public:
  ~TextureViewer() override {
    if (shown_ && drop_) drop_(shown_->texture);
  }

  void Draw(ViewContext& context, const LibraryItem& item) override {
    drop_ = context.program.drop_texture;
    if (!started_) Start(context, item);
    if (std::optional<ReadLevel> read = job_.Take()) {
      if (read->shape) shape_ = *std::move(read->shape);
      why_ = std::move(read->why);
      if (shown_) drop_(shown_->texture);
      shown_.reset();
      if (read->image) shown_ = Shown{context.program.make_texture(*read->image), ImVec2(static_cast<float>(read->image->width), static_cast<float>(read->image->height))};
    }
    if (shape_.width > 0) DrawChoices(context, item);
    if (!why_.empty()) return ColourText(look::kError, why_);
    if (!shown_) return DimText("Reading it...");
    DrawIt();
  }

 private:
  void Start(ViewContext& context, const LibraryItem& item) {
    started_ = true;
    job_.Start([library = context.program.library, file = item.file, level = level_, face = face_, channel = channel_] {
      ReadLevel read;
      read.shape = library->ShapeOf(file, &read.why);
      if (read.shape) read.image = library->TextureLevel(file, static_cast<uint32_t>(level), static_cast<uint32_t>(face), &read.why);
      if (read.image) read.image = Only(*std::move(read.image), channel);
      return read;
    });
  }

  void DrawChoices(ViewContext& context, const LibraryItem& item) {
    ImGui::TextDisabled("%s, %u x %u, %u levels%s", shape_.format.c_str(), shape_.width, shape_.height, shape_.levels, shape_.faces > 1 ? std::format(", {} faces", shape_.faces).c_str() : "");
    const float width = ImGui::GetFontSize() * 9.0f;
    bool changed = false;
    ImGui::BeginDisabled(job_.Running());
    ImGui::SetNextItemWidth(width);
    changed |= ImGui::SliderInt("Level", &level_, 0, static_cast<int>(shape_.levels) - 1, "%d", ImGuiSliderFlags_AlwaysClamp);
    if (shape_.faces > 1) {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(width);
      changed |= ImGui::SliderInt("Face", &face_, 0, static_cast<int>(shape_.faces) - 1, "%d", ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width);
    changed |= ImGui::Combo("Channels", &channel_, kChannels, IM_ARRAYSIZE(kChannels));
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width);
    ImGui::SliderFloat("Size", &zoom_, 0.0f, 8.0f, zoom_ > 0.0f ? "%.1f x" : "To fit");
    if (changed) Start(context, item);
  }

  void DrawIt() const {
    const float largest = std::max({shown_->size.x, shown_->size.y, 1.0f});
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const float side = zoom_ > 0.0f ? largest * zoom_ : std::max(std::min(room.x, room.y), 1.0f);
    if (ImGui::BeginChild("##picture", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar)) {
      DrawPicture(*ImGui::GetWindowDrawList(), *shown_, ImGui::GetCursorScreenPos(), side);
      ImGui::Dummy(ImVec2(side, side));
    }
    ImGui::EndChild();
  }

  bool started_ = false;
  int level_ = 0;
  int face_ = 0;
  int channel_ = kAll;
  float zoom_ = 0.0f;  // 0 to fit the window
  TextureShape shape_;
  std::optional<Shown> shown_;
  std::function<void(ImTextureID)> drop_;
  std::string why_;
  Job<ReadLevel> job_;
};

}  // namespace

std::unique_ptr<Viewer> MakeTextureViewer() { return std::make_unique<TextureViewer>(); }

}  // namespace detip::native::fabric::ui
