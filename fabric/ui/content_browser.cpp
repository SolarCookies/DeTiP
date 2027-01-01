#include "fabric/ui/content_browser.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <set>
#include <utility>

#include "fabric/content/assets.h"
#include "fabric/content/game_assets.h"
#include "fabric/names.h"
#include "fabric/ui/asset_editor.h"
#include "fabric/ui/fields.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

using content::AssetKind;

constexpr float kTreeLines = 15.0f;     // the tree's width, in lines of text
constexpr float kTileLines = 7.0f;      // a tile's width
constexpr float kBarHeight = 3.0f;      // the line of its kind's colour under a tile's picture
constexpr int kNameWords = 4;           // the words of a path a file found by a search is named by
constexpr float kFolderShade = 0.55f;
constexpr ImVec4 kFolderColour{0.95f, 0.75f, 0.35f, 1.0f};
constexpr const char* kDialogPopup = "###dialog";
constexpr std::string_view kTextureKind = "texture";  // the game's files that are pictures

// The kinds a new asset can be: its "asset", its label and what it is.
struct NewKind {
  std::string kind;
  std::string label;
  std::string help;
};

const std::vector<NewKind>& NewKinds() {
  static const std::vector<NewKind> kinds = [] {
    std::vector<NewKind> list = {{"class", "Class", "Something with properties: an avatar, a component, or data of your own"}, {"enum", "Enum", "A value that is one of a few names"}, {"struct", "Struct", "A set of fields"},
        {"table", "Data table", "Rows of one struct, each under a name"}, {"texture", "Texture", "A picture"}, {"mesh", "Mesh", "A 3D model"}, {"material", "Material", "How a surface looks"},
        {"map_edit", "Map edit", "Things placed in one of the game's worlds, or changed there"}, {"world", "World", "A world of your own"}, {"avatar_patch", "Avatar patch", "Components put on the game's own objects"},
        {"language", "Game texts", "The game's own texts in your words"}};
    for (const auto& type : content::AssetTypes()) list.push_back({type->kind, type->label, type->help});
    return list;
  }();
  return kinds;
}

// What a new asset's file says besides its kind, so it is whole as it's made.
Json NewAsset(const std::string& kind) {
  Json json{{"asset", kind}};
  if (kind == "class") json["parent"] = content::kObjectClass;
  if (kind == "enum") json["values"] = Json::array({Json{{"name", "Value"}}});
  if (kind == "struct") json["fields"] = Json::array();
  if (kind == "table") json["rows"] = Json::array();
  if (kind == "world") json["base"] = "";
  return json;
}

// A name cut to fit, on up to two lines, broken where a name has a place to.
std::string Fitted(const std::string& text, float width) {
  if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
  std::string cut = text;
  while (!cut.empty() && ImGui::CalcTextSize((cut + "...").c_str()).x > width) cut.pop_back();
  return cut + "...";
}

std::pair<std::string, std::string> TwoLines(const std::string& text, float width) {
  if (ImGui::CalcTextSize(text.c_str()).x <= width) return {text, {}};
  size_t fit = 1;
  while (fit < text.size() && ImGui::CalcTextSize(text.c_str(), text.c_str() + fit + 1).x <= width) ++fit;
  const size_t gap = text.find_last_of("_ ", fit - 1);
  const size_t cut = gap == std::string::npos || gap == 0 ? fit : gap + 1;
  return {text.substr(0, cut), Fitted(text.substr(cut), width)};
}

// The last words of a path, for what is listed away from its folder: "icon_actor_animal_133" says more than "133".
std::string LongName(std::string_view path) {
  size_t from = path.size();
  for (int words = 0; words < kNameWords && from != std::string_view::npos && from != 0; ++words) from = path.rfind('/', from - 1);
  std::string name(from == std::string_view::npos ? path : path.substr(from == 0 ? 0 : from + 1));
  std::replace(name.begin(), name.end(), '/', '_');
  return name;
}

