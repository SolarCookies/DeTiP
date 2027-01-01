// The uimenuitems loader: a UI menu items asset (aid_uimenuitems_<name>), installed as content/uimenuitems/<name>.json
// by the installer's uimenuitems converter (install/converters/uimenuitems.cpp, docs/native_install.md 10.4),
// given to the game as the native record db::dbUIMenuItems_s (game/db/db_types.h): its items in order, each its kind
// and its kind's members by the beta PDB's names. The shops' lists (uiGameShopUnlockablesManagerInstCreateUnlockedList)
// and the avatar info tabs (AvatarInfo::_MeUpdateInterfaceWithItems) read it.
//
// The json's "items", in order: each {"itemEnum": <kind name>, <its members>}. The members a kind needs:
//
//   PinataShopItem, PinataShopIgnoreItem   tagDb
//   PinataShopClass                        tagClass
//   PinataTinkerTicket, PinataHunterService type
//   PinataHunterCollect                    (none)
//   PinataAvatarInfoTab                    type, texture (an asset name or 16 hex digits), loctextEntry (at most 31 bytes)
//   PinataShopObstacle                     obstacle
//   PinataShopTagGroup                     tagGroup (an asset name or 16 hex digits)
//
// An item of a kind this loader does not know, or lacking a member its kind needs, is refused, naming its index and
// the member.

#include <format>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/db/db_types.h"

namespace detip::native::assets {

namespace {

using db::dbUIMenuItem_s;

// The members a kind has.
enum Member : uint32_t { kTagDb = 1, kTagClass = 2, kType = 4, kTexture = 8, kLocText = 16, kObstacle = 32, kTagGroup = 64 };
struct Kind {
  std::string_view name;
  int32_t value;
  uint32_t members;
};
constexpr Kind kKinds[] = {
    {"PinataStarMenu", db::dbUIMenuItem_PinataStarMenu, 0},
    {"PinataShopItem", db::dbUIMenuItem_PinataShopItem, kTagDb},
    {"PinataShopIgnoreItem", db::dbUIMenuItem_PinataShopIgnoreItem, kTagDb},
    {"PinataShopClass", db::dbUIMenuItem_PinataShopClass, kTagClass},
    {"PinataMessages", db::dbUIMenuItem_PinataMessages, 0},
    {"PinataInvites", db::dbUIMenuItem_PinataInvites, 0},
    {"PinataGuests", db::dbUIMenuItem_PinataGuests, 0},
    {"PinataTinkerTicket", db::dbUIMenuItem_PinataTinkerTicket, kType},
    {"PinataHunterService", db::dbUIMenuItem_PinataHunterService, kType},
    {"PinataHunterCollect", db::dbUIMenuItem_PinataHunterCollect, 0},
    {"PinataAvatarInfoTab", db::dbUIMenuItem_PinataAvatarInfoTab, kType | kTexture | kLocText},
    {"PinataShopObstacle", db::dbUIMenuItem_PinataShopObstacle, kObstacle},
    {"PinataShopTagGroup", db::dbUIMenuItem_PinataShopTagGroup, kTagGroup},
};
constexpr size_t kLocTextChars = 31;  // the console's 32 bytes, NUL ended

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("items") || !json["items"].is_array()) {
    *problem = request.file.string() + " lacks the field \"items\" a UI menu items asset needs";
    return false;
  }

  db::dbUIMenuItems_s items;
  uint32_t bytes = sizeof(items);
  for (const nlohmann::json& entry : json["items"]) {
    const size_t index = items.items.size();
    const Kind* kind = nullptr;
    for (const Kind& candidate : kKinds) {
      if (entry.is_object() && entry.contains("itemEnum") && entry["itemEnum"].is_string() && entry["itemEnum"].get_ref<const std::string&>() == candidate.name) kind = &candidate;
    }
    if (kind == nullptr) {
      *problem = std::format("{}: item {} lacks an \"itemEnum\" this loader knows", request.file.string(), index);
      return false;
    }
    const auto missing = [&](std::string_view member) {
      *problem = std::format("{}: item {} ({}) lacks its \"{}\"", request.file.string(), index, kind->name, member);
      return false;
    };
    const auto number = [&](std::string_view member, int32_t& value) {
      const std::string key(member);
      if (!entry.contains(key) || !entry[key].is_number_integer()) return missing(member);
      value = entry[key].get<int32_t>();
      return true;
    };
    const auto aid = [&](std::string_view member, uint8_t* value) {
      const std::string key(member);
      uint64_t parsed = 0;
      if (!entry.contains(key) || !entry[key].is_string() || !records::ParseAid(entry[key].get_ref<const std::string&>(), request.index, &parsed)) return missing(member);
      records::StoreAid(value, parsed);
      return true;
    };
    dbUIMenuItem_s& item = items.items.emplace_back();
    item.itemEnum = kind->value;
    if ((kind->members & kTagDb) != 0 && !number("tagDb", item.tagDb)) return false;
    if ((kind->members & kTagClass) != 0 && !number("tagClass", item.tagClass)) return false;
    if ((kind->members & kType) != 0 && !number("type", item.type)) return false;
    if ((kind->members & kObstacle) != 0 && !number("obstacle", item.obstacle)) return false;
    if ((kind->members & kTexture) != 0 && !aid("texture", item.texture)) return false;
    if ((kind->members & kTagGroup) != 0 && !aid("tagGroup", item.tagGroup)) return false;
    if ((kind->members & kLocText) != 0) {
      if (!entry.contains("loctextEntry") || !entry["loctextEntry"].is_string() || entry["loctextEntry"].get_ref<const std::string&>().size() > kLocTextChars) return missing("loctextEntry");
      item.loctextEntry = entry["loctextEntry"].get<std::string>();
    }
    bytes += static_cast<uint32_t>(sizeof(item) + item.loctextEntry.size());
  }
  return records::Give(std::move(items), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderUimenuitems;
const Loader kLoaderUimenuitems{
    .type = "uimenuitems",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
