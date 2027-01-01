// The vincedata loader: a vincedata asset (aid_vincedata_pinata_<name>), installed as content/vincedata/<name>.json by
// the installer's vincedata converter (install/converters/vincedata.cpp, docs/native_install.md 10.4), given to
// the game as the native record of its kind, named by the json's "kind":
//
//   metaFontList  fontcache::fontcacheMetaFontList_s (game/fontcache/fontcache_files_types.h): "fonts", each "id",
//                 "euroabc", "euroabcScale", "eurobitmap", "eaabc", "eaabcScale", "eabitmap" and "offset"; the font
//                 renderer registers them (MetaFontCollection::Init)
//   preCache      fontcache::fontcachePreCacheList_s: "characters", the text whose characters the font renderer puts in
//                 the font cache at boot (appFontCachePreCache)
//   theme         entity::scenecontrol::entitySceneControlPinataChallengesTheme_s (the challenges' types): the package's
//                 metadata ("contentType", "titleId" as 8 hex digits, "titleName", "displayNames", "descriptions",
//                 "dashStyle") and its images ("thumbnail", "titleThumbnail", "guideTile", "wallpapers"), each a PNG
//                 file from the json's folder that must be there; the challenges unlock it (meInstallCompletedRecordsTheme)
//
// Refused, naming it: another kind, a missing field, a value out of its member's range, a font cache asset the install
// does not list, text that is not UTF-8, an image that is not installed.

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/fontcache/fontcache_files_types.h"

namespace detip::native::assets {

namespace {

using entity::scenecontrol::entitySceneControlPinataChallengesTheme_s;
using fontcache::fontcacheMetaFont_s;
using fontcache::fontcacheMetaFontFace_s;
using fontcache::fontcacheMetaFontList_s;
using fontcache::fontcachePreCacheList_s;

// A list of texts of the object being read.
std::vector<std::string> Texts(records::Json& fields, std::string_view where, std::string_view name) {
  std::vector<std::string> texts;
  const nlohmann::json* list = fields.Find(name);
  if (list == nullptr || !list->is_array() || !std::all_of(list->begin(), list->end(), [](const nlohmann::json& text) { return text.is_string(); })) {
    fields.Refuse(std::format("{}: \"{}\" is not a list of texts", where, name));
    return texts;
  }
  for (const nlohmann::json& text : *list) texts.push_back(text.get<std::string>());
  return texts;
}

// A face's ABC and strike bitmap files, which must be font cache assets of the install.
void ReadFace(records::Json& fields, const Index& index, std::string_view where, std::string_view prefix, fontcacheMetaFontFace_s& face) {
  face.abc = fields.Text(std::format("{}abc", prefix));
  fields.Read(std::format("{}abcScale", prefix), face.abcScale);
  face.bitmap = fields.Text(std::format("{}bitmap", prefix));
  for (const std::string* file : {&face.abc, &face.bitmap}) {
    if (!file->empty() && index.FindName(*file) < 0) fields.Refuse(std::format("{}: {} is not an asset of the install", where, *file));
  }
}

bool LoadMetaFontList(records::Json& fields, const nlohmann::json& document, const Index& index, Loaded& out, std::string* problem) {
  fontcacheMetaFontList_s list;
  const nlohmann::json* fonts = fields.List(document, "fonts");
  for (size_t i = 0; fonts != nullptr && i < fonts->size(); ++i) {
    const std::string where = std::format("font {}", i);
    fields.Begin((*fonts)[i], where);
    fontcacheMetaFont_s& font = list.fonts.emplace_back();
    fields.Read("id", font.id);
    ReadFace(fields, index, where, "euro", font.euro);
    ReadFace(fields, index, where, "ea", font.ea);
    fields.Read("offset", font.offset);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list)) + records::BytesOf(list.fonts);
  return fields.Give(std::move(list), bytes, out, problem);
}

bool LoadPreCache(records::Json& fields, Loaded& out, std::string* problem) {
  fontcachePreCacheList_s list;
  const std::string text = fields.Text("characters");
  if (!records::Utf16Of(text, list.characters)) fields.Refuse("\"characters\" is not UTF-8");
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list) + list.characters.size() * sizeof(char16_t));
  return fields.Give(std::move(list), bytes, out, problem);
}

bool LoadTheme(records::Json& fields, const std::filesystem::path& folder, Loaded& out, std::string* problem) {
  entitySceneControlPinataChallengesTheme_s theme;
  fields.Read("contentType", theme.contentType);
  const std::string titleId = fields.Text("titleId");
  const auto parsed = std::from_chars(titleId.data(), titleId.data() + titleId.size(), theme.titleId, 16);
  if (titleId.size() != 8 || parsed.ec != std::errc() || parsed.ptr != titleId.data() + titleId.size()) fields.Refuse(std::format("the theme's \"titleId\", \"{}\", is not 8 hex digits", titleId));
  theme.titleName = fields.Text("titleName");
  theme.displayNames = Texts(fields, "the theme", "displayNames");
  theme.descriptions = Texts(fields, "the theme", "descriptions");
  fields.Read("dashStyle", theme.dashStyle);
  theme.thumbnail = fields.Text("thumbnail");
  theme.titleThumbnail = fields.Text("titleThumbnail");
  theme.guideTile = fields.Text("guideTile");
  theme.wallpapers = Texts(fields, "the theme", "wallpapers");
  std::vector<const std::string*> images = {&theme.thumbnail, &theme.titleThumbnail, &theme.guideTile};
  for (const std::string& wallpaper : theme.wallpapers) images.push_back(&wallpaper);
  for (const std::string* image : images) {
    std::error_code error;
    if (!image->empty() && !std::filesystem::is_regular_file(folder / std::filesystem::path(std::u8string(image->begin(), image->end())), error)) fields.Refuse(std::format("the theme's image {} is not installed", *image));
  }
  return fields.Give(std::move(theme), static_cast<uint32_t>(sizeof(theme)), out, problem);
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  fields.Begin(document, "the asset");
  const std::string kind = fields.Text("kind");
  if (kind == "metaFontList") {
    return LoadMetaFontList(fields, document, request.index, out, problem);
  }
  if (kind == "preCache") {
    return LoadPreCache(fields, out, problem);
  }
  if (kind == "theme") {
    return LoadTheme(fields, request.file.parent_path(), out, problem);
  }
  if (!fields.Clean(problem)) {
    return false;
  }
  *problem = std::format("{}: \"{}\" is not a kind of vincedata (metaFontList, preCache or theme)", request.file.string(), kind);
  return false;
}

}  // namespace

extern const Loader kLoaderVincedata;
const Loader kLoaderVincedata{
    .type = "vincedata",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