ImU32 Shade(const ImVec4& colour, float light) { return ImGui::GetColorU32(ImVec4(colour.x * light, colour.y * light, colour.z * light, 1.0f)); }

}  // namespace

ContentBrowser::ContentBrowser(const Program& program, Workspace& workspace, LibraryFiles& files, Pictures& pictures, Thumbnails& thumbnails, Editors& editors, Openers openers)
    : program_(program), workspace_(workspace), files_(files), pictures_(pictures), thumbnails_(thumbnails), editors_(editors), open_(std::move(openers)) {}

void ContentBrowser::Navigate(std::string_view folder) {
  folder_ = folder;
  reveal_ = true;
  kind_.clear();
  stale_ = true;
}

void ContentBrowser::Search(std::string text) {
  search_ = std::move(text);
  stale_ = true;
}

// The tiles.

void ContentBrowser::MakeTiles() {
  if (InGame() && !GameReady()) {
    tiles_.clear();
    stale_ = true;
    return;
  }
  if (!stale_ && revision_ == workspace_.revision()) return;
  stale_ = false;
  revision_ = workspace_.revision();
  // A folder that went leaves the nearest one above it that is there.
  while (!InGame() && !folder_.empty() && !workspace_.FindFolder(folder_)) folder_ = folder_.find('/') == std::string::npos ? std::string() : std::string(FolderOf(folder_));
  tiles_.clear();
  kinds_.clear();
  if (InFiles()) AddFileTiles();
  else if (InThings()) AddThingTiles();
  else AddAssetTiles();
}

void ContentBrowser::AddAssetTiles() {
  // A search looks through every folder below this one, and a filter does too.
  const bool deep = !search_.empty() || !kind_.empty();
  if (!deep) {
    std::vector<std::string> folders;
    if (const FolderEntry* folder = workspace_.FindFolder(folder_)) folders = folder->folders;
    if (folder_.empty()) {
      for (const ModInfo& mod : workspace_.mods().mods()) folders.push_back(mod.folder);
      std::sort(folders.begin(), folders.end(), [](const std::string& a, const std::string& b) { return Lower(a) < Lower(b); });
    }
    for (const std::string& path : folders) tiles_.push_back({.path = path, .name = std::string(NameOf(path)), .kind = folder_.empty() ? "Mod" : "Folder", .folder = true});
  }
  std::set<std::string> kinds;
  for (const auto& asset : workspace_.assets()) {
    if (!folder_.empty() && !Within(asset->path, folder_)) continue;
    kinds.insert(asset->label);
    if (!deep && !Same(FolderOf(asset->path), folder_)) continue;
    if (!kind_.empty() && asset->label != kind_) continue;
    if (Matches(asset->path, search_)) tiles_.push_back({.path = asset->path, .name = asset->name, .kind = asset->label, .asset = asset});
  }
  kinds_.assign(kinds.begin(), kinds.end());
}

void ContentBrowser::AddFolderTiles(const std::vector<std::string>& folders) {
  const std::string_view inside = InsideGame();
  const std::string root(ModOf(folder_));
  for (const std::string& path : folders) {
    const bool top = path.find('/') == std::string::npos;
    if (inside.empty() ? top : !top && Same(FolderOf(path), inside)) tiles_.push_back({.path = root + "/" + path, .name = std::string(NameOf(path)), .kind = "Folder", .folder = true});
  }
}

void ContentBrowser::AddFileTiles() {
  const std::string_view inside = InsideGame();
  const bool deep = !search_.empty() || !kind_.empty();
  if (!deep) AddFolderTiles(files_.item_folders());
  std::set<std::string> kinds;
  for (const LibraryItem& item : files_.items()) {
    if (!inside.empty() && !Within(item.path, inside)) continue;
    kinds.insert(item.kind);
    if (!deep && !Same(FolderOf(item.path), inside)) continue;
    if (!kind_.empty() && item.kind != kind_) continue;
    if (Matches(item.name, search_)) tiles_.push_back({.path = item.path, .name = deep ? LongName(item.path) : std::string(NameOf(item.path)), .kind = item.kind, .item = &item});
  }
  kinds_.assign(kinds.begin(), kinds.end());
}

