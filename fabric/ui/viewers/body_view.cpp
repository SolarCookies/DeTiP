#include "fabric/ui/viewers/body_view.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "fabric/names.h"
#include "fabric/ui/look.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

// In letters' heights.
constexpr float kPanelWidth = 19.0f;
constexpr float kListHeight = 14.0f;
constexpr float kIconSide = 1.6f;
constexpr float kIndent = 1.0f;

// What an animation is called that something plays while it does nothing, the likeliest first.
constexpr std::array<std::string_view, 3> kAtRest = {"stand", "idle", "walk"};

// Whether a name ends in a word, with or without a number: "rabbitnew_stand1", not "rabbitnew_cocoonstand".
bool EndsInWord(std::string_view name, std::string_view word) {
  while (!name.empty() && name.back() >= '0' && name.back() <= '9') name.remove_suffix(1);
  return name.ends_with(word) && (name.size() == word.size() || name[name.size() - word.size() - 1] == '_');
}

bool BeginList(const char* id) { return ImGui::BeginChild(id, ImVec2(0.0f, ImGui::GetFontSize() * kListHeight), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY); }

void SearchBar(std::string& text, size_t count, const char* of) {
  ImGui::SetNextItemWidth(-1.0f);
  InputString("##find", text, std::format("Search {} {}", count, of).c_str());
}

// A name of the model's in a list: a click marks it in the picture, and copies it with the right button.
bool PickName(const std::string& name, bool picked) {
  const bool clicked = ImGui::Selectable(name.c_str(), picked);
  if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) ImGui::SetClipboardText(name.c_str());
  ImGui::SetItemTooltip("Marks it in the picture. Right click copies its name");
  return clicked;
}

}  // namespace

std::string ClipAtRest(const std::vector<std::string>& clips) {
  const auto first = [&clips](auto fits) {
    for (const std::string_view word : kAtRest) {
      const auto found = std::ranges::find_if(clips, [&](const std::string& clip) { return fits(clip, word); });
      if (found != clips.end()) return *found;
    }
    return std::string();
  };
  std::string clip = first(EndsInWord);
  return clip.empty() ? first(Matches) : clip;
}

void BodyView::Show(ThingBody body, std::string_view clip) {
  body_ = std::move(body);
  look_ = 0;
  model_.clear();
  if (!open()) return;
  if (body_.models.empty()) {
    clips_.Set({});
    viewport_.picked() = {};
    viewport_.stage()->ShowPieces();
    viewport_.stage()->SetPieces(hung_.pieces);
    return;
  }
  clips_.Set(body_.clips);
  ShowModel(body_.models.front(), clip);
}

void BodyView::ShowModel(std::string_view model, std::string_view clip) {
  Stage& stage = *viewport_.stage();
  model_ = model;
  viewport_.picked() = {};
  stage.ShowModel(model_);
  stage.SetScale(body_.scale);
  if (look()) stage.Dress(*look());
  stage.SetPieces(hung_.pieces);
  if (!clip.empty()) stage.Play(clip);
}

void BodyView::PutOnLook(std::string_view asset) {
  const auto found = std::ranges::find_if(body_.looks, [asset](const ThingLook& look) { return Same(look.asset, asset); });
  look_ = found != body_.looks.end() ? static_cast<size_t>(found - body_.looks.begin()) : 0;
  if (open() && look()) viewport_.stage()->Dress(*look());
}

void BodyView::Hang(Hung hung) {
  if (hung == hung_) return;
  hung_ = std::move(hung);
  viewport_.picked().piece = -1;
  if (open()) viewport_.stage()->SetPieces(hung_.pieces);
}

void BodyView::DrawView() {
  if (!open()) return DimText("There is no renderer to draw this with.");
  Stage& stage = *viewport_.stage();
  viewport_.DrawTools();
  const float bar = stage.clip().name.empty() && stage.why().empty() ? 0.0f : ImGui::GetFrameHeightWithSpacing();
  viewport_.Draw(ImVec2(0.0f, ImGui::GetContentRegionAvail().y - bar));
  DrawClipBar(stage);
}

