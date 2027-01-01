#include "fabric/ui/viewers/stage_panels.h"

#include <algorithm>
#include <format>
#include <utility>

#include "fabric/names.h"
#include "fabric/ui/look.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kFastest = 4.0f;

// How much the first and last of a sorted list, and so all of it, begin with alike, up to a word's start.
size_t CommonStart(const std::vector<std::string>& sorted) {
  if (sorted.size() < 2) return 0;
  const std::string& first = sorted.front();
  const auto [differs, other] = std::mismatch(first.begin(), first.end(), sorted.back().begin(), sorted.back().end());
  const size_t word = first.rfind('_', static_cast<size_t>(differs - first.begin()));
  return word == std::string::npos ? 0 : word + 1;
}

// The game's textures whose names differ from one's in the last word alone: the colours a pinata has a picture for.
std::vector<std::string> Siblings(const LibraryFiles& files, const std::string& name) {
  const size_t word = name.rfind('_');
  std::vector<std::string> siblings;
  if (word == std::string::npos) return siblings;
  const std::string start = Lower(name.substr(0, word + 1));
  for (const LibraryItem& item : files.items()) {
    if (item.kind == "texture" && item.name.size() > start.size() && Lower(item.name.substr(0, start.size())) == start && item.name.find('_', start.size()) == std::string::npos) siblings.push_back(item.name);
  }
  return siblings;
}

}  // namespace

bool PanelSection(const char* name, size_t count, bool open) {
  if (count == 0) return false;
  return ImGui::CollapsingHeader(std::format("{} ({})###{}", name, count, name).c_str(), open ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None);
}

void DrawClipBar(Stage& stage) {
  const StageClip& clip = stage.clip();
  if (clip.name.empty()) {
    if (!stage.why().empty() && stage.state() == Stage::State::kReady) ColourText(look::kError, stage.why());
    return;
  }
  if (ImGui::Button(clip.playing ? "Pause" : "Play", ImVec2(ImGui::GetFontSize() * 4.0f, 0.0f))) stage.SetPlaying(!clip.playing);
  ImGui::SameLine();
  float speed = clip.speed;
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5.0f);
  if (ImGui::SliderFloat("##speed", &speed, 0.0f, kFastest, "%.2f x")) stage.SetSpeed(speed);
  ImGui::SetItemTooltip("How fast it plays");
  ImGui::SameLine();
  float position = clip.position;
  const std::string at = std::format("{:.2f} of {:.2f} s, frame {} of {}", position * clip.seconds, clip.seconds, static_cast<uint32_t>(position * static_cast<float>(clip.frames)), clip.frames);
  ImGui::SetNextItemWidth(-1.0f);
  if (ImGui::SliderFloat("##position", &position, 0.0f, 1.0f, at.c_str(), ImGuiSliderFlags_AlwaysClamp)) {
    stage.SetPlaying(false);
    stage.Seek(position);
  }
}

void ClipList::Set(std::vector<std::string> clips) {
  clips_ = std::move(clips);
  common_ = CommonStart(clips_);
}

void ClipList::Draw(Stage& stage, float height) {
  ImGui::SetNextItemWidth(-1.0f);
  InputString("##find", find_, std::format("Search {} animations", clips_.size()).c_str());
  if (ImGui::BeginChild("##clips", ImVec2(0.0f, height), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY)) {
    for (const std::string& clip : clips_) {
      const std::string label = clip.substr(common_);
      if (!Matches(label, find_)) continue;
      const bool plays = stage.clip().name == clip;
      if (ImGui::Selectable(label.c_str(), plays)) stage.Play(plays ? std::string_view() : std::string_view(clip));
      ImGui::SetItemTooltip("%s", clip.c_str());
    }
  }
  ImGui::EndChild();
}

void DrawColours(Stage& stage) {
  const std::vector<std::string>& colours = stage.model().colours;
  if (colours.empty()) return;
  std::string picked(stage.colour());
  ImGui::SetNextItemWidth(-1.0f);
  if (Picker("##colour", picked, picked, [&] { return AsChoices(colours); })) stage.SetColour(picked);
}

void DrawParts(Stage& stage) {
  const std::vector<StageModel::Part>& parts = stage.model().parts;
  for (size_t i = 0; i < parts.size(); ++i) {
    ImGui::PushID(static_cast<int>(i));
    bool shown = parts[i].shown;
    if (ImGui::Checkbox(parts[i].name.c_str(), &shown)) stage.ShowPart(i, shown);
    // This one alone, or all of them again when it already is.
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
      const bool alone = std::ranges::count_if(parts, &StageModel::Part::shown) == 1 && parts[i].shown;
      for (size_t other = 0; other < parts.size(); ++other) stage.ShowPart(other, alone || other == i);
    }
    ImGui::SetItemTooltip("%s%sRight click for this one alone, and again for all of them", parts[i].needs.c_str(), parts[i].needs.empty() ? "" : "\n");
    ImGui::SameLine();
    ImGui::TextDisabled("%u%s%s", parts[i].triangles, parts[i].fur ? " fur" : "", parts[i].on ? "" : ", off");
    ImGui::PopID();
  }
}

void DrawSwitches(Stage& stage) {
  const std::vector<StageModel::Switch>& switches = stage.model().switches;
  for (size_t i = 0; i < switches.size(); ++i) {
    int state = switches[i].state;
    ImGui::PushID(static_cast<int>(i));
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
    if (ImGui::SliderInt(std::format("Switch {}", switches[i].id).c_str(), &state, 0, switches[i].most, "%d", ImGuiSliderFlags_AlwaysClamp)) stage.SetSwitch(i, state);
    ImGui::PopID();
  }
}

void DrawTextures(ViewContext& context, Stage& stage) {
  const std::vector<StageModel::Texture>& textures = stage.model().textures;
  for (size_t i = 0; i < textures.size(); ++i) {
    const StageModel::Texture& texture = textures[i];
    ImGui::PushID(static_cast<int>(i));
    const std::string& item = texture.shown.empty() ? texture.item : texture.shown;
    const LibraryItem* file = context.files.Find(item);
    const float side = ImGui::GetTextLineHeightWithSpacing() * 2.0f;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (const std::optional<Shown> picture = file ? context.pictures.Get(file->file) : std::nullopt) DrawPicture(*ImGui::GetWindowDrawList(), *picture, at, side);
    ImGui::Dummy(ImVec2(side, side));
    ImGui::SameLine();
    std::string picked = texture.shown;
    if (Picker("##other", "", picked, [&] { return AsChoices(Siblings(context.files, item)); }, {.none = "Its own", .free = true, .plain_button = true})) stage.SetTexture(i, picked);
    ImGui::SetItemTooltip("Shows another texture in its place, by its name");
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted(texture.slot.c_str());
    if (!DrawReference(context, item)) DimText(item.empty() ? "Its own" : item);
    ImGui::EndGroup();
    ImGui::PopID();
  }
}

void DrawShapes(Stage& stage) {
  const std::vector<StageModel::Weight>& shapes = stage.model().shapes;
  if (!stage.clip().name.empty()) DimText("The animation sets these while it is there");
  for (size_t i = 0; i < shapes.size(); ++i) {
    float value = shapes[i].value;
    ImGui::PushID(static_cast<int>(i));
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
    if (ImGui::SliderFloat(shapes[i].name.c_str(), &value, 0.0f, 1.0f, "%.2f")) stage.SetShape(i, value);
    ImGui::PopID();
  }
}

}  // namespace detip::native::fabric::ui
