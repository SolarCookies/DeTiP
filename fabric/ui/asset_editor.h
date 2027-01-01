#pragma once

// The editor's window of one asset (docs/native_fabric_ui.md, The asset editor): its file as a document with undo and
// redo, a form that draws its kind's fields, what's wrong with it, and saving. A kind without a form of its own has one
// that shows whatever its file holds, so every asset can be opened.
//
// To add an editor for a kind, derive a Form and add it by the kind's name, before the windows are first opened:
//
//   class PatternForm : public Form { bool Draw(...) override; };
//   AddForm("pinata_pattern", [] { return std::make_unique<PatternForm>(); });

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fabric/ui/document.h"
#include "fabric/ui/editor_window.h"
#include "fabric/ui/fields.h"
#include "fabric/ui/widgets.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

// The fields of one kind of asset, in one editor's window.
class Form {
 public:
  virtual ~Form() = default;
  // Draws them, the whole width of the window. `json` is the file's, an object. True when it changed.
  virtual bool Draw(FieldContext& context, const AssetEntry& asset, Json& json) = 0;
  // What's wrong with the asset as it is now, each a line. Asked after each edit.
  virtual std::vector<std::string> Problems(FieldContext& context, const AssetEntry& asset, const Json& json) = 0;
};

using MakeForm = std::function<std::unique_ptr<Form>()>;
// A kind's form ("class", "pinata_pattern"), in place of the one it had.
void AddForm(std::string kind, MakeForm make);
// A new form for a kind: its own, else the one for the game's asset types or the one for anything.
std::unique_ptr<Form> FormFor(std::string_view kind);

// An asset as it is in the game, live beside its form (viewers/asset_view.h).
class LiveView {
 public:
  virtual ~LiveView() = default;
  // The asset as it is edited now, after each change of it.
  virtual void Set(std::shared_ptr<const AssetEntry> asset, const Json& json) = 0;
  // Whether there is anything to see of it. It may take a while to be known.
  virtual bool Seen() = 0;
  // In all the room there is.
  virtual void Draw() = 0;
};

class AssetEditor : public EditorWindow {
 public:
  AssetEditor(Workspace& workspace, Pictures& pictures, std::string path, std::function<void(const std::string& path)> open);

  std::string_view key() const override { return path_; }
  bool Changed() const override { return document_ && document_->Changed(); }
  bool Draw() override;
  bool Save() override;
  // Every row that holds others open, or closed, as it's next drawn.
  void OpenAll(bool open) { context_.open_all = open; }
  // The file as it is edited, null for one that can't be.
  const Json* json() const { return document_ ? &std::as_const(*document_).now() : nullptr; }
  // The asset's file read again, what was changed and not saved forgotten.
  void Reload();
  // What was made of the asset as the game started, as items to look at. `view` is false while the game's files are still being listed.
  void SetMade(std::vector<std::string> items, std::function<bool(const std::string& item)> view);
  void SetLive(std::unique_ptr<LiveView> live);

 private:
  void DrawToolbar();
  void DrawProblems();
  void DrawFile();
  void DrawFields(const std::shared_ptr<const AssetEntry>& asset);
  // The asset as the workspace has it now, null once it's gone.
  std::shared_ptr<const AssetEntry> Entry() const { return workspace_.Find(path_); }

  Workspace& workspace_;
  FieldContext context_;
  std::string path_;
  std::unique_ptr<Form> form_;
  std::unique_ptr<Document> document_;  // null when the file isn't a JSON object
  uint64_t stamp_ = 0;                  // the file as it was read
  std::vector<std::string> problems_;
  Status status_;
  std::vector<std::string> made_;
  std::function<bool(const std::string& item)> view_;
  std::unique_ptr<LiveView> live_;  // null for none
  bool live_seen_ = false;
  bool show_live_ = true;
  bool check_ = true;  // the problems are out of date
  bool show_file_ = false;
};

}  // namespace detip::native::fabric::ui