void BodyView::DrawAbout(ViewContext& context) {
  if (!open()) return;
  Stage& stage = *viewport_.stage();
  if (body_.models.size() > 1) {
    std::string picked = model_;
    ImGui::SetNextItemWidth(-1.0f);
    if (Picker("##model", model_, picked, [&] { return AsChoices(body_.models); })) ShowModel(picked, {});
    ImGui::SetItemTooltip("It has several models: which one is shown");
  }
  if (PanelSection("Looks", body_.looks.size() > 1 ? body_.looks.size() : 0)) DrawLooks(context);
  if (PanelSection("On it", hung_.pieces.size())) DrawHung(context);
  if (stage.state() != Stage::State::kReady || model_.empty()) return;
  const StageModel& model = stage.model();
  if (PanelSection("Accessories", body_.wearables.size(), false)) DrawWearables(context);
  if (PanelSection("Animations", clips_.size())) clips_.Draw(stage, ImGui::GetFontSize() * kListHeight);
  if (PanelSection("Bones", model.joints, false)) DrawBones();
  if (PanelSection("Locators", stage.Locators().size(), false)) DrawLocators();
  if (PanelSection("Colours", model.colours.size(), body_.looks.empty())) DrawColours(stage);
  if (PanelSection("Parts", model.parts.size())) {
    const Vec3 size = model.high - model.low;
    uint32_t triangles = 0;
    for (const StageModel::Part& part : model.parts) triangles += part.on ? part.triangles : 0;
    DimText(std::format("{} triangles, {:.2f} x {:.2f} x {:.2f}", triangles, size.x, size.y, size.z));
    DrawParts(stage);
  }
  if (PanelSection("Switches", model.switches.size(), false)) DrawSwitches(stage);
  if (PanelSection("Textures", model.textures.size())) DrawTextures(context, stage);
  if (PanelSection("Shapes", model.shapes.size(), false)) DrawShapes(stage);
}

void BodyView::DrawLooks(ViewContext& context) {
  for (size_t i = 0; i < body_.looks.size(); ++i) {
    const ThingLook& look = body_.looks[i];
    ImGui::PushID(static_cast<int>(i));
    if (ImGui::Selectable(look.name.c_str(), look_ == i)) {
      look_ = i;
      viewport_.stage()->Dress(look);
    }
    if (!look.help.empty()) ImGui::SetItemTooltip("%s", look.help.c_str());
    ImGui::PopID();
  }
  const ThingLook* picked = look();
  if (!picked || (picked->help.empty() && picked->item.empty() && picked->asset.empty())) return;
  ImGui::Separator();
  if (!picked->help.empty()) DimText(picked->help);
  if (!picked->item.empty()) DrawReference(context, picked->item);
  if (!picked->asset.empty() && ImGui::TextLink(picked->asset.c_str())) context.open_asset(picked->asset);
}

void BodyView::DrawWorn() {
  Stage& stage = *viewport_.stage();
  std::string off;
  for (const StageWorn& worn : stage.worn()) {
    ImGui::PushID(worn.model.c_str());
    if (ImGui::Button("Take off")) off = worn.model;
    ImGui::SameLine();
    const auto known = std::ranges::find(body_.wearables, worn.model, &Wearable::model);
    ImGui::TextUnformatted(known != body_.wearables.end() ? known->name.c_str() : worn.model.c_str());
    if (worn.colours.size() > 1) {
      ImGui::SameLine();
      std::string picked = worn.colour;
      ImGui::SetNextItemWidth(-1.0f);
      if (Picker("##colour", worn.colour, picked, [&] { return AsChoices(worn.colours); })) stage.SetWornColour(worn.model, picked);
    }
    if (!worn.why.empty()) ColourText(look::kError, worn.why);
    ImGui::PopID();
  }
  if (!off.empty()) stage.TakeOff(off);
}