void ContentBrowser::AddThingTiles() {
  const std::string_view inside = InsideGame();
  if (search_.empty()) AddFolderTiles(files_.thing_folders());
  for (const Thing& thing : files_.things()) {
    if (!inside.empty() && !Within(thing.path, inside)) continue;
    if (search_.empty() && !Same(FolderOf(thing.path), inside)) continue;
    if (Matches(thing.name, search_) || Matches(thing.key, search_)) tiles_.push_back({.path = thing.path, .name = thing.name, .kind = std::string(FolderOf(thing.path)), .thing = &thing});
  }
}

std::filesystem::path ContentBrowser::PictureFile(const AssetEntry& asset) const {
  if (asset.built_in == AssetKind::kTexture) return asset.file;
  if (!asset.json) return {};
  const auto named = [this](const std::string& path) -> std::filesystem::path {
    const auto texture = path.empty() ? nullptr : workspace_.Find(path);
    return texture && texture->built_in == AssetKind::kTexture ? texture->file : std::filesystem::path();
  };
  const std::string key(content::kThumbnailField);
  if (std::filesystem::path file = named(TextMember(*asset.json, key)); !file.empty()) return file;
  if (const Json* defaults = FindMember(*asset.json, "defaults")) return named(TextMember(*defaults, key));
  if (const auto type = content::FindAssetTypeByKind(asset.kind)) {
    for (const content::AssetField& field : type->fields) {
      const bool texture = field.property.type.type == content::PropertyType::kAsset && Same(field.property.type.of, kTextureClass);
      if (std::filesystem::path file = texture ? named(TextMember(*asset.json, field.name())) : std::filesystem::path(); !file.empty()) return file;
    }
  }
  return {};
}

// Drawing.

void ContentBrowser::Draw() {
  MakeTiles();
  const float foot = ImGui::GetTextLineHeightWithSpacing();
  if (ImGui::BeginChild("##tree", ImVec2(ImGui::GetTextLineHeight() * kTreeLines, -foot), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders)) DrawTree();
  ImGui::EndChild();
  ImGui::SameLine();
  if (ImGui::BeginChild("##folder", ImVec2(0.0f, -foot))) {
    DrawBar();
    if (ImGui::BeginChild("##tiles")) DrawTiles();
    ImGui::EndChild();
  }
  ImGui::EndChild();
  DrawFoot();
  DrawDialog();
}

bool ContentBrowser::FolderNode(const std::string& path, std::string_view name, bool leaf, bool open_at_first) {
  const bool shown = Same(path, folder_);
  const ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | (leaf ? ImGuiTreeNodeFlags_Leaf : 0) | (shown ? ImGuiTreeNodeFlags_Selected : 0) | (open_at_first ? ImGuiTreeNodeFlags_DefaultOpen : 0);
  if (reveal_ && !shown && (path.empty() ? !InGame() : Within(folder_, path))) ImGui::SetNextItemOpen(true);
  const bool open = ImGui::TreeNodeEx(("folder " + path).c_str(), flags, "%.*s", static_cast<int>(name.size()), name.data());
  if (shown && std::exchange(reveal_, false) && !ImGui::IsItemVisible()) ImGui::SetScrollHereY();
  if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) Navigate(path);
  return open;
}

void ContentBrowser::DrawTree() {
  if (FolderNode("", "Mods", false, true)) {
    for (const ModInfo& mod : workspace_.mods().mods()) DrawFolder(mod.folder);
    ImGui::TreePop();
  }
  if (!files_.There()) return;
  // Asked for by their node being open, not by being listed.
  DrawGameFolders(kThings, files_.thing_folders(), [this] { return files_.ThingsReady(); });
  DrawGameFolders(kLibrary, files_.item_folders(), [this] { return files_.Ready(); });
}

