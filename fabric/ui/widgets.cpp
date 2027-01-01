#include "fabric/ui/widgets.h"

#include <algorithm>
#include <cctype>
#include <cfloat>

#include <imgui_internal.h>

#include "fabric/names.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

constexpr double kStatusSeconds = 8.0;
// A text longer than this, or of more than one line, is edited in a box of lines.
constexpr size_t kLongText = 70;
constexpr float kLongTextLines = 4.0f;
constexpr float kNameShare = 0.32f;
constexpr int kChequers = 8;
// How wide a list of choices is at least, in letters.
constexpr float kPickerWidth = 22.0f;

// ImGui's text edits in a string: it asks for room as the text grows.
int GrowString(ImGuiInputTextCallbackData* data) {
  if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
    auto* text = static_cast<std::string*>(data->UserData);
    text->resize(static_cast<size_t>(data->BufTextLen));
    data->Buf = text->data();
  }
  return 0;
}

// The list open now, of which there is one at a time.
struct OpenList {
  std::string search;
  std::vector<content::StringChoice> choices;
};
OpenList& TheOpenList() {
  static OpenList list;
  return list;
}

}  // namespace

bool InputString(const char* id, std::string& text, const char* hint, ImGuiInputTextFlags flags) {
  flags |= ImGuiInputTextFlags_CallbackResize;
  if (hint) return ImGui::InputTextWithHint(id, hint, text.data(), text.capacity() + 1, flags, GrowString, &text);
  return ImGui::InputText(id, text.data(), text.capacity() + 1, flags, GrowString, &text);
}

bool InputStringMultiline(const char* id, std::string& text, const ImVec2& size) { return ImGui::InputTextMultiline(id, text.data(), text.capacity() + 1, size, ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_WordWrap, GrowString, &text); }

bool InputText(const char* id, std::string& text) {
  ImGuiStorage* storage = ImGui::GetStateStorage();
  const ImGuiID kept = ImGui::GetID(id) + 1;
  const bool wants_lines = text.size() > kLongText || text.find('\n') != std::string::npos;
  const bool lines = storage->GetBool(kept, wants_lines);
  bool changed;
  if (lines) {
    changed = InputStringMultiline(id, text, ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * kLongTextLines + ImGui::GetStyle().FramePadding.y * 2.0f));
  } else {
    ImGui::SetNextItemWidth(-FLT_MIN);
    changed = InputString(id, text);
  }
  if (!ImGui::IsItemActive()) storage->SetBool(kept, wants_lines);
  return changed;
}

bool ColourButton(const char* label, const ImVec4& colour, const ImVec2& size) {
  const auto shade = [&colour](float scale) { return ImVec4(std::min(colour.x * scale, 1.0f), std::min(colour.y * scale, 1.0f), std::min(colour.z * scale, 1.0f), 1.0f); };
  ImGui::PushStyleColor(ImGuiCol_Button, shade(1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, shade(1.2f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, shade(0.75f));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
  const bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return pressed;
}

void ColourText(const ImVec4& colour, std::string_view text) {
  ImGui::PushStyleColor(ImGuiCol_Text, colour);
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(text.data(), text.data() + text.size());
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
}

void DimText(std::string_view text) { ColourText(ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), text); }

std::string Readable(std::string_view name) {
  const auto upper = [](char c) { return std::isupper(static_cast<unsigned char>(c)) != 0; };
  // A name of the author's own words is as it's meant to be read.
  if (name.empty() || upper(name.front()) || name.contains(' ')) return std::string(name);
  std::string text;
  for (size_t i = 0; i < name.size(); ++i) {
    if (upper(name[i]) && !upper(name[i - 1]) && name[i - 1] != '_') text += ' ';
    text += name[i] == '_' ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(name[i])));
  }
  text.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(text.front())));
  return text;
}

std::string FreeName(const std::string& base, const std::function<bool(const std::string&)>& taken) {
  std::string name = base;
  for (int number = 2; taken(name); ++number) name = base + std::to_string(number);
  return name;
}

bool Matches(std::string_view text, std::string_view search) { return search.empty() || Lower(text).find(Lower(search)) != std::string::npos; }

bool BeginFields(const char* id) {
  if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) return false;
  ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthStretch, kNameShare);
  ImGui::TableSetupColumn("##field", ImGuiTableColumnFlags_WidthStretch, 1.0f - kNameShare);
  return true;
}

