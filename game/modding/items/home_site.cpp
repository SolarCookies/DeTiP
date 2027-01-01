#include "game/modding/items/home_site.h"

#include <algorithm>
#include <string>
#include <utility>

#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/home_sites.h"
#include "game/tags/tags.h"

namespace detip::native::modding::items {

std::optional<Item> TakeSite(Item& home) {
  const int32_t base = tags::SiteOfHome(home.model != tags::kNoTag ? home.model : home.base);
  if (base == tags::kNoTag || !things::HasRecord(base)) {
    return std::nullopt;
  }
  Item site;
  site.path = home.path;
  site.mod = home.mod;
  site.tag = tags::SiteNameOf(home.tag);
  site.tagClass = support::supportPinataTagClassify(base);
  site.base = base;
  if (const auto name = home.texts.find("name"); name != home.texts.end()) {
    site.texts.insert(*name);
  }
  site.icon = home.icon;
  site.shopLevel = std::exchange(home.shopLevel, std::nullopt);
  return site;
}

void LeaveBaseHome(Item& home) {
  if (home.base == tags::kNoTag) {
    return;
  }
  const std::string group = things::OwnGroupOf(home.base);
  if (std::ranges::find(home.groups.add, group) == home.groups.add.end()) {
    home.groups.remove.push_back(group);
  }
}

}  // namespace detip::native::modding::items
