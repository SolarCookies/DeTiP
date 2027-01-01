#pragma once

// The Content tab (docs/native_fabric_ui.md, The content browser): the mods' folders, the things the game is made of and
// its own files on the left, what is in the one picked on the right as tiles, with a search and a filter by kind. An asset
// opens in its editor and one of the game's files in its viewer. Both can be dragged onto a field that takes them, and an
// asset onto a folder to move it.

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/names.h"
#include "fabric/ui/editor_window.h"
#include "fabric/ui/library.h"
#include "fabric/ui/pictures.h"
#include "fabric/ui/program.h"
#include "fabric/ui/thumbnails.h"
#include "fabric/ui/widgets.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

class ContentBrowser {
 public:
  // What opens each of what it shows: an asset by its path, one of the game's files by its name, a thing by its path.
  struct Openers {
    std::function<void(const std::string& path)> asset;
    std::function<void(const std::string& name)> item;
    std::function<void(const std::string& path)> thing;
  };
  ContentBrowser(const Program& program, Workspace& workspace, LibraryFiles& files, Pictures& pictures, Thumbnails& thumbnails, Editors& editors, Openers openers);

  // The tab's contents.
  void Draw();

  // Shows a folder ("MyMod/Garden"), one of the game's files or things with kLibrary or kThings before it, or with an empty
  // path every mod.
  void Navigate(std::string_view folder);
  void Search(std::string text);

  // The game's files and things among the folders. No mod can be made with either name: they aren't valid ones, or are the
  // game's.
  static constexpr std::string_view kLibrary = "Game files";
  static constexpr std::string_view kThings = "Game things";

 private:
  struct Tile {
    std::string path;
    std::string name;
    std::string kind;  // as a person reads it
    bool folder = false;
    std::shared_ptr<const AssetEntry> asset;
    const LibraryItem* item = nullptr;
    const Thing* thing = nullptr;
  };
  // One question at a time, over the window.
  enum class Dialog { kNone, kNewAsset, kNewFolder, kNewMod, kRename, kDelete };

  bool InFiles() const { return Within(folder_, kLibrary); }
  bool InThings() const { return Within(folder_, kThings); }
  // Whether what the folder lists is there; it is asked for when it isn't.
  bool GameReady() { return files_.Ready() && (!InThings() || files_.ThingsReady()); }
  bool InGame() const { return InFiles() || InThings(); }
  // The folder without the name of what it's a folder of.
  std::string_view InsideGame() const { return InsideMod(folder_); }
  // The tiles of the folder, the search and the filter, made again when one of them or the files change.
  void MakeTiles();
  void AddAssetTiles();
  void AddFileTiles();
  void AddThingTiles();
  void AddFolderTiles(const std::vector<std::string>& folders);

  void DrawTree();
  void DrawFolder(const std::string& path);
  void DrawGameFolders(std::string_view root, const std::vector<std::string>& folders, const std::function<bool()>& ready);
  void DrawGameFolder(std::string_view root, const std::vector<std::string>& folders, size_t first);
  bool FolderNode(const std::string& path, std::string_view name, bool leaf, bool open_at_first);
  void DrawBar();
  void DrawBreadcrumb();
  void DrawTiles();
  void DrawTile(const Tile& tile, float width, float height);
  void DrawTilePicture(const Tile& tile, const ImVec2& at, float side);
  void DrawTileMenu(const Tile& tile);
  void DrawFoot();
  void Activate(const Tile& tile);
  // An asset dropped on a folder goes into it.
  void TakeDropped(const std::string& folder);

  void Ask(Dialog dialog, const std::string& path);
  void DrawDialog();
  bool DrawKinds();
  void Finish();
  void Move(const std::string& from, const std::string& to);

  // The picture an asset stands for in a list, or empty: a texture's own, its thumbnail, or the first texture it names.
  std::filesystem::path PictureFile(const AssetEntry& asset) const;
  // The game's model a tile without a picture is shown by: itself, the one a thing has, or the one made of an asset.
  const LibraryItem* ModelOf(const Tile& tile);
  std::optional<Shown> PictureOf(const Tile& tile);

  const Program& program_;
  Workspace& workspace_;
  LibraryFiles& files_;
  Pictures& pictures_;
  Thumbnails& thumbnails_;
  Editors& editors_;
  Openers open_;

  std::string folder_;
  std::string search_;
  bool reveal_ = false;  // the tree still has to open and scroll to the folder shown
  std::string kind_;  // the label of the kind shown, empty for all
  std::string selected_;
  std::vector<Tile> tiles_;
  std::vector<std::string> kinds_;  // the labels there are in the folder
  uint64_t revision_ = 0;
  bool stale_ = true;

  Dialog dialog_ = Dialog::kNone;
  bool open_dialog_ = false;
  std::string about_;     // what the dialog is about: a folder, or an asset
  std::string typed_;     // the name typed into it
  std::string new_kind_;  // the kind of a new asset
  std::string why_;       // why it couldn't be done
  std::vector<std::string> named_by_;
  Status status_;
};

}  // namespace detip::native::fabric::ui
