#pragma once

// The mods' windows as a whole (docs/native_fabric_ui.md): the main one with the list of mods and the content browser,
// and the editors opened from them. The program makes one when they're first asked for, draws it while it is open, and
// keeps it while it's closed, so what was being edited is there again.
//
//   ModsUi ui(program, mods_folder);
//   if (open) open = ui.Draw(font, text_size);   // between ImGui's NewFrame and Render

#include <filesystem>
#include <string>
#include <string_view>

#include "fabric/ui/content_browser.h"
#include "fabric/ui/editor_window.h"
#include "fabric/ui/mods_window.h"
#include "fabric/ui/pictures.h"
#include "fabric/ui/program.h"
#include "fabric/ui/thumbnails.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

class ModsUi {
 public:
  ModsUi(Program program, std::filesystem::path mods_folder);

  // One frame of the windows. False once the main one was closed; the editors' windows stay for when it's opened again.
  bool Draw(ImFont* font, float text_size);
  // What the last frame spent its time on, in milliseconds: to say what held one up.
  struct Times {
    double pictures = 0.0;
    double main = 0.0;
    double editors = 0.0;
    double thumbnails = 0.0;
    double all() const { return pictures + main + editors + thumbnails; }
  };
  const Times& times() const { return times_; }

  // Shown again after it was closed: the files are read anew.
  void Opened();
  void ShowMods() { tab_ = Tab::kMods; }
  void ShowContent(std::string_view folder);
  void Search(std::string text) { browser_.Search(std::move(text)); }
  // An asset's editor. False when nothing has the path.
  bool Edit(const std::string& path);
  // The viewer of one of the game's files, by its name, and of a thing, by its path. The first time, the list of them is
  // read first, on a thread of its own: false until it's there, and for a name it doesn't have.
  bool View(const std::string& name);
  bool ViewThing(const std::string& path);
  // Whether the lists of the game's files and things are read. They are asked for when they weren't.
  bool GameListed() { return files_.Ready() && files_.ThingsReady(); }
  // Whether an editor has something that isn't saved.
  bool Changed() const { return editors_.Changed(); }
  Workspace& workspace() { return workspace_; }
  Editors& editors() { return editors_; }

 private:
  ViewContext ForViewer();

  // The tab to show next, for one asked for from elsewhere than its own.
  enum class Tab { kNone, kMods, kContent };

  Program program_;
  Workspace workspace_;
  Pictures pictures_;
  Thumbnails thumbnails_;
  LibraryFiles files_;
  Editors editors_;
  ContentBrowser browser_;
  ModsTab mods_;
  Tab tab_ = Tab::kNone;
  Times times_;
};

}  // namespace detip::native::fabric::ui
