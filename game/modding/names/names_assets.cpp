#include <cstdint>
#include <format>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "fabric/content/asset_registry.h"
#include "fabric/content/content.h"
#include "fabric/report.h"
#include "game/modding/mazes/maze_asset.h"
#include "game/modding/names/names.h"

namespace detip::native::modding::names {

namespace {

using fabric::content::AssetFieldDecl;
using fabric::content::Container;
using fabric::content::DeclareStruct;
using fabric::content::PropertyDecl;
using fabric::content::PropertyType;

// The asset types only named here.
std::set<std::string> gNamed;

void DeclareNamed(fabric::content::AssetTypeDecl decl) {
  gNamed.insert(decl.path);
  fabric::content::DeclareAssetType(std::move(decl));
}

PropertyDecl FloatField(std::string name, double value, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kFloat}, .value = value, .help = std::move(help)};
}

AssetFieldDecl FloatField(std::string name, std::string label, double value, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kFloat}, .value = value, .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl IntField(std::string name, std::string label, int64_t value, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kInt}, .value = value, .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl BoolField(std::string name, std::string label, bool value, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kBool}, .value = value, .label = std::move(label), .help = std::move(help)};
}

// A part whose own fields the feature that comes to read it will check: kept as the file has it.
AssetFieldDecl JsonField(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kJson}, .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl CueList(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kStruct, .of = "TiP/SoundtrackCue", .container = Container::kArray}, .label = std::move(label), .help = std::move(help) + "; empty keeps the game's"};
}

// The star menus' leaves and rings.
void DeclareStarMenus() {
  DeclareNamed({
      .path = "TiP/StarLeaf",
      .kind = "star_leaf",
      .label = "Star Leaf",
      .help = "A leaf of a star menu: what it shows, and what pressing it does (tip.star_leaf_pressed fires with the leaf and the pinata the ring is over)",
      .fields = {
          {.name = "name", .type = {.type = PropertyType::kText}, .value = std::string(), .label = "Name", .help = "Shown in the ring's centre when the leaf is selected"},
          {.name = "icon", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .label = "Icon", .help = "The picture on the leaf"},
          {.name = "icon_scale", .type = {.type = PropertyType::kFloat}, .value = 1.0, .label = "Icon scale", .help = "How large its icon is against the game's leaf icons, about its centre: 1 for the same. It's cut off at the edges of the icon's box (114 by 118 of the menu's pixels), so it shrinks rather than grows"},
          {.name = "icon_x", .type = {.type = PropertyType::kFloat}, .value = 0.0, .label = "Icon X", .help = "Its icon moved right, in the menu's pixels, inside its box (a leaf is 124 wide)"},
          {.name = "icon_y", .type = {.type = PropertyType::kFloat}, .value = 0.0, .label = "Icon Y", .help = "Its icon moved down, in the menu's pixels, inside its box (a leaf is 212 high)"},
          {.name = "colour", .type = {.type = PropertyType::kEnum, .of = "tip.StarLeafColour"}, .value = std::string("Purple"), .label = "Colour", .help = "Which of the game's leaves it's drawn as"},
          {.name = "leaf_texture", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .label = "Leaf texture", .help = "A picture of the leaf itself in place of the colour's, for a leaf of its own look; none for the colour's"},
          {.name = "close_menu", .type = {.type = PropertyType::kBool}, .value = true, .label = "Closes the menu", .help = "Pressing it closes the star menu before tip.star_leaf_pressed fires"},
      },
      .events = {{.event = "tip.star_leaf_pressed", .title = "On Pressed"}, {.event = "tip.star_leaf_hovered", .title = "On Hover"}},
  });

  DeclareStruct({
      .path = "TiP/StarMenuEntry",
      .help = "A leaf of a star menu and where on the ring it goes",
      .fields = {
          {.name = "leaf", .type = {.type = PropertyType::kAsset, .of = "TiP/StarLeaf"}, .help = "The leaf"},
          {.name = "slot", .type = {.type = PropertyType::kEnum, .of = "tip.StarLeafSlot"}, .value = std::string("Auto"), .help = "Where on the ring: Auto for the first free leaf clockwise from the top"},
      },
  });

  DeclareNamed({
      .path = "TiP/StarMenu",
      .kind = "star_menu",
      .label = "Star Menu",
      .help = "Leaves on one of the game's star menus: a ring of its own opened from the Mods leaf (New), leaves added to the game's ring (Inject), or the game's ring replaced (Override)",
      .fields = {
          {.name = "mode", .type = {.type = PropertyType::kEnum, .of = "tip.StarMenuMode"}, .value = std::string("New"), .label = "Mode", .help = "New: a ring of its own, opened from the Mods leaf. Inject: its leaves added to the game's ring. Override: the game's ring shows its leaves instead"},
          {.name = "ring", .type = {.type = PropertyType::kEnum, .of = "tip.StarMenuRing"}, .value = std::string("Pinata"), .label = "Ring", .help = "The game's star menu it's on, by what the cursor opens it over: New puts the Mods leaf there"},
          {.name = "name", .type = {.type = PropertyType::kText}, .value = std::string(), .label = "Name", .help = "Its leaf on the Mods ring, when more than one mod's menu is there", .when_field = "mode", .when_values = {"New"}},
          {.name = "icon", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .label = "Icon", .help = "The picture on its leaf on the Mods ring", .when_field = "mode", .when_values = {"New"}},
          {.name = "colour", .type = {.type = PropertyType::kEnum, .of = "tip.StarLeafColour"}, .value = std::string("Purple"), .label = "Colour", .help = "Its leaf's colour on the Mods ring", .when_field = "mode", .when_values = {"New"}},
          {.name = "leaves", .type = {.type = PropertyType::kStruct, .of = "TiP/StarMenuEntry", .container = Container::kArray}, .label = "Leaves", .help = "Its leaves, each on its slot or the first free leaf clockwise from the top"},
      },
  });
}