void FieldRow(std::string_view label, std::string_view help, bool among_groups) {
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::AlignTextToFramePadding();
  if (among_groups) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetTreeNodeToLabelSpacing());
  ImGui::TextUnformatted(label.data(), label.data() + label.size());
  if (!help.empty()) ImGui::SetItemTooltip("%.*s", static_cast<int>(help.size()), help.data());
  ImGui::TableNextColumn();
  ImGui::SetNextItemWidth(-FLT_MIN);
}

void EndFields() { ImGui::EndTable(); }

bool Picker(const char* id, std::string_view preview, std::string& picked, const ChoiceSource& choices, const PickerOptions& options) {
  if (options.wrong) ImGui::PushStyleColor(ImGuiCol_Text, look::kError);
  const bool open = ImGui::BeginCombo(id, std::string(preview).c_str(), ImGuiComboFlags_HeightLarge | (options.plain_button ? ImGuiComboFlags_NoPreview : 0));
  if (options.wrong) ImGui::PopStyleColor();
  if (!open) return false;
  OpenList& list = TheOpenList();
  if (ImGui::IsWindowAppearing()) {
    list = {.search = {}, .choices = choices()};
    ImGui::SetKeyboardFocusHere();
  }
  ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * kPickerWidth));
  const bool entered = InputString("##search", list.search, options.free ? "Search, or type a value of your own" : "Search", ImGuiInputTextFlags_EnterReturnsTrue);
  bool changed = false;
  const auto pick = [&picked, &changed](const std::string& value) {
    changed = value != picked;
    picked = value;
  };
  if (options.none && list.search.empty() && ImGui::Selectable(options.none, picked.empty())) pick({});
  std::vector<const content::StringChoice*> shown;
  bool exact = false;
  for (const content::StringChoice& choice : list.choices) {
    if (Matches(choice.value, list.search) || Matches(choice.label, list.search)) shown.push_back(&choice);
    exact |= Same(choice.value, list.search);
  }
  if (options.free && !list.search.empty() && !exact && (ImGui::Selectable(("Use \"" + list.search + "\"").c_str()) || entered)) {
    pick(list.search);
    ImGui::CloseCurrentPopup();
  } else if (entered && !shown.empty()) {
    pick(shown.front()->value);
    ImGui::CloseCurrentPopup();
  }
  if (shown.empty()) ImGui::TextDisabled("%s", list.choices.empty() ? "There is none to pick" : "None has that in its name");
  // Only the rows in view are drawn, as a game's list may run to thousands.
  ImGuiListClipper clipper;
  clipper.Begin(static_cast<int>(shown.size()));
  while (clipper.Step()) {
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
      const content::StringChoice& choice = *shown[static_cast<size_t>(i)];
      ImGui::PushID(i);
      if (ImGui::Selectable((choice.label.empty() ? choice.value : choice.label).c_str(), Same(choice.value, picked))) pick(choice.value);
      if (!choice.label.empty() && choice.label != choice.value) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", choice.value.c_str());
      }
      ImGui::PopID();
    }
  }
  ImGui::EndCombo();
  return changed;
}

std::vector<content::StringChoice> AsChoices(std::vector<std::string> values) {
  std::vector<content::StringChoice> choices;
  choices.reserve(values.size());
  for (std::string& value : values) choices.push_back({.value = std::move(value), .label = {}});
  return choices;
}

void DrawPicture(ImDrawList& draw, const Shown& picture, const ImVec2& at, float side) {
  const float scale = side / std::max({picture.size.x, picture.size.y, 1.0f});
  const ImVec2 extent(picture.size.x * scale, picture.size.y * scale);
  const ImVec2 min(at.x + (side - extent.x) * 0.5f, at.y + (side - extent.y) * 0.5f);
  const ImVec2 max(min.x + extent.x, min.y + extent.y);
  ImGui::RenderColorRectWithAlphaCheckerboard(&draw, min, max, IM_COL32(60, 60, 60, 0), 1.0f, side / kChequers, ImVec2(0.0f, 0.0f));
  draw.AddImage(picture.texture, min, max);
}

void Status::Set(std::string text, bool failed) {
  text_ = std::move(text);
  failed_ = failed;
  until_ = ImGui::GetTime() + kStatusSeconds;
}

void Status::Draw() {
  if (text_.empty()) return;
  if (!failed_ && ImGui::GetTime() > until_) {
    text_.clear();
    return;
  }
  ColourText(failed_ ? look::kError : look::kGood, text_);
}

}  // namespace detip::native::fabric::ui
