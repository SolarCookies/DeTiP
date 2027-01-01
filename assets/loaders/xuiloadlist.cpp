// The xuiloadlist loader: an XUI load list (aid_xuiloadlist_<name>), installed as content/xuiloadlist/<name>.json by
// the installer's xuiloadlist converter (install/converters/xuiloadlist.cpp, docs/native_install.md 10.4), given
// to the game as the native record ui::uiXuiLoadList_s (game/ui/ui_xui/ui_xui_managers_types.h): its entries in order,
// each its kind and the package or scene it names. The retail game reads no load list; the record is there for a
// reader to come and for tools.
//
// The json's "entries", in order: each {"type": "CacheFile", "package": <name>} or {"type": "Scene", "scene": <name>}.
// An entry of another type, or without the field its type names, is refused, naming its index.

#include <format>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"

namespace detip::native::assets {

namespace {

using ui::uiXuiLoadListEntry_e;

// An entry's kind by its name, and the field holding what it names.
struct EntryKind {
  std::string_view type;
  uiXuiLoadListEntry_e kind;
  std::string_view field;
};
constexpr EntryKind kKinds[] = {
    {"CacheFile", uiXuiLoadListEntry_e::CacheFile, "package"},
    {"Scene", uiXuiLoadListEntry_e::Scene, "scene"},
};

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("entries") || !json["entries"].is_array()) {
    *problem = request.file.string() + " lacks the field \"entries\" a load list needs";
    return false;
  }

  ui::uiXuiLoadList_s list;
  uint32_t bytes = sizeof(list);
  for (const nlohmann::json& entry : json["entries"]) {
    const size_t index = list.entries.size();
    const EntryKind* kind = nullptr;
    for (const EntryKind& candidate : kKinds) {
      if (entry.is_object() && entry.contains("type") && entry["type"].is_string() && entry["type"].get_ref<const std::string&>() == candidate.type) kind = &candidate;
    }
    if (kind == nullptr) {
      *problem = std::format("{}: entry {} lacks a \"type\" this loader knows (CacheFile or Scene)", request.file.string(), index);
      return false;
    }
    const std::string field(kind->field);
    if (!entry.contains(field) || !entry[field].is_string() || entry[field].get_ref<const std::string&>().empty()) {
      *problem = std::format("{}: entry {} ({}) lacks its \"{}\"", request.file.string(), index, kind->type, field);
      return false;
    }
    ui::uiXuiLoadListEntry_s& made = list.entries.emplace_back();
    made.type = kind->kind;
    made.name = entry[field].get<std::string>();
    bytes += static_cast<uint32_t>(sizeof(made) + made.name.size());
  }
  return records::Give(std::move(list), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderXuiloadlist;
const Loader kLoaderXuiloadlist{
    .type = "xuiloadlist",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