// What mods sell.
void DeclareShops() {
  DeclareStruct({
      .path = "TiP/ShopCatalogItem",
      .help = "One thing a shop catalog sells: a game item, a mod's packet or a mod's avatar class, and how it's sold",
      .fields = {
          {.name = "item", .type = {.type = PropertyType::kString, .of = "TiP/Items"}, .value = std::string(), .help = "A game item: a row of TiP/Items, or any game tag by its name, typed in. Leave empty when it sells a packet or an avatar class"},
          {.name = "packet", .type = {.type = PropertyType::kAsset, .of = "TiP/Packet"}, .help = "A mod's packet, unlocked for the garden when it's bought, as the shop sells packets"},
          {.name = "avatar", .type = {.type = PropertyType::kAsset, .of = "TiP/Avatar"}, .help = "A mod's item class (below TiP/Item), sold as the game item of its tag and placed with the bag as that item is; what the bag places is an avatar of the class, saved with the garden. Its name under the reels is its own unless Name says otherwise"},
          {.name = "name", .type = {.type = PropertyType::kText}, .value = std::string(), .help = "Shown under the reels; empty for the item's own name"},
          {.name = "icon", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .help = "Its picture on the reel; none for the item's own (the game's picture, the packet's icon)"},
          {.name = "unlock_level", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "The player's level it's sold from, the number on the garden's level badge; it isn't on the reels before, as the game's own items aren't before they unlock"},
          {.name = "one_time", .type = {.type = PropertyType::kBool}, .value = false, .help = "Once bought it's SOLD OUT for good in that garden"},
          {.name = "price", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "What it costs before the shop's pricing of the day, sales and gift crates, as the game prices its own; 0 for the item's own price"},
      },
  });

  DeclareStruct({
      .path = "TiP/ShopCatalogAction",
      .help = "Something a shop catalog sells that is no item: buying it fires tip.catalog_action_bought and the catalog's OnBought_<name> node",
      .fields = {
          {.name = "name", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "Shown under the reels, and the catalog's event node OnBought_<name>"},
          {.name = "icon", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .help = "Its picture on the reel; none for the shop's Buy picture"},
          {.name = "unlock_level", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "The player's level it's sold from; it isn't on the reels before"},
          {.name = "one_time", .type = {.type = PropertyType::kBool}, .value = false, .help = "Once bought it's SOLD OUT for good in that garden"},
          {.name = "price", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "Exactly what it costs, as the shops' services do; 0 is free"},
      },
  });

  DeclareNamed({
      .path = "TiP/ShopCatalog",
      .kind = "shop_catalog",
      .label = "Shop Catalog",
      .help = "What a mod sells on the shops' slot machine reels: other catalogs, items and actions. New: a Stock Types entry of its own on a shop's reel, or a catalog others list. Append: its contents added to a shop's stock type or to another catalog",
      .fields = {
          {.name = "name", .type = {.type = PropertyType::kText}, .value = std::string(), .label = "Name", .help = "Shown under the reels while its entry, or anything in it, is selected"},
          {.name = "icon", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .label = "Icon", .help = "Its picture on the Stock Types reel, and where another catalog lists it"},
          {.name = "mode", .type = {.type = PropertyType::kEnum, .of = "tip.ShopCatalogMode"}, .value = std::string("New"), .label = "Mode", .help = "New: a catalog of its own. Append: its contents added to a shop's stock type or to another catalog"},
          {.name = "shop", .type = {.type = PropertyType::kEnum, .of = "tip.Shop"}, .value = std::string("GeneralStore"), .label = "Shop", .help = "New: the shop whose Stock Types reel shows it, after the game's stock types; None for a catalog shown only where another lists it. Appended to a stock type: that stock type's shop. Unused when appended to a catalog"},
          {.name = "append_to", .type = {.type = PropertyType::kEnum, .of = "tip.ShopCatalogTarget"}, .value = std::string("StockType"), .label = "Append to", .help = "StockType: after the items of one of a shop's stock types. Catalog: after another catalog's own", .when_field = "mode", .when_values = {"Append"}},
          {.name = "stock_class", .type = {.type = PropertyType::kEnum, .of = "tip.TagClass"}, .value = std::string("Packet"), .label = "Stock type", .help = "The stock type, by its tag class: the class entry on the shop's Stock Types reel (shown for it even before the game sells any of its own)", .when_field = "append_to", .when_values = {"StockType"}},
          {.name = "catalog", .type = {.type = PropertyType::kAsset, .of = "TiP/ShopCatalog"}, .label = "Catalog", .help = "The catalog whose contents it adds to", .when_field = "append_to", .when_values = {"Catalog"}},
          {.name = "catalogs", .type = {.type = PropertyType::kAsset, .of = "TiP/ShopCatalog", .container = Container::kArray}, .label = "Catalogs", .help = "Catalogs shown first, each opening its own contents a level deeper; Back returns here"},
          {.name = "items", .type = {.type = PropertyType::kStruct, .of = "TiP/ShopCatalogItem", .container = Container::kArray}, .label = "Items", .help = "What it sells, after its catalogs"},
          {.name = "actions", .type = {.type = PropertyType::kStruct, .of = "TiP/ShopCatalogAction", .container = Container::kArray}, .label = "Actions", .help = "Last: each bought as an item is, firing tip.catalog_action_bought(catalog, action) and this catalog's OnBought_<name> node"},
      },
  });
}

