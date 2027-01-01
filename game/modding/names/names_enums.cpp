#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "fabric/game_api.h"
#include "game/modding/names/names.h"

namespace detip::native::modding::names {

namespace {

// An enum whose values count up from 0, as all of the old ones here do.
void EnumOf(fabric::Namespace& tip, const char* name, std::initializer_list<const char*> values) {
  std::vector<std::pair<std::string, int64_t>> named;
  for (const char* const value : values) {
    named.emplace_back(value, static_cast<int64_t>(named.size()));
  }
  tip.Enum(name, std::move(named));
}

}  // namespace

// The types come with them, as an event's arguments and a class name both.
void DeclareEnums() {
  static fabric::Namespace tip("tip");
  tip.Type("Object");
  tip.Type("Avatar");

  // The game's own numbers: its tag classes (supportPinataTagClass_e, the ZZ some start with left out) and its
  // requirements.
  EnumOf(tip, "TagClass", {"Animal", "Camera", "Helper", "Background", "Accessory", "BifPlant", "BifTree", "Bud", "CameraTarget", "Contract", "Crate", "Cursor", "Egg", "Fence", "Fertiliser", "FertiliserPile", "FlowerHead", "Fruit", "Home", "HouseBlock", "Journal", "LifeSweet", "Money", "Packet", "Paving", "Produce", "Projectile", "Prop", "Seed", "SeedHole", "ShopKeeper", "SlotMachine", "Spade", "SpadePart", "Surface", "Sweet", "Vegetable", "WateringCan", "Bag", "BouncerBoard", "Signpost", "Store", "Toy", "Trap", "TrickStick"});
  EnumOf(tip, "Requirement", {"Approach", "Enter", "Eat", "Mate", "Home", "Resident", "Drink", "Initial", "PestEat", "Produce", "Evolve", "Mature", "SpecialAbility", "Variant1", "Variant2", "Variant3", "MateHybrid", "TrickPrimary", "TrickSecondary", "AutoTrap", "LikesFood", "LovesFood", "DislikesFood", "HatesFood", "Bait", "Unblock"});
  EnumOf(tip, "Weather", {"Fair", "Cloudy", "Rain", "Fog"});

  // Classes and components.
  EnumOf(tip, "InteractButton", {"A", "B", "X", "Y"});
  EnumOf(tip, "SignpostColour", {"Orange", "Blue", "Purple", "Yellow", "Lime", "Red", "Pink", "Green"});
  EnumOf(tip, "SignpostImage", {"Same", "PlayAGarden", "Tutorial", "Safeguards", "LiveGarden", "SystemLink", "PlayerStatus", "JustForFun", "Credits"});
  EnumOf(tip, "SignpostAction", {"None", "Event", "LoadWorld", "PlayAGarden", "Tutorial", "Safeguards", "LiveGarden", "SystemLink", "PlayerStatus", "JustForFun", "Credits"});
  EnumOf(tip, "CursorColourApplies", {"EmptyCursor", "OverrideTools"});
  EnumOf(tip, "CursorColourStyle", {"Basic", "Advanced"});
  EnumOf(tip, "LightKind", {"Point", "Spot"});

  // Assets.
  EnumOf(tip, "StarLeafColour", {"Green", "Red", "Orange", "Yellow", "Lime", "Blue", "Purple", "Pink"});
  EnumOf(tip, "StarLeafSlot", {"Auto", "Up", "UpRight", "Right", "DownRight", "Down", "DownLeft", "Left", "UpLeft"});
  EnumOf(tip, "StarMenuMode", {"New", "Inject", "Override"});
  EnumOf(tip, "StarMenuRing", {"Pinata", "Helper", "Plant", "Crate", "Home", "Object", "Nothing"});
  EnumOf(tip, "ShopCatalogMode", {"New", "Append"});
  EnumOf(tip, "ShopCatalogTarget", {"StockType", "Catalog"});
  EnumOf(tip, "Shop", {"GeneralStore", "PostOffice", "Doctor", "Inn", "Builder", "PetShop", "Tinker", "Hunter", "Langston", "None"});
  EnumOf(tip, "TinkerThing", {"Tag", "Class"});
  EnumOf(tip, "TinkerWhen", {"WhenReady", "AnyTime"});
  EnumOf(tip, "TinkerOutcome", {"GameOdds", "AlwaysWorks"});
  EnumOf(tip, "TinkerPrice", {"TheGames", "Fixed"});
  EnumOf(tip, "TinkerQuality", {"Bronze", "Silver", "Gold"});
  EnumOf(tip, "RequirementTarget", {"Pinata", "MasterRomancer", "Award", "Achievement"});
  EnumOf(tip, "PinataRequirement", {"Appear", "Visit", "Eat", "Romance", "Home", "Resident", "Drink", "Initial", "PestEat", "Produce", "Evolve", "Mature", "SpecialAbility", "Variant1", "Variant2", "Variant3", "RomanceHybrid", "TrickPrimary", "TrickSecondary", "AutoTrap", "LikesFood", "LovesFood", "DislikesFood", "HatesFood", "Bait", "Unblock"});
  EnumOf(tip, "RequirementStep", {"And", "Or", "Not", "Open", "Close", "Level", "LocalLevel", "GardenHas", "HasEaten", "Surface", "SurfaceMix", "SurfaceGroup", "InGarden", "Wearing", "OnlyFor", "Target", "TargetGroup", "Room", "Never", "Raw"});
  EnumOf(tip, "RequirementGarden", {"Main", "Pinarctic", "DessertDesert"});
  EnumOf(tip, "RomanceMazeObjectKind", {"RedBomb", "BlueBomb", "Heart"});
  EnumOf(tip, "RomanceMazeTurn", {"Straight", "Circle", "CircleReversed"});
  EnumOf(tip, "SoundCategory", {"Sfx", "Music", "Speech"});
  EnumOf(tip, "TagShapeKind", {"Background", "Border", "Pattern", "Picture"});

  // What a class's or an asset's own script can start with, fired once the feature behind each is there.
  tip.Event("avatar_hover_started");
  tip.Args("avatar_hover_started", {"avatar"});
  tip.Event("avatar_hover_ended");
  tip.Args("avatar_hover_ended", {"avatar"});
  tip.Event("avatar_interacted");
  tip.Args("avatar_interacted", {"avatar", "button:InteractButton"});
  tip.Event("signpost_chosen");
  tip.Args("signpost_chosen", {"signpost:Avatar"});
  tip.Event("star_leaf_pressed");
  tip.Args("star_leaf_pressed", {"leaf", "pinata:Avatar?"});
  tip.Event("star_leaf_hovered");
  tip.Args("star_leaf_hovered", {"leaf", "pinata:Avatar?"});
  tip.Event("catalog_action_bought");
  tip.Args("catalog_action_bought", {"catalog", "action"});
}

}  // namespace detip::native::modding::names