void ContentBrowser::DrawGameFolders(std::string_view root, const std::vector<std::string>& folders, const std::function<bool()>& ready) {
  if (!FolderNode(std::string(root), root, false, false)) return;
  if (!ready()) DimText("Reading...");
  for (size_t i = 0; i < folders.size(); ++i) {
    if (folders[i].find('/') == std::string::npos) DrawGameFolder(root, folders, i);
  }
  ImGui::TreePop();
}

void ContentBrowser::DrawFolder(const std::string& path) {
  const FolderEntry* folder = workspace_.FindFolder(path);
  if (!folder) return;
  const bool open = FolderNode(path, NameOf(path), folder->folders.empty(), false);
  TakeDropped(path);
  if (!open) return;
  const std::vector<std::string> inside = folder->folders;
  for (const std::string& inner : inside) DrawFolder(inner);
  ImGui::TreePop();
}

void ContentBrowser::DrawGameFolder(std::string_view root, const std::vector<std::string>& folders, size_t first) {
  // The folders are sorted, so those inside one start at the first that is not before its path and a slash.
  const std::string& path = folders[first];
  const auto inside = std::lower_bound(folders.begin(), folders.end(), path + "/");
  if (!FolderNode(std::string(root) + "/" + path, NameOf(path), inside == folders.end() || !inside->starts_with(path + "/"), false)) return;
  for (auto at = inside; at != folders.end() && at->starts_with(path + "/"); ++at) {
    if (at->find('/', path.size() + 1) == std::string::npos) DrawGameFolder(root, folders, static_cast<size_t>(at - folders.begin()));
  }
  ImGui::TreePop();
}

void ContentBrowser::DrawBreadcrumb() {
  const std::string shown = folder_;
  if (ImGui::Button("Mods")) Navigate("");
  size_t end = 0;
  while (!shown.empty() && end != std::string::npos) {
    end = shown.find('/', end + 1);
    const std::string path = shown.substr(0, end);
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::TextDisabled(">");
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::PushID(path.c_str());
    if (ImGui::Button(std::string(NameOf(path)).c_str())) Navigate(path);
    ImGui::PopID();
  }
}

void ContentBrowser::DrawBar() {
  DrawBreadcrumb();
  if (!InGame()) {
    if (folder_.empty()) {
      if (ColourButton("New mod", look::kCreate)) Ask(Dialog::kNewMod, {});
    } else {
      if (ColourButton("New asset", look::kCreate)) Ask(Dialog::kNewAsset, folder_);
      ImGui::SameLine();
      if (ImGui::Button("New folder")) Ask(Dialog::kNewFolder, folder_);
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) {
      workspace_.Refresh();
      pictures_.Refresh();
    }
    ImGui::SetItemTooltip("Read the mods folder again, after something else changed it");
    ImGui::SameLine();
  }
  const float kinds_width = ImGui::GetFontSize() * 10.0f;
  ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - kinds_width - ImGui::GetStyle().ItemSpacing.x, ImGui::GetFontSize() * 6.0f));
  if (InputString("##search", search_, folder_.empty() ? "Search every mod" : ("Search in " + std::string(NameOf(folder_))).c_str())) stale_ = true;
  ImGui::SameLine();
  ImGui::SetNextItemWidth(-FLT_MIN);
  if (ImGui::BeginCombo("##kind", kind_.empty() ? "Every kind" : kind_.c_str(), ImGuiComboFlags_HeightLarge)) {
    std::string picked = kind_;
    if (ImGui::Selectable("Every kind", kind_.empty())) picked.clear();
    for (const std::string& kind : kinds_) {
      if (ImGui::Selectable(kind.c_str(), kind == kind_)) picked = kind;
    }
    if (picked != kind_) {
      kind_ = picked;
      stale_ = true;
    }
    ImGui::EndCombo();
  }
  ImGui::Separator();
}