// A tinker recipe's two sides, which have the same fields.
void AddTinkerSide(std::vector<AssetFieldDecl>& fields, const std::string& side, const std::string& label, const std::string& what) {
  fields.push_back({.name = side + "_kind", .type = {.type = PropertyType::kEnum, .of = "tip.TinkerThing"}, .value = std::string("Tag"), .label = label, .help = "A game tag (one of the game's items), or a mod's avatar class"});
  fields.push_back({.name = side + "_tag", .type = {.type = PropertyType::kString, .of = "TiP/Tags"}, .label = label + " Tag", .help = what + ": a tag by name (\"apple\" or \"Fruit_apple\"), or its number", .when_field = side + "_kind", .when_values = {"Tag"}});
  fields.push_back({.name = side + "_class", .type = {.type = PropertyType::kAsset, .of = "TiP/Avatar"}, .label = label + " Class", .help = what + ": a mod's avatar class", .when_field = side + "_kind", .when_values = {"Class"}});
}

// What Fixit Tinker makes of things.
void DeclareTinker() {
  std::vector<AssetFieldDecl> fields;
  AddTinkerSide(fields, "from", "From", "What Fixit Tinker works on (a class's subclasses too, unless one has a recipe of its own)");
  AddTinkerSide(fields, "into", "Into", "What it becomes, made where it was");
  fields.insert(fields.end(), {
      {.name = "when", .type = {.type = PropertyType::kEnum, .of = "tip.TinkerWhen"}, .value = std::string("WhenReady"), .label = "When", .help = "WhenReady: in the state the game's own tinkering needs (ripe fruit and vegetables, plants past their second stage; anything else whenever). AnyTime: whenever"},
      {.name = "outcome", .type = {.type = PropertyType::kEnum, .of = "tip.TinkerOutcome"}, .value = std::string("GameOdds"), .label = "Outcome", .help = "GameOdds: as the tinker's own work, it may break or destroy it instead. AlwaysWorks: it always becomes what this says"},
      {.name = "quality", .type = {.type = PropertyType::kEnum, .of = "tip.TinkerQuality"}, .value = std::string("Bronze"), .label = "Minimum Quality", .help = "The cheapest of the tinker's three services that does this: Bronze, any; Silver, silver or gold; Gold, gold only. Below it the item is what the game makes of it"},
      {.name = "price", .type = {.type = PropertyType::kEnum, .of = "tip.TinkerPrice"}, .value = std::string("TheGames"), .label = "Price", .help = "TheGames: the player's tinker percentage of what the result is worth. Fixed: the coins below"},
      {.name = "coins", .type = {.type = PropertyType::kInt}, .value = int64_t{10}, .label = "Coins", .help = "The fixed price", .when_field = "price", .when_values = {"Fixed"}},
      {.name = "value", .type = {.type = PropertyType::kInt}, .value = int64_t{10}, .label = "Value", .help = "What a mod class result is worth, for the game's price (a tag's own value is in its stats)", .when_field = "into_kind", .when_values = {"Class"}},
  });
  DeclareNamed({
      .path = "TiP/Tinker",
      .kind = "tinker",
      .label = "Tinker Recipe",
      .help = "What Fixit Tinker turns something into: a game tag or a mod's avatar class, into either",
      .fields = std::move(fields),
  });
}

