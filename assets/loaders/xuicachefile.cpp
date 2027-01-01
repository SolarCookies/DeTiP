// The xuicachefile loader: an XUI package's dependency list (aid_xuicachefile_<package>depends), installed as
// content/xuicachefile/<name>.json by the installer's xuicachefile converter (install/converters/xuicachefile.cpp,
// docs/native_install.md 10.4), given to the game as the native record ui::uiXuiCacheFileList_s
// (game/ui/ui_xui/ui_xui_managers_types.h): the package's files in order, each its type, aid and name. meCacheFiles
// (game/ui/ui_xui/ui_xui_packagemanager.cpp) caches them.
//
// The json's "files", in order: each {"type": "texture" | "asset" | <number>, "file": <asset name or 16 hex digits>}; a
// file given by name is looked up in the install's index for its aid. A file without a type this loader knows or an
// asset the index has is refused, naming it.

#include <format>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::assets {

namespace {

// The number of type 0 ended a list on the console, so no file has it.
constexpr int32_t kTypeEnd = 0;

// A file's type number: the names the converter writes, or a number as it is.
bool FileType(const nlohmann::json& value, int32_t* type) {
  if (value.is_number_integer()) {
    *type = value.get<int32_t>();
    return *type != kTypeEnd;
  }
  if (value == "texture") {
    *type = ui::kXuiPackageFileTexture;
    return true;
  }
  if (value == "asset") {
    *type = ui::kXuiPackageFileAsset;
    return true;
  }
  return false;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("files") || !json["files"].is_array()) {
    *problem = request.file.string() + " lacks the field \"files\" a dependency list needs";
    return false;
  }

  ui::uiXuiCacheFileList_s list;
  for (const nlohmann::json& file : json["files"]) {
    const size_t index = list.files.size();
    ui::uiXuiCacheFile_s& entry = list.files.emplace_back();
    if (!file.is_object() || !file.contains("type") || !FileType(file["type"], &entry.type)) {
      *problem = std::format("{}: file {} lacks a \"type\" this loader knows (texture, asset or a number other than 0)", request.file.string(), index);
      return false;
    }
    uint64_t aid = 0;
    if (!file.contains("file") || !file["file"].is_string() || !records::ParseAid(file["file"].get_ref<const std::string&>(), request.index, &aid)) {
      *problem = std::format("{}: file {} lacks a \"file\" naming an asset of the install or 16 hex digits", request.file.string(), index);
      return false;
    }
    records::StoreAid(entry.aid, aid);
    entry.name = file["file"].get<std::string>();
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list)) + records::BytesOf(list.files);
  return records::Give(std::move(list), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderXuicachefile;
const Loader kLoaderXuicachefile{
    .type = "xuicachefile",
    .load = Load,
};

}  // namespace detip::native::assets