void ContentBrowser::DrawTiles() {
  if (InGame() && !GameReady()) return DimText("Reading what the game has...");
  if (tiles_.empty()) DimText(!search_.empty() && InFiles() ? "No file has that in its name. The names the player knows are in Game things." : !search_.empty() || !kind_.empty() ? "Nothing here has that." : InGame() ? "Nothing of the game's was found." : folder_.empty() ? "There are no mods yet. New mod makes one." : "This folder is empty. New asset puts something in it.");
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const float width = ImGui::GetTextLineHeight() * kTileLines;
  const float height = width + kBarHeight + ImGui::GetTextLineHeight() * 3.0f + ImGui::GetStyle().FramePadding.y * 2.0f;
  const int columns = std::max(static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (width + gap)), 1);
  // Only the rows in view, as a folder of the game's has thousands.
  ImGuiListClipper clipper;
  clipper.Begin(static_cast<int>((tiles_.size() + static_cast<size_t>(columns) - 1) / static_cast<size_t>(columns)), height + ImGui::GetStyle().ItemSpacing.y);
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      for (int column = 0; column < columns; ++column) {
        const size_t i = static_cast<size_t>(row * columns + column);
        if (i >= tiles_.size()) break;
        if (column > 0) ImGui::SameLine();
        ImGui::PushID(static_cast<int>(i));
        // A copy: opening its menu's Delete may make the tiles anew.
        DrawTile(Tile(tiles_[i]), width, height);
        ImGui::PopID();
      }
    }
  }
  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered()) selected_.clear();
}

void ContentBrowser::DrawTile(const Tile& tile, float width, float height) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::InvisibleButton("##tile", ImVec2(width, height));
  const bool hovered = ImGui::IsItemHovered();
  const bool selected = selected_ == tile.path;
  if (ImGui::IsItemClicked() || ImGui::IsItemClicked(ImGuiMouseButton_Right)) selected_ = tile.path;
  const bool activated = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
  if ((tile.asset || tile.item) && ImGui::BeginDragDropSource()) {
    const std::string& text = tile.item ? tile.item->name : tile.path;
    ImGui::SetDragDropPayload(tile.item ? kLibraryPayload : kAssetPayload, text.data(), text.size());
    ImGui::TextUnformatted(text.c_str());
    ImGui::EndDragDropSource();
  }
  if (tile.folder && !InGame()) TakeDropped(tile.path);
  ImGui::SetItemTooltip("%s\n%s%s%s", tile.item ? tile.item->name.c_str() : tile.thing ? tile.thing->key.c_str() : tile.path.c_str(), tile.kind.c_str(), tile.asset && !tile.asset->problem.empty() ? "\n" : "", tile.asset ? tile.asset->problem.c_str() : "");
  DrawTileMenu(tile);

  ImDrawList& draw = *ImGui::GetWindowDrawList();
  const ImVec2 end(at.x + width, at.y + height);
  const float rounding = ImGui::GetStyle().FrameRounding;
  draw.AddRectFilled(at, end, ImGui::GetColorU32(selected ? ImGuiCol_Header : hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), rounding);
  draw.PushClipRect(at, end, true);
  DrawTilePicture(tile, at, width);
  const ImVec4 colour = tile.folder ? kFolderColour : look::KindColour(tile.kind);
  draw.AddRectFilled(ImVec2(at.x, at.y + width), ImVec2(end.x, at.y + width + kBarHeight), ImGui::GetColorU32(colour));
  const ImVec2 pad = ImGui::GetStyle().FramePadding;
  const auto [first, second] = TwoLines(tile.name, width - pad.x * 2.0f);
  ImVec2 pen(at.x + pad.x, at.y + width + kBarHeight + pad.y);
  const bool broken = tile.asset && !tile.asset->problem.empty();
  draw.AddText(pen, broken ? ImGui::GetColorU32(look::kError) : ImGui::GetColorU32(ImGuiCol_Text), first.c_str());
  pen.y += ImGui::GetTextLineHeight();
  draw.AddText(pen, ImGui::GetColorU32(ImGuiCol_Text), second.c_str());
  pen.y += ImGui::GetTextLineHeight();
  draw.AddText(pen, ImGui::GetColorU32(ImGuiCol_TextDisabled), Fitted(tile.kind, width - pad.x * 2.0f).c_str());
  draw.PopClipRect();
  draw.AddRect(at, end, ImGui::GetColorU32(selected ? ImGuiCol_NavCursor : ImGuiCol_Border), rounding);
  if (activated) Activate(tile);
}

