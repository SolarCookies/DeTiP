#include "fabric/ui/editor_window.h"

#include <algorithm>
#include <utility>

#include "fabric/names.h"
#include "fabric/ui/look.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr ImVec2 kWindowSize{48.0f, 54.0f};  // in lines of text
constexpr float kLargestShare = 0.85f;       // of the screen's height
// Where the first is, in shares of the screen: beside the folders of the content browser. Each after it is a step further.
constexpr ImVec2 kFirstPlace{0.4f, 0.06f};
constexpr int kSteps = 8;
constexpr const char* kClosePopup = "Not saved###close";

}  // namespace

bool EditorWindow::Begin(const std::string& title) {
  const float line = ImGui::GetTextLineHeight();
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowSize(ImVec2(std::min(kWindowSize.x * line, display.x), std::min(kWindowSize.y * line, display.y * kLargestShare)), ImGuiCond_FirstUseEver);
  static int places = 0;
  if (std::exchange(new_, false)) place_ = static_cast<float>(places++ % kSteps);
  const float step = ImGui::GetFrameHeight() * place_;
  ImGui::SetNextWindowPos(ImVec2(display.x * kFirstPlace.x + step, display.y * kFirstPlace.y + step), ImGuiCond_FirstUseEver);
  if (const float width = std::min(std::exchange(widen_, 0.0f) * line, display.x); width > size_.x) {
    ImGui::SetNextWindowSize(ImVec2(width, size_.y > 0.0f ? size_.y : std::min(kWindowSize.y * line, display.y * kLargestShare)));
    // Further left where it would leave the screen.
    ImGui::SetNextWindowPos(ImVec2(std::max(std::min(size_.x > 0.0f ? at_.x : display.x * kFirstPlace.x + step, display.x - width), 0.0f), size_.x > 0.0f ? at_.y : display.y * kFirstPlace.y + step));
  }
  if (std::exchange(focus_, false)) ImGui::SetNextWindowFocus();
  const ImGuiWindowFlags unsaved = Changed() ? ImGuiWindowFlags_UnsavedDocument : ImGuiWindowFlags_None;
  const bool shown = ImGui::Begin((title + "###edit " + Lower(key())).c_str(), &open_, ImGuiWindowFlags_NoCollapse | unsaved);
  at_ = ImGui::GetWindowPos();
  size_ = ImGui::GetWindowSize();
  return shown;
}

bool EditorWindow::End() {
  bool closed = !open_ && !Changed();
  if (!open_ && !closed) {
    if (!ImGui::IsPopupOpen(kClosePopup)) ImGui::OpenPopup(kClosePopup);
    if (ImGui::BeginPopupModal(kClosePopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
      ImGui::Text("%s has changes that aren't saved.", std::string(key()).c_str());
      const bool save = ColourButton("Save", look::kPrimary);
      ImGui::SameLine();
      const bool discard = ColourButton("Discard", look::kDanger);
      ImGui::SameLine();
      const bool stay = ImGui::Button("Go on editing");
      if (save || discard || stay) ImGui::CloseCurrentPopup();
      closed = discard || (save && Save());
      open_ = (save && !closed) || stay;
      ImGui::EndPopup();
    }
  }
  ImGui::End();
  return !closed;
}

void Editors::Open(std::string_view key, const Make& make) {
  for (auto* list : {&windows_, &opened_}) {
    for (const auto& window : *list) {
      if (Same(window->key(), key)) return window->Focus();
    }
  }
  opened_.push_back(make());
}

void Editors::Draw() {
  for (auto& window : opened_) windows_.push_back(std::move(window));
  opened_.clear();
  std::erase_if(windows_, [](const auto& window) { return !window->Draw(); });
}

bool Editors::Changed() const {
  return std::any_of(windows_.begin(), windows_.end(), [](const auto& window) { return window->Changed(); });
}

void Editors::Close(std::string_view path) {
  for (auto* list : {&windows_, &opened_}) std::erase_if(*list, [path](const auto& window) { return Within(window->key(), path); });
}

void Editors::CloseAll() {
  windows_.clear();
  opened_.clear();
}

}  // namespace detip::native::fabric::ui
