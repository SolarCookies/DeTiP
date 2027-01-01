#pragma once

// Looking at one of the game's own files (docs/native_fabric_ui.md, Game files): a window that never changes anything,
// with a viewer for the file's kind. A kind without a viewer of its own is shown by what its file is: a table for a CSV,
// a tree for JSON, and its name and size for the rest.
//
// To add a viewer for a kind, derive a Viewer and add it by the kind's name, before the windows are first opened:
//
//   AddViewer("cutscene", [] { return std::make_unique<CutsceneViewer>(); });

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "fabric/ui/editor_window.h"
#include "fabric/ui/library.h"
#include "fabric/ui/pictures.h"
#include "fabric/ui/program.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

struct ViewContext {
  const Program& program;
  LibraryFiles& files;
  Pictures& pictures;
  Workspace& workspace;
  std::function<void(const std::string& name)> open_item;   // another file, by the game's name for it
  std::function<void(const std::string& path)> open_thing;  // a thing, by its path
  std::function<void(const std::string& path)> open_asset;  // a mod's asset, by its path
  std::function<void(const std::string& text)> search;      // the files with a text in their name
};

class Viewer {
 public:
  virtual ~Viewer() = default;
  // Draws the file, the whole width of the window. The first call starts reading it, on a thread of the viewer's own.
  virtual void Draw(ViewContext& context, const LibraryItem& item) = 0;
};

using MakeViewer = std::function<std::unique_ptr<Viewer>()>;
void AddViewer(std::string kind, MakeViewer make);
std::unique_ptr<Viewer> ViewerFor(const LibraryItem& item);

std::unique_ptr<Viewer> MakeTreeViewer();     // tree_viewer.cpp: JSON
std::unique_ptr<Viewer> MakeTableViewer();    // table_viewer.cpp: CSV
std::unique_ptr<Viewer> MakeTextureViewer();  // texture_viewer.cpp
std::unique_ptr<Viewer> MakeModelViewer();    // model_viewer.cpp: models and animations
std::unique_ptr<Viewer> MakeEffectViewer();   // effect_viewer.cpp
std::unique_ptr<Viewer> MakeSoundViewer();    // sound_viewer.cpp: banks of sounds

// A name a file or a thing holds, as a link: to the file of that name, or for a pattern ("aid_anim_x_*") to all it stands
// for. Plain text for one that names nothing. False when it isn't a link.
bool DrawReference(const ViewContext& context, const std::string& name);

// The window of a file.
class ItemWindow : public EditorWindow {
 public:
  ItemWindow(ViewContext context, const LibraryItem& item);
  static std::string KeyOf(std::string_view name) { return "Game files/" + std::string(name); }

  std::string_view key() const override { return key_; }
  bool Changed() const override { return false; }
  bool Save() override { return true; }
  bool Draw() override;

 private:
  void DrawUses();

  ViewContext context_;
  LibraryItem item_;
  std::string key_;
  std::unique_ptr<Viewer> viewer_;
  bool show_uses_ = false;
};

}  // namespace detip::native::fabric::ui