const LibraryItem* ContentBrowser::ModelOf(const Tile& tile) {
  if (tile.item) return Thumbnails::Has(tile.item->kind) ? tile.item : nullptr;
  if (tile.thing) {
    for (const Thing::Part& part : tile.thing->parts) {
      if (const LibraryItem* item = files_.Find(part.item); item && Thumbnails::Has(item->kind)) return item;
    }
  }
  if (!tile.asset || !program_.library) return nullptr;
  const std::vector<std::string> made = program_.library->MadeOf(tile.path);
  return !made.empty() && files_.Ready() ? files_.Find(made.front()) : nullptr;
}

std::optional<Shown> ContentBrowser::PictureOf(const Tile& tile) {
  if (tile.asset) {
    if (const std::filesystem::path file = PictureFile(*tile.asset); !file.empty()) return pictures_.OfTexture(file);
  }
  const LibraryItem* shown = tile.thing ? files_.Find(tile.thing->icon) : tile.item;
  if (shown && shown->kind == kTextureKind) return pictures_.Get(shown->file);
  const LibraryItem* model = ModelOf(tile);
  return model ? thumbnails_.Get(*model) : std::nullopt;
}

void ContentBrowser::DrawTilePicture(const Tile& tile, const ImVec2& at, float side) {
  ImDrawList& draw = *ImGui::GetWindowDrawList();
  if (const std::optional<Shown> picture = PictureOf(tile)) return DrawPicture(draw, *picture, at, side);
  if (tile.folder) {
    const float edge = side * 0.22f;
    const float tab = side * 0.09f;
    draw.AddRectFilled(ImVec2(at.x + edge, at.y + edge), ImVec2(at.x + side * 0.5f, at.y + edge + tab * 2.0f), Shade(kFolderColour, kFolderShade), tab * 0.5f);
    draw.AddRectFilled(ImVec2(at.x + edge, at.y + edge + tab), ImVec2(at.x + side - edge, at.y + side - edge), Shade(kFolderColour, 0.8f), tab * 0.5f);
    return;
  }
  // The first letters of its kind, in its kind's colour, till it has a picture.
  const ImVec4 colour = look::KindColour(tile.kind);
  const std::string mark = tile.kind.substr(0, 2);
  const float size = side * 0.38f;
  const ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, mark.c_str());
  draw.AddRectFilled(at, ImVec2(at.x + side, at.y + side), Shade(colour, 0.18f));
  draw.AddText(ImGui::GetFont(), size, ImVec2(at.x + (side - extent.x) * 0.5f, at.y + (side - extent.y) * 0.5f), ImGui::GetColorU32(colour), mark.c_str());
}