// The game's requirements replaced.
void DeclareRequirements() {
  DeclareStruct({
      .path = "TiP/RequirementStep",
      .help = "One step of a requirement: a test, a join, Not or a bracket, as the game runs its requirement programs",
      .fields = {
          {.name = "step", .type = {.type = PropertyType::kEnum, .of = "tip.RequirementStep"}, .help = "What the step is"},
          {.name = "count", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "A level, a count or a percent, as the test takes it"},
          {.name = "tag", .type = {.type = PropertyType::kString, .of = "TiP/Tags"}, .value = std::string(), .help = "The tag a test names, by its full name"},
          {.name = "group", .type = {.type = PropertyType::kString, .of = "TiP/TagGroups"}, .value = std::string(), .help = "The tag group a test counts"},
          {.name = "grown", .type = {.type = PropertyType::kBool}, .value = false, .help = "In The Garden counts only grown ones"},
          {.name = "garden", .type = {.type = PropertyType::kEnum, .of = "tip.RequirementGarden"}, .help = "The garden In A Garden Of asks for"},
          {.name = "words", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "The test's entry as the game wrote it, in hex: what the editor doesn't show of it goes back as it was"},
      },
  });

  DeclareNamed({
      .path = "TiP/Requirement",
      .kind = "requirement",
      .label = "Requirement",
      .help = "One of the game's requirements put in place of its own: a pinata's (appear, visit, move in, romance, its variants), a species' Master Romancer award, any award (the building unlocks among them) or an achievement",
      .fields = {
          {.name = "target", .type = {.type = PropertyType::kEnum, .of = "tip.RequirementTarget"}, .label = "Replaces", .help = "Whose requirement it replaces: a pinata's, a species' Master Romancer award, an award, or an achievement"},
          {.name = "pinata", .type = {.type = PropertyType::kString, .of = "TiP/Pinatas"}, .value = std::string(), .label = "Pinata", .help = "The species", .when_field = "target", .when_values = {"Pinata", "MasterRomancer"}},
          {.name = "requirement", .type = {.type = PropertyType::kEnum, .of = "tip.PinataRequirement"}, .label = "Requirement", .help = "Which of its requirements: Appear (it comes into view), Visit (it comes in), Resident (it moves in), Romance, Variant1 to 3 (what makes the game's variants) and the rest", .when_field = "target", .when_values = {"Pinata"}},
          {.name = "award", .type = {.type = PropertyType::kString, .of = "TiP/Awards"}, .value = std::string(), .label = "Award", .help = "The award: the journal's awards, each species' Master Romancer, the building unlocks (shop_unlock_...)", .when_field = "target", .when_values = {"Award"}},
          {.name = "achievement", .type = {.type = PropertyType::kString, .of = "TiP/Achievements"}, .value = std::string(), .label = "Achievement", .help = "The achievement", .when_field = "target", .when_values = {"Achievement"}},
          {.name = "steps", .type = {.type = PropertyType::kStruct, .of = "TiP/RequirementStep", .container = Container::kArray}, .label = "Steps", .help = "What it needs, step by step: tests joined by And and Or, Not and brackets"},
      },
  });
}

