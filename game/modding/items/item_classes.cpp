#include "game/modding/items/item_classes.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "fabric/content/classes.h"
#include "fabric/content/content.h"
#include "fabric/report.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding::items {

namespace {

using json = nlohmann::json;

constexpr std::string_view kItemClass = "TiP/Item";
constexpr std::string_view kCatalogType = "TiP/ShopCatalog";
constexpr size_t kKeptOfLongName = 12;  // with the 8 letters of its path's hash after it, a name is as long as one may be

uint32_t HashOf(std::string_view text) {
  uint32_t hash = 0x811C9DC5u;
  for (const char c : text) {
    hash = (hash ^ static_cast<uint8_t>(c)) * 0x01000193u;
  }
  return hash;
}

// The name a class's tag has after its class's prefix: the last part of its path. One with other letters than a tag's, or too
// long for one, keeps what it can and gets its path's hash, so that it is the same in every run and no other class's.
std::string TagNameOf(const std::string& path) {
  const std::string last = path.substr(path.rfind('/') + 1);
  std::string name;
  std::ranges::copy_if(last, std::back_inserter(name), [](unsigned char c) { return c < 0x80 && std::isalnum(c) != 0; });
  if (name.empty() || std::isalpha(static_cast<unsigned char>(name.front())) == 0) {
    name.insert(0, "x");
  }
  return name == last && name.size() <= things::kLongestName ? name : std::format("{}{:08x}", name.substr(0, kKeptOfLongName), HashOf(things::Lowered(path)));
}

// What the first shop catalog that sells a class says of it. A catalog's price of 0 is the item's own.
struct Sold {
  std::string name;
  std::string icon;
  int64_t level = 0;
  int64_t price = 0;
};

std::optional<Sold> SoldAs(std::string_view path) {
  for (const fabric::content::GameAsset& catalog : fabric::content::GameAssets(kCatalogType)) {
    const json asset = json::parse(catalog.json, nullptr, false);
    for (const json& entry : things::FieldOf(asset, "items")) {
      if (things::Lowered(things::TextOf(entry, "avatar")) == things::Lowered(path)) {
        return Sold{.name = things::TextOf(entry, "name"), .icon = things::TextOf(entry, "icon"), .level = entry.value("unlock_level", int64_t{0}), .price = entry.value("price", int64_t{0})};
      }
    }
  }
  return std::nullopt;
}

std::optional<Item> ItemOf(const fabric::content::Class& itemClass) {
  const std::optional<json> named = fabric::content::Default(itemClass.path, "tag");
  const std::string name = named && named->is_string() ? named->get<std::string>() : std::string();
  const int32_t base = things::TagNamed(name);
  if (base == tags::kNoTag || base >= tags::kBaseEnd || !things::HasRecord(base)) {
    fabric::Error(itemClass.mod, itemClass.path, "it can't be made: \"{}\" is no item of the game", name);
    return std::nullopt;
  }
  Item item;
  item.path = itemClass.path;
  item.mod = itemClass.mod;
  item.tagClass = support::supportPinataTagClassify(base);
  item.tag = things::ClassOf(item.tagClass).tagPrefix + TagNameOf(itemClass.path);
  item.base = base;
  item.texts["name"] = itemClass.path.substr(itemClass.path.rfind('/') + 1);
  if (const std::optional<Sold> sold = SoldAs(itemClass.path)) {
    item.shopLevel = sold->level;
    item.icon = sold->icon;
    if (sold->price != 0) {
      item.shopPrice = sold->price;
    }
    if (!sold->name.empty()) {
      item.texts["name"] = sold->name;
    }
  }
  return item;
}

}  // namespace

std::vector<Item> ItemsOfClasses() {
  std::vector<Item> items;
  for (const std::string& path : fabric::content::ClassPaths()) {
    const std::optional<fabric::content::Class> found = fabric::content::FindClass(path);
    if (!found || found->mod.empty() || !fabric::content::IsA(path, kItemClass)) {
      continue;
    }
    if (std::optional<Item> item = ItemOf(*found)) {
      items.push_back(*std::move(item));
    }
  }
  return items;
}

}  // namespace detip::native::modding::items