void ContentBrowser::DrawTileMenu(const Tile& tile) {
  if (!ImGui::BeginPopupContextItem("menu")) return;
  if (ImGui::MenuItem("Open")) Activate(tile);
  if (tile.item && ImGui::MenuItem("Copy its name")) ImGui::SetClipboardText(tile.item->name.c_str());
  if (tile.item && Thumbnails::Has(tile.item->kind) && ImGui::MenuItem("Take its picture again")) thumbnails_.MakeAgain(*tile.item);
  if (tile.thing && ImGui::MenuItem("Copy its name for mods")) ImGui::SetClipboardText(tile.thing->key.c_str());
  if (!InGame()) {
    if (tile.asset && ImGui::MenuItem("Copy its path")) ImGui::SetClipboardText(tile.path.c_str());
    if (tile.asset && ImGui::MenuItem("Duplicate", nullptr, false, tile.asset->json != nullptr)) {
      std::string copy;
      std::string why;
      if (workspace_.Duplicate(tile.path, &copy, &why)) selected_ = copy;
      else status_.Fail(why);
    }
    if (!InsideMod(tile.path).empty()) {
      if (ImGui::MenuItem("Rename or move")) Ask(Dialog::kRename, tile.path);
      if (ImGui::MenuItem("Delete")) Ask(Dialog::kDelete, tile.path);
    }
    if (program_.show_folder && ImGui::MenuItem("Show in the file manager")) program_.show_folder(tile.folder ? workspace_.FolderOnDisk(tile.path) : tile.asset->file.parent_path());
  }
  ImGui::EndPopup();
}

void ContentBrowser::Activate(const Tile& tile) {
  if (tile.folder) Navigate(tile.path);
  else if (tile.asset) open_.asset(tile.path);
  else if (tile.item) open_.item(tile.item->name);
  else if (tile.thing) open_.thing(tile.thing->path);
}

void ContentBrowser::DrawFoot() {
  ImGui::TextDisabled("%zu shown%s", tiles_.size(), InFiles() ? ". The game's own files: drag one onto a text field to have its name there" : "");
  ImGui::SameLine();
  status_.Draw();
}

// Changes.

void ContentBrowser::TakeDropped(const std::string& folder) {
  std::string path;
  const auto takes = [&folder](const std::string& dropped) { return Same(ModOf(dropped), ModOf(folder)) && !Same(FolderOf(dropped), folder); };
  if (Dropped(kAssetPayload, takes, path)) Move(path, folder + "/" + std::string(NameOf(path)));
}

void ContentBrowser::Move(const std::string& from, const std::string& to) {
  // The files naming it are written too, so an editor with older text open would bring the old name back.
  if (editors_.Changed()) {
    why_ = "Save or close the editors with changes first: assets that name it are changed as well";
    status_.Fail(why_);
    return;
  }
  why_.clear();
  if (!workspace_.Rename(from, to, &why_)) return status_.Fail(why_);
  std::vector<std::string> open;
  for (const auto& window : editors_.windows()) open.emplace_back(window->key());
  // Every editor reads its file again, the ones of what moved under its new path.
  for (const std::string& path : open) {
    if (workspace_.Find(path) || Within(path, from)) editors_.Close(path);
    if (workspace_.Find(path)) open_.asset(path);
    else if (Within(path, from) && workspace_.Find(to + path.substr(from.size()))) open_.asset(to + path.substr(from.size()));
  }
  selected_ = to;
  status_.Say("It is " + to + " now");
}

void ContentBrowser::Ask(Dialog dialog, const std::string& path) {
  dialog_ = dialog;
  open_dialog_ = true;
  about_ = path;
  why_.clear();
  typed_ = dialog == Dialog::kRename ? std::string(InsideMod(path)) : std::string();
  named_by_ = dialog == Dialog::kRename || dialog == Dialog::kDelete ? workspace_.NamedBy(path) : std::vector<std::string>();
}