void BodyView::DrawWearables(ViewContext& context) {
  ImGui::PushID("wearables");
  Stage& stage = *viewport_.stage();
  SearchBar(find_wearable_, body_.wearables.size(), "accessories");
  if (BeginList("##list")) {
    const float side = ImGui::GetFontSize() * kIconSide;
    std::string_view place;
    for (const Wearable& wearable : body_.wearables) {
      if (!Matches(wearable.name, find_wearable_) && !Matches(wearable.place, find_wearable_)) continue;
      if (place != wearable.place) ImGui::SeparatorText(wearable.place.c_str());
      place = wearable.place;
      ImGui::PushID(wearable.model.c_str());
      const bool on = std::ranges::contains(stage.worn(), wearable.model, &StageWorn::model);
      const ImVec2 at = ImGui::GetCursorScreenPos();
      const bool seen = ImGui::IsRectVisible(ImVec2(side, side));
      if (ImGui::Selectable("##wear", on, ImGuiSelectableFlags_None, ImVec2(0.0f, side))) on ? stage.TakeOff(wearable.model) : stage.Wear(wearable.model);
      ImGui::SetItemTooltip("%s", wearable.model.c_str());
      if (seen) {
        ImDrawList& draw = *ImGui::GetWindowDrawList();
        const Thing* thing = context.files.FindThing(wearable.thing);
        const LibraryItem* icon = thing ? context.files.Find(thing->icon) : nullptr;
        if (const std::optional<Shown> picture = icon ? context.pictures.Get(icon->file) : std::nullopt) DrawPicture(draw, *picture, at, side);
        draw.AddText(ImVec2(at.x + side * 1.3f, at.y + (side - ImGui::GetFontSize()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), wearable.name.c_str());
      }
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  // Below the list, which would move from under the mouse at each one put on.
  DrawWorn();
  ImGui::PopID();
}

void BodyView::DrawHung(ViewContext& context) {
  const std::vector<StagePlace> places = viewport_.stage()->Places();
  std::string_view from;
  for (size_t i = 0; i < hung_.pieces.size(); ++i) {
    const StagePiece& piece = hung_.pieces[i];
    const HungComponent& of = hung_.of[i];
    ImGui::PushID(static_cast<int>(i));
    if (from != of.from) {
      if (i > 0) ImGui::Spacing();
      if (ImGui::TextLink(of.from.c_str())) context.open_asset(of.from);
      from = of.from;
    }
    const float indent = ImGui::GetFontSize() * kIndent * static_cast<float>(of.depth + 1);
    ImGui::Indent(indent);
    int& picked = viewport_.picked().piece;
    if (ImGui::Selectable(of.name.empty() ? "(no name)" : of.name.c_str(), picked == static_cast<int>(i))) picked = picked == static_cast<int>(i) ? -1 : static_cast<int>(i);
    ImGui::SetItemTooltip("%s\nMarks where it is in the picture", of.type.c_str());
    ImGui::Indent(ImGui::GetFontSize());
    if (piece.kind == StagePiece::Kind::kBone) DimText("On the bone " + piece.item);
    else if (piece.kind == StagePiece::Kind::kLight) DimText(std::format("A light that reaches {:g}", piece.range));
    else if (!DrawReference(context, piece.item)) DimText(std::string(NameOf(of.type)) + (piece.item.empty() ? "" : " " + piece.item));
    if (!piece.note.empty()) ColourText(look::kWarning, piece.note);
    if (i < places.size() && !places[i].why.empty()) ColourText(look::kError, places[i].why);
    ImGui::Unindent(ImGui::GetFontSize());
    ImGui::Unindent(indent);
    ImGui::PopID();
  }
}

void BodyView::DrawBones() {
  ImGui::PushID("bones");
  const std::vector<StageBone> bones = viewport_.stage()->Bones();
  std::string& picked = viewport_.picked().bone;
  if (bones.empty()) {
    DimText("Their names come with an animation: play one to see them.");
  } else {
    SearchBar(find_bone_, bones.size(), "bones");
    if (BeginList("##list")) {
      for (size_t i = 0; i < bones.size(); ++i) {
        if (!Matches(bones[i].name, find_bone_)) continue;
        ImGui::PushID(static_cast<int>(i));
        if (PickName(bones[i].name, picked == bones[i].name)) picked = picked == bones[i].name ? std::string() : bones[i].name;
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
  }
  ImGui::PopID();
}

void BodyView::DrawLocators() {
  int& picked = viewport_.picked().locator;
  const std::vector<StageLocator> locators = viewport_.stage()->Locators();
  for (size_t i = 0; i < locators.size(); ++i) {
    ImGui::PushID(static_cast<int>(i));
    if (PickName(locators[i].name, picked == static_cast<int>(i))) picked = picked == static_cast<int>(i) ? -1 : static_cast<int>(i);
    ImGui::PopID();
  }
}

void DrawBeside(const std::function<void()>& picture, const std::function<void()>& about) {
  const float panel = ImGui::GetFontSize() * kPanelWidth;
  if (ImGui::BeginChild("##picture", ImVec2(std::max(ImGui::GetContentRegionAvail().x - panel, panel), 0.0f), ImGuiChildFlags_ResizeX, ImGuiWindowFlags_NoScrollbar)) picture();
  ImGui::EndChild();
  ImGui::SameLine();
  if (ImGui::BeginChild("##about")) about();
  ImGui::EndChild();
}

}  // namespace detip::native::fabric::ui