// The romance mazes.
void DeclareRomanceMazes() {
  DeclareStruct({
      .path = "TiP/RomanceMazeStart",
      .help = "Where the player starts a romance maze",
      .fields = {
          FloatField("x", 0.0, "Across, -120 to 120"),
          FloatField("z", 0.0, "From the far edge (-120) to the near (120)"),
          FloatField("yaw", 0.0, "The way the pinata faces, in degrees"),
      },
  });

  DeclareStruct({
      .path = "TiP/RomanceMazePoint",
      .help = "A point of a bomb's or heart's path: it walks from its home through every point and back home",
      .fields = {
          FloatField("x", 0.0, "Across"),
          FloatField("z", 0.0, "Down"),
          {.name = "turn", .type = {.type = PropertyType::kEnum, .of = "tip.RomanceMazeTurn"}, .value = std::string("Straight"), .help = "How it goes on from this point: Straight to the next, or a full circle one way or the other that ends back at its home"},
          FloatField("speed", 0.0, "From this point on it moves this fast; 0 keeps its own speed"),
      },
  });

  DeclareStruct({
      .path = "TiP/RomanceMazeObject",
      .help = "A bomb or a heart in a romance maze",
      .fields = {
          {.name = "kind", .type = {.type = PropertyType::kEnum, .of = "tip.RomanceMazeObjectKind"}, .value = std::string("RedBomb"), .help = "RedBomb: a wall that costs a life to touch. BlueBomb: chases the player when near and zaps them; only some are placed each game, more as the garden has more of the species. Heart: picked up"},
          FloatField("x", 0.0, "Its home, across"),
          FloatField("z", 0.0, "Its home, down"),
          FloatField("speed", 40.0, "How fast it walks its path, world units a second"),
          {.name = "sleeping", .type = {.type = PropertyType::kBool}, .value = false, .help = "A sleeping bomb: harmless unless the player charges into it"},
          {.name = "hidden", .type = {.type = PropertyType::kBool}, .value = false, .help = "Unseen while playing; shown before the player first moves, and while A is held (which runs the clock twice as fast)"},
          {.name = "path", .type = {.type = PropertyType::kStruct, .of = "TiP/RomanceMazePoint", .container = Container::kArray}, .help = "The points it walks through, from its home and back; none for one that stays put"},
      },
  });

  fabric::content::DeclareAssetType({
      .path = std::string(mazes::kMazeType),
      .kind = "romance_maze",
      .label = "Romance Maze",
      .help = "The maze a romance plays: its ground, its bombs and hearts, where the player starts and the mate waits, and how long it lasts. Played in place of one of the game's mazes (Replaces)",
      .fields = {
          {.name = "replaces", .type = {.type = PropertyType::kString, .of = "TiP/RomanceMazes"}, .value = std::string(), .label = "Replaces", .help = "The game's maze this one plays in place of, for every species that plays it (a few species share one); empty for none"},
          {.name = "starts", .type = {.type = PropertyType::kStruct, .of = "TiP/RomanceMazeStart", .container = Container::kArray}, .label = "Player starts", .help = "Five: the first with two of the species in the garden, a random one with more"},
          FloatField("mate_x", "Mate x", 0.0, "Where the mate waits, across"),
          FloatField("mate_z", "Mate z", 0.0, "Where the mate waits, down"),
          {.name = "objects", .type = {.type = PropertyType::kStruct, .of = "TiP/RomanceMazeObject", .container = Container::kArray}, .label = "Bombs and hearts", .help = "Every bomb and heart in the maze"},
          FloatField("time_limit", "Time limit", 45.0, "Seconds to reach the mate"),
          FloatField("time_minimum", "Time minimum", 5.0, "The time limit never shrinks below this"),
          IntField("time_shrink_from", "Time shrinks past", 3, "The level (how many of the species live in the garden) past which the time limit shrinks"),
          FloatField("time_shrink_per_level", "Time shrink per level", 0.0, "Seconds the limit shrinks for each level past it (the game's mazes never shrink)"),
          FloatField("fast_time", "Wild card time", 30.0, "Finished within this many seconds pays the wild card bonus"),
          FloatField("hurry_time", "Hurry time", 5.0, "Seconds left below which the mate hurries the player on"),
          {.name = "lives_up_to", .type = {.type = PropertyType::kInt, .container = Container::kArray}, .label = "Lives up to", .help = "Four levels: 5 lives up to the first, 4 up to the second, 3 up to the third, 2 up to the fourth, then 1"},
          {.name = "hearts_needed", .type = {.type = PropertyType::kInt, .container = Container::kArray}, .label = "Hearts needed", .help = "Hearts to collect before the mate can be reached, for 2, 3, 4, 5 and 6 or more of the species in the garden; never more than the maze holds"},
          IntField("blue_base", "Blue bombs", 2, "Blue bombs placed with two of the species in the garden, picked at random from the maze's blue bombs"),
          IntField("blue_per_level", "Blue bombs per level", 1, "Blue bombs placed more for each of the species past two; the maze must hold enough"),
          FloatField("touch_reach", "Touch reach", 7.6, "A bomb this near is touched; a heart at one and a half times it"),
          FloatField("chase_reach", "Chase reach", 30.0, "A blue bomb this near starts chasing; it gives up past it"),
          FloatField("mate_reach", "Mate reach", 28.0, "Reaching the mate this near ends a won maze"),
          FloatField("near_mate", "Mate comes near", 30.0, "The mate comes forward while the player is this near"),
          FloatField("max_speed", "Player speed", 1.0, "The player's top walking speed, 1 as the game's mazes have it"),
          FloatField("mate_scale", "Mate scale", 1.0, "Both mates' size in the maze"),
          BoolField("no_charge", "No charging", false, "A full push never charges"),
          BoolField("turn_on_spot", "Turn on the spot", true, "The pinata turns on the spot before it walks"),
          FloatField("bubble_x", "Speech bubble x", 800.0, "Where the mate's speech bubble shows, in screen pixels"),
          FloatField("bubble_y", "Speech bubble y", 300.0, "Where the mate's speech bubble shows, in screen pixels"),
          {.name = "terrain", .type = {.type = PropertyType::kString, .container = Container::kArray}, .label = "Terrain", .help = "The ground, a row of 64 cells each"},
          {.name = "unknown_76", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "Header +76, read by nothing found; kept as imported"},
          {.name = "body_2512", .type = {.type = PropertyType::kFloat}, .value = 0.0, .help = "Header +144, copied into the player's body at every move; kept as imported"},
          {.name = "unknown_204", .type = {.type = PropertyType::kInt}, .value = int64_t{0x32}, .help = "Header +204, read by nothing found; kept as imported"},
      },
      .check = mazes::CheckMaze,
  });
}

