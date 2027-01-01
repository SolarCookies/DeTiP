#pragma once

// The window of a thing (docs/native_fabric_ui.md, Game things): its picture and names, itself live (body_view.h) with
// what the mods put on it, and the files it's made of.

#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/ui/editor_window.h"
#include "fabric/ui/program.h"
#include "fabric/ui/viewers/body_view.h"
#include "fabric/ui/viewers/viewer.h"

namespace detip::native::fabric::ui {

class ThingWindow : public EditorWindow {
 public:
  ThingWindow(ViewContext context, const Thing& thing);
  static std::string KeyOf(std::string_view path) { return "Things/" + std::string(path); }

  std::string_view key() const override { return key_; }
  bool Changed() const override { return false; }
  bool Save() override { return true; }
  bool Draw() override;

 private:
  // A patch of a mod's that is for the thing as it looks now.
  struct Patch {
    std::string path;
    std::string why;  // why the game doesn't put it on, empty when it does
  };

  void DrawHead();
  void DrawPatches();
  void DrawFiles();
  void HangOn();

  ViewContext context_;
  Thing thing_;
  std::string key_;
  BodyView view_;
  bool has_body_ = false;
  std::vector<Patch> patches_;
  std::set<std::string> left_off_;  // the patches not to be seen, by their paths
  // What hangs on it was found for these, and is found again for others.
  uint64_t revision_ = 0;
  std::string look_;
};

}  // namespace detip::native::fabric::ui
