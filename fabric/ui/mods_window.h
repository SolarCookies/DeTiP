#pragma once

// The Mods tab (docs/native_fabric_ui.md, The list of mods): every mod in the folder with its state and its problems,
// turned on and off and put in order for the next start, and what there is to know of the one picked.

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "fabric/ui/editor_window.h"
#include "fabric/ui/program.h"
#include "fabric/ui/widgets.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

class ModsTab {
 public:
  ModsTab(const Program& program, Workspace& workspace, Editors& editors, std::function<void(const std::string& folder)> show_content, std::function<void(const std::string& path)> open);

  void Draw();
  void Select(std::string folder) { selected_ = std::move(folder); }

 private:
  // What a mod is doing now and what it will at the next start.
  struct State {
    std::string text;
    ImVec4 colour;
    std::string why;  // it couldn't be loaded
  };
  State StateOf(const ModInfo& mod) const;
  // Whether what is turned on isn't what this run of the game has.
  bool Waiting() const;

  void DrawList();
  void DrawMod(const ModInfo& mod);
  void DrawProblems(const ModInfo& mod);
  void DrawSettings(const ModInfo& mod);

  const Program& program_;
  Workspace& workspace_;
  Editors& editors_;
  std::function<void(const std::string& folder)> show_content_;
  std::function<void(const std::string& path)> open_;
  std::string selected_;
};

}  // namespace detip::native::fabric::ui
