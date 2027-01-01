#pragma once

// The small pieces every window of the mods' shares.

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "fabric/content/content.h"
#include "fabric/ui/program.h"

namespace detip::native::fabric::ui {

// Text typed into a string, which grows with it. True on every change.
bool InputString(const char* id, std::string& text, const char* hint = nullptr, ImGuiInputTextFlags flags = 0);
bool InputStringMultiline(const char* id, std::string& text, const ImVec2& size);
// Text that may be long: a line that becomes a box of lines once its text wants one, never while it's typed in.
bool InputText(const char* id, std::string& text);

// A button filled with a colour (look.h).
bool ColourButton(const char* label, const ImVec4& colour, const ImVec2& size = {});
// Small text in a colour, wrapped at the window's edge.
void ColourText(const ImVec4& colour, std::string_view text);
void DimText(std::string_view text);

// "feed_on" or "feedOn" as a person reads it: "Feed on". A name that begins with a capital or has a space is left as it is.
std::string Readable(std::string_view name);
// `base`, or `base` with the first number after it that isn't taken: "Field", "Field2".
std::string FreeName(const std::string& base, const std::function<bool(const std::string&)>& taken);
// Whether a text has the search in it, ignoring case.
bool Matches(std::string_view text, std::string_view search);

// A table of two columns, names and fields. After BeginFields each FieldRow starts a row and leaves the cursor in its field,
// as wide as there is room. `among_groups` puts the name in line with those of rows that open.
bool BeginFields(const char* id);
void FieldRow(std::string_view label, std::string_view help = {}, bool among_groups = false);
void EndFields();

// What a list's row, or a value that can go back to its default, was asked to do.
enum class RowAction { kNone, kUp, kDown, kDuplicate, kRemove, kReset };
// Carries it out on element `i` of a list (a vector or a JSON array). True when it did something.
template <typename List>
bool ApplyRowAction(RowAction action, size_t i, List& list) {
  const auto at = list.begin() + static_cast<ptrdiff_t>(i);
  switch (action) {
    case RowAction::kUp: std::iter_swap(at, at - 1); return true;
    case RowAction::kDown: std::iter_swap(at, at + 1); return true;
    case RowAction::kDuplicate: {
      auto copy = *at;
      list.insert(at + 1, std::move(copy));
      return true;
    }
    case RowAction::kRemove: list.erase(at); return true;
    case RowAction::kNone:
    case RowAction::kReset: return false;
  }
  return false;
}

// Picks one of `choices`, asked for as its list opens, with a search at the top of it. A choice shows its label, or its
// value when it has none. True when another was picked.
struct PickerOptions {
  const char* none = nullptr;  // an entry that picks nothing, by the name it has
  bool free = false;           // what is typed in the search may be picked too
  bool plain_button = false;   // only the arrow that opens it
  bool wrong = false;          // what is picked now isn't there: shown as an error
};
using ChoiceSource = std::function<std::vector<content::StringChoice>()>;
bool Picker(const char* id, std::string_view preview, std::string& picked, const ChoiceSource& choices, const PickerOptions& options = {});
std::vector<content::StringChoice> AsChoices(std::vector<std::string> values);

// A picture in a square `side` wide, its shape kept, over a chequered ground that shows what it lets through.
void DrawPicture(ImDrawList& draw, const Shown& picture, const ImVec2& at, float side);

// The line at a window's foot saying what was last done, for a few seconds.
class Status {
 public:
  void Say(std::string text) { Set(std::move(text), false); }
  void Fail(std::string text) { Set(std::move(text), true); }
  void Draw();

 private:
  void Set(std::string text, bool failed);

  std::string text_;
  bool failed_ = false;
  double until_ = 0.0;
};

}  // namespace detip::native::fabric::ui