// The sounds and the worlds' music. No part of the simulation hears them.
void DeclareSounds() {
  DeclareNamed({
      .path = "TiP/Sound",
      .kind = "sound",
      .label = "Sound",
      .help = "A sound file the mod brings (.wav, .ogg or .mp3) and how it plays. Its path is a cue name an effect, a SoundSource marker or a soundtrack can play, and it can play in place of any of the game's cues (Replaces)",
      .fields = {
          {.name = "file", .type = {.type = PropertyType::kString}, .value = std::string(), .label = "File", .help = "The sound file beside the asset, made by Import"},
          {.name = "category", .type = {.type = PropertyType::kEnum, .of = "tip.SoundCategory"}, .value = std::string("Sfx"), .label = "Category", .help = "Which of the player's volumes it plays at: Sfx (effects and ambience), Music or Speech"},
          FloatField("volume", "Volume", 1.0, "Its own level, 1 as imported"),
          {.name = "loop", .type = {.type = PropertyType::kBool}, .value = false, .label = "Loop", .help = "Plays again from the start until the game stops it (placed sounds, ambience); a tune or a one shot doesn't"},
          {.name = "positional", .type = {.type = PropertyType::kBool}, .value = true, .label = "Placed", .help = "Heard from where the game plays it, quieter with distance and to the side it's on; off for music and the UI, heard the same everywhere"},
          {.name = "min_distance", .type = {.type = PropertyType::kFloat}, .value = 10.0, .label = "Full volume within", .help = "World units from the listener it plays at full volume", .when_field = "positional", .when_values = {"true"}},
          {.name = "max_distance", .type = {.type = PropertyType::kFloat}, .value = 450.0, .label = "Silent beyond", .help = "World units from the listener past which it's silent (the game's cues fade out by 450)", .when_field = "positional", .when_values = {"true"}},
          {.name = "replaces", .type = {.type = PropertyType::kString, .of = "TiP/Cues", .container = Container::kArray}, .label = "Replaces", .help = "The game's cues it plays in place of, wherever the game plays them: an effect, a pinata's voice, a placed sound, a tune"},
      },
      .simulation = false,
  });

  DeclareStruct({
      .path = "TiP/SoundtrackCue",
      .help = "One cue of a soundtrack's list: a mod's sound, or one of the game's cues",
      .fields = {
          {.name = "sound", .type = {.type = PropertyType::kAsset, .of = "TiP/Sound"}, .help = "A mod's sound; when set, the game cue is not used"},
          {.name = "game_cue", .type = {.type = PropertyType::kString, .of = "TiP/Cues"}, .help = "One of the game's cues (its tunes are MUS..., its beds ambience...)"},
      },
  });

  std::vector<AssetFieldDecl> fields = {
      {.name = "world", .type = {.type = PropertyType::kString}, .value = std::string(), .label = "World", .help = "The world it plays in, by path: a mod's (\"MyMod/Town\") or the game's (TiP/Garden, TiP/Arctic, TiP/Desert, TiP/TitleScreen)"},
      CueList("day_tunes", "Day tunes", "Tunes picked at random by day, 30 to 90 seconds apart"),
      CueList("night_tunes", "Night tunes", "Tunes picked at random by night"),
      CueList("day_ambience", "Day ambience", "The bed under the tunes by day: a sound that loops"),
      CueList("night_ambience", "Night ambience", "The bed under the tunes by night: a sound that loops"),
      CueList("fight_tunes", "Fight tunes", "Played while pinatas fight (the main garden only)"),
      CueList("flirt_tunes", "Romance tunes", "Played while pinatas flirt (the main garden only)"),
  };
  DeclareNamed({
      .path = "TiP/Soundtrack",
      .kind = "soundtrack",
      .label = "Soundtrack",
      .help = "A world's music: the tunes the garden's music picks from by day and by night, its ambience beds, and its fight and romance tunes, each a mod's sound or one of the game's cues",
      .fields = std::move(fields),
      .simulation = false,
  });
}

