#pragma once

// The item asset (docs/native_fabric_items.md): a new thing of a mod that is no pinata, such as a fruit or a toy. It is a tag
// of its own of the class its name starts with, which says what kind of thing it is and what the game does with it. It can
// start from one of the game's of that class, and then has all of it that the file leaves out; without one it has what the
// class's own share (things/thing_defaults.h). item_register.h makes it.

#include <cstdint>
#include <optional>
#include <string_view>

#include "fabric/content/content.h"
#include "game/budget/budget.h"
#include "game/modding/things/thing_asset.h"

namespace detip::native::modding::items {

inline constexpr std::string_view kItemType = "TiP/NewItem";  // "TiP/Item" is the class of an item's avatar

struct Item : things::Thing {
  std::optional<int64_t> shopLevel;  // the player's level it is in the shops from, none for one no shop sells
  std::optional<int64_t> shopPrice;  // what a shop asks before its pricing of the day, none for its price times its buy rate
  budget::ModCosts costs;
};

// An asset that passed its checks.
Item ReadItem(const fabric::content::GameAsset& asset);

// A tag of the game an item can start from or have the model of, by its short name ("apple") or its whole one
// ("Fruit_apple"). kNoTag with the reason in *why.
int32_t GameItemOf(const things::ThingClass& thingClass, std::string_view field, std::string_view name, std::string* why);

// Whether an item of a class is a home, which is made with the site it is built from (home_site.h).
bool IsHome(int32_t tagClass);

void DeclareItems();

}  // namespace detip::native::modding::items