bool ContentBrowser::DrawKinds() {
  bool picked = false;
  if (ImGui::BeginChild("##kinds", ImVec2(ImGui::GetFontSize() * 34.0f, ImGui::GetTextLineHeightWithSpacing() * 14.0f), ImGuiChildFlags_Borders)) {
    for (const NewKind& kind : NewKinds()) {
      ImGui::PushStyleColor(ImGuiCol_Text, look::KindColour(kind.label));
      if (ImGui::Selectable(kind.label.c_str(), kind.kind == new_kind_, ImGuiSelectableFlags_NoAutoClosePopups)) {
        new_kind_ = kind.kind;
        picked = true;
      }
      ImGui::PopStyleColor();
      if (!kind.help.empty()) ImGui::SetItemTooltip("%s", kind.help.c_str());
    }
  }
  ImGui::EndChild();
  return picked;
}

void ContentBrowser::DrawDialog() {
  if (std::exchange(open_dialog_, false)) ImGui::OpenPopup(kDialogPopup);
  struct Words {
    const char* title;
    const char* does;
  };
  static constexpr Words kWords[] = {{"", ""}, {"New asset", "Create"}, {"New folder", "Create"}, {"New mod", "Create"}, {"Rename or move", "Rename"}, {"Delete", "Delete"}};
  const Words& words = kWords[static_cast<size_t>(dialog_)];
  if (!ImGui::BeginPopupModal((std::string(words.title) + kDialogPopup).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
  if (!about_.empty()) ImGui::TextUnformatted(dialog_ == Dialog::kDelete || dialog_ == Dialog::kRename ? about_.c_str() : ("In " + about_).c_str());
  bool entered = false;
  if (dialog_ == Dialog::kNewAsset) DrawKinds();
  if (dialog_ != Dialog::kDelete) {
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 34.0f);
    entered = InputString("##name", typed_, dialog_ == Dialog::kRename ? "Folder/Name in the mod" : "Name", ImGuiInputTextFlags_EnterReturnsTrue);
  }
  if (!named_by_.empty()) {
    ColourText(look::kWarning, dialog_ == Dialog::kDelete ? "These name it, and will name nothing:" : "These name it, and will name it by its new path:");
    for (size_t i = 0; i < std::min<size_t>(named_by_.size(), 8); ++i) ImGui::BulletText("%s", named_by_[i].c_str());
    if (named_by_.size() > 8) ImGui::TextDisabled("and %zu more", named_by_.size() - 8);
  }
  if (dialog_ == Dialog::kDelete) DimText("It goes to the .trash folder of the mods folder, with the files beside it.");
  if (!why_.empty()) ColourText(look::kError, why_);
  const bool ready = dialog_ == Dialog::kDelete || (!typed_.empty() && (dialog_ != Dialog::kNewAsset || !new_kind_.empty()));
  ImGui::BeginDisabled(!ready);
  if (ColourButton(words.does, dialog_ == Dialog::kDelete ? look::kDanger : look::kPrimary) || (entered && ready)) Finish();
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button("Cancel")) dialog_ = Dialog::kNone;
  if (dialog_ == Dialog::kNone) ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}

void ContentBrowser::Finish() {
  why_.clear();
  const std::string path = about_ + "/" + typed_;
  switch (dialog_) {
    case Dialog::kNewAsset:
      if (workspace_.Create(path, NewAsset(new_kind_), &why_)) {
        selected_ = path;
        open_.asset(path);
      }
      break;
    case Dialog::kNewFolder:
      if (workspace_.CreateFolder(path, &why_)) Navigate(path);
      break;
    case Dialog::kNewMod:
      if (workspace_.CreateMod(typed_, &why_)) Navigate(typed_);
      break;
    case Dialog::kRename: Move(about_, std::string(ModOf(about_)) + "/" + typed_); break;
    case Dialog::kDelete:
      if (workspace_.Delete(about_, &why_)) {
        editors_.Close(about_);
        status_.Say(about_ + " is in the .trash folder");
      }
      break;
    case Dialog::kNone: break;
  }
  if (why_.empty()) dialog_ = Dialog::kNone;
}

}  // namespace detip::native::fabric::ui
