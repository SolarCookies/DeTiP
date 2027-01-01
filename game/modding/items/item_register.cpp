#include "game/modding/items/item_register.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "fabric/content/content.h"
#include "game/budget/budget.h"
#include "game/modding/items/home_site.h"
#include "game/modding/items/item_asset.h"
#include "game/modding/items/item_classes.h"
#include "game/modding/things/shop_rows.h"
#include "game/modding/things/thing_defaults.h"
#include "game/modding/things/thing_maker.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"

namespace detip::native::modding::items {

namespace {

// An item with its tag's key.
struct Entry {
  Item item;
  std::string key;
};

std::vector<Entry>& Entries() {
  static std::vector<Entry> entries;
  return entries;
}

class Maker : public things::ThingMaker {
 public:
  Maker(const Item& item, int32_t tag) : ThingMaker(item, tag), item_(item) {}

  void Make() {
    if (!StartRecord()) {
      return;
    }
    CheckGroupNames();
    if (IsHome(item_.tagClass)) {
      MakeHomeGroups();
    }
    MakeModel();
    MakeTexts();
    PutShopPrice();
    if (!MakeStats()) {
      return;
    }
    budget::SetModCosts(tag_, item_.costs);
    if (item_.shopLevel) {
      things::AddShopRow({.tag = tag_, .level = static_cast<int32_t>(*item_.shopLevel)});
    }
    platform::LogInfo("mods: {} is the {} {} (tag {}, assets {}), {}", item_.path, class_.word, tags::Info(tag_).key, tag_, token_, Origin());
  }

 private:
  // Those who romance in it ask for the one, and the menus show who lives in it from the other.
  void MakeHomeGroups() {
    MakeOwnGroup();
    const std::string users = std::format("home_{}", token_);
    MakeGroup(users, "RuntimeUseHome");
    stats_.Put("usersAid", std::format("{}{}", tags::kGroupPrefix, users));
  }

  // A shop asks the price times the buy rate. One without a price can't be scaled, so what is asked becomes its price.
  void PutShopPrice() {
    if (!item_.shopPrice) {
      return;
    }
    const double asked = static_cast<double>(*item_.shopPrice);
    const double price = item_.price ? static_cast<double>(*item_.price) : stats_.Number(stats_.Class().Common(things::kPrice));
    if (price <= 0.0) {
      stats_.PutCommon(things::kPrice, *item_.shopPrice);
    }
    stats_.PutCommon(things::kBuyRate, price > 0.0 ? asked / price : 1.0);
  }

  const Item& item_;
};

// An item without a base is in the tag groups its class is in, as nothing else would say what eats or hoards it.
void JoinClassGroups(Item& item) {
  if (item.base == tags::kNoTag) {
    const std::vector<std::string>& groups = things::ClassGroups(item.tagClass);
    item.groups.add.insert(item.groups.add.end(), groups.begin(), groups.end());
  }
}

bool AddOne(Item item, std::vector<tags::ModTag>& tags) {
  std::optional<tags::ModTag> tag = things::TagFor(item);
  if (!tag) {
    return false;
  }
  Entries().push_back({std::move(item), tag->key});
  tags.push_back(*std::move(tag));
  return true;
}

void AddTag(Item item, std::vector<tags::ModTag>& tags) {
  JoinClassGroups(item);
  if (!IsHome(item.tagClass)) {
    AddOne(std::move(item), tags);
    return;
  }
  LeaveBaseHome(item);
  std::optional<Item> site = TakeSite(item);
  if (AddOne(std::move(item), tags) && site) {
    AddOne(*std::move(site), tags);
  }
}

}  // namespace

void AddTags(std::vector<tags::ModTag>& tags) {
  for (const fabric::content::GameAsset& asset : fabric::content::GameAssets(kItemType)) {
    AddTag(ReadItem(asset), tags);
  }
  for (Item& item : ItemsOfClasses()) {
    AddTag(std::move(item), tags);
  }
}

void MakeAssets() {
  for (const Entry& entry : Entries()) {
    if (const int32_t tag = tags::Find(entry.key); tag != tags::kNoTag) {
      Maker(entry.item, tag).Make();
    }
  }
}

int32_t TagOf(std::string_view path) {
  const auto found = std::ranges::find(Entries(), path, [](const Entry& entry) -> std::string_view { return entry.item.path; });
  return found != Entries().end() ? tags::Find(found->key) : tags::kNoTag;
}

const Item* ItemOf(int32_t tag) {
  const auto found = std::ranges::find(Entries(), tags::Info(tag).key, &Entry::key);
  return found != Entries().end() ? &found->item : nullptr;
}

}  // namespace detip::native::modding::items
