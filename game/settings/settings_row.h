#pragma once

// settings row, native only: a row of the PC settings screen's open page (settings_screen.cpp): one of the settings,
// one of the game's own options, a binding, or a row a page makes of its own (the Budgets page's bars,
// settings_budget_page.h).

#include <string>
#include <string_view>

#include <imgui.h>

namespace detip::native::settings {

class Canvas;
struct Setting;

class Row {
 public:
  virtual ~Row() = default;
  virtual std::string Label() const = 0;
  virtual std::string Value() const = 0;
  virtual std::string Help() const = 0;
  // Whether left and right change it.
  virtual bool Changeable() const = 0;
  // Its value moved a step: 1 for the next, -1 for the one before.
  virtual void Step(int direction) = 0;
  // Its default put back.
  virtual void Reset() = 0;
  // A binding: A listens for a key in place of stepping.
  virtual Setting* Binding() { return nullptr; }
  // The setting it shows, for a row of one (null for the game's options and the pages' own rows).
  virtual const Setting* Source() const { return nullptr; }
  // A row that draws its own value area instead of the LCD, from its label's end (`min`, after LabelWidth) to the row's
  // right: true when it drew it.
  virtual bool DrawsValue(Canvas& canvas, const ImVec2& min, const ImVec2& max, bool focused) { return false; }
  // The width its label takes when it draws its own value (0: up to the LCD).
  virtual float LabelWidth() const { return 0.0f; }
  // What A (or a click) does on it, for the prompt: "Change" steps it on; empty when A does nothing there.
  virtual std::string_view AcceptLabel() const { return "Change"; }
};

}  // namespace detip::native::settings