// The Tag Editor's shapes and colours.
void DeclareTags() {
  DeclareNamed({
      .path = "TiP/TagShape",
      .kind = "tag_shape",
      .label = "Tag Shape",
      .help = "A texture as one more shape of the Tag Editor: a background, a border, or a centre (a pattern or a picture)",
      .fields = {
          {.name = "kind", .type = {.type = PropertyType::kEnum, .of = "tip.TagShapeKind"}, .value = std::string("Pattern"), .label = "Kind", .help = "Background, Border and Pattern are tinted in the tag's two colours: the texture's red picks the primary colour (red 255) against the secondary (red 0), and its alpha cuts the shape out. A Picture is drawn as it is, inset by 12% inside the border"},
          {.name = "texture", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .label = "Texture", .help = "The shape: the game's are 256 x 256, a texture of another size is drawn over the same square"},
          {.name = "unlocked", .type = {.type = PropertyType::kBool}, .value = true, .label = "Unlocked", .help = "On the editor's bar from the start. Off: locked, skipped by the bar, until a mod unlocks it in the garden (tip.tag_shapes.unlock, the Unlock node), as a shop action's graph does when it's bought"},
      },
      .simulation = false,
  });

  DeclareNamed({
      .path = "TiP/TagColours",
      .kind = "tag_colours",
      .label = "Tag Colours",
      .help = "Colours added to the Tag Editor's colour bar, after the game's",
      .fields = {
          {.name = "colours", .type = {.type = PropertyType::kString, .container = Container::kArray}, .label = "Colours", .help = "Each a colour, \"#RRGGBB\", added to the bar in this order"},
      },
      .simulation = false,
  });
}

// The particle effects: a stack of modules, each a part of its own.
void DeclareEffects() {
  DeclareNamed({
      .path = "TiP/FxEmitterAsset",
      .kind = "fx_emitter",
      .label = "FX Emitter",
      .help = "A particle effect of the game's kind: an emitter and its particles, as a stack of modules",
      .fields = {
          {.name = "imported_from", .type = {.type = PropertyType::kString, .of = "TiP/Effects"}, .value = std::string(), .label = "Imported From", .help = "The game effect it began as, empty for one made new"},
          {.name = "replaces", .type = {.type = PropertyType::kString, .of = "TiP/Effects"}, .value = std::string(), .label = "Replaces", .help = "The game effect it stands in for, wherever the game plays it; empty for none"},
          {.name = "raw_records", .type = {.type = PropertyType::kString}, .value = std::string(), .label = "Raw Records", .help = "An imported effect the modules can't hold, as its records; empty for one held by its modules"},
          JsonField("create", "Create", "The emitter: its list priority, particle pool, sound cue, facing and sprite aspect"),
          BoolField("offset_on", "Offset On", false, "Whether it has the Offset module"),
          JsonField("offset", "Offset", "Where the particles start from, off the emitter's base"),
          JsonField("scale_variation", "Scale Variation", "Each particle's scale, and how far it varies"),
          JsonField("spray", "Spray", "The particles' speed and direction, the emitter's orientation and the shape they spawn in"),
          JsonField("draw", "Draw", "How the particles are drawn: texture, blend, depth, flipbook, lighting and distortion"),
          JsonField("jitter", "Jitter", "A random offset of each particle's start"),
          JsonField("life", "Life", "How long the emitter emits, or for ever"),
          JsonField("rate", "Rate", "Particles per second, or all at once"),
          BoolField("hit_parameters_on", "Hit Parameters On", false, "Whether it has the Hit Parameters module"),
          JsonField("hit_parameters", "Hit Parameters", "The particles collide with the ground, as spheres of their size times this"),
          JsonField("hits", "Hits", "What a particle does when it hits the ground, in order"),
          JsonField("drag", "Drag", "How fast the particles slow down"),
          JsonField("gravity", "Gravity", "Added to the particles' upward speed each second, negative to fall"),
          JsonField("size", "Size", "The particles' starting size"),
          JsonField("colour", "Colour", "The particles' starting colour and alpha"),
          JsonField("wibble", "Wibble", "A wobble of the particles' scale on each axis"),
          JsonField("face_velocity", "Face Velocity", "Whether the particles turn to face the way they move"),
          JsonField("rock", "Rock", "A back and forth rocking of the particles"),
          JsonField("spin", "Spin", "The particles' spin rates, each random in its range"),
          JsonField("keys", "Keys", "The particle's life after its start: each key fades and waits, in order"),
          JsonField("end", "End", "What happens to a particle after its last key"),
      },
      .simulation = false,
  });
}

// The old build's own screens, which this build draws its own way: only the files' outline is known.
void DeclareScreens() {
  DeclareNamed({
      .path = "TiP/UIWidget",
      .kind = "ui_widget",
      .label = "UI Widget",
      .help = "A reusable piece of a screen in the game's look: a list's row, a panel. Laid out in its own size; a List repeats it for each item, a Widget element places it",
      .fields = {
          FloatField("width", "Width", 0.0, "Its width, in the game's 720 line units"),
          FloatField("height", "Height", 0.0, "Its height"),
          JsonField("elements", "Elements", "What it is made of, each in its parent"),
      },
      .simulation = false,
  });

  DeclareNamed({
      .path = "TiP/UIScreen",
      .kind = "ui_screen",
      .label = "UI Screen",
      .help = "One of the old build's own screens in the game's look, laid out on the game's 1280 by 720 screen",
      .fields = {
          {.name = "screen", .type = {.type = PropertyType::kString, .of = "TiP/UIScreens"}, .value = std::string("pc_settings"), .label = "Screen", .help = "Which of the screens it lays out"},
          FloatField("width", "Width", 1280.0, "Its width, in the game's 720 line units"),
          FloatField("height", "Height", 720.0, "Its height"),
          JsonField("elements", "Elements", "What it is made of, each in its parent"),
          JsonField("prompts", "Prompts", "The button prompts a Prompts element shows, left to right"),
      },
      .simulation = false,
  });
}

}  // namespace

void DeclareAssetTypes() {
  DeclareStarMenus();
  DeclareShops();
  DeclareTinker();
  DeclareRequirements();
  DeclareRomanceMazes();
  DeclareSounds();
  DeclareTags();
  DeclareEffects();
  DeclareScreens();
}

void ReportUnused() {
  std::map<std::string, size_t> unused;
  for (const fabric::content::Asset& asset : fabric::content::Assets()) {
    if (asset.state == fabric::content::AssetState::kRead && gNamed.contains(asset.type)) ++unused[asset.kind_name];
  }
  std::string text;
  for (const auto& [kind, count] : unused) {
    text += std::format("{}{} {}", text.empty() ? "" : ", ", count, kind);
  }
  if (!text.empty()) fabric::Report(fabric::Severity::kInfo, {}, {}, "this build reads these and does nothing with them yet: " + text);
}

}  // namespace detip::native::modding::names
