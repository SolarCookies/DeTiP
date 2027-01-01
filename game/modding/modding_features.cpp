#include "game/modding/modding_features.h"

#include "game/budget/budget.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/items/item_asset.h"
#include "game/modding/items/item_register.h"
#include "game/modding/modding_game.h"
#include "game/modding/modding_species.h"
#include "game/modding/materials/materials.h"
#include "game/modding/mazes/mazes.h"
#include "game/modding/models/models.h"
#include "game/modding/names/names.h"
#include "game/modding/packets/packet_things.h"
#include "game/modding/packets/packets_feature.h"
#include "game/modding/pinatas/pinata_asset.h"
#include "game/modding/pinatas/pinata_register.h"
#include "game/modding/strategies/strategy_asset.h"
#include "game/modding/variants/variant_feature.h"
#include "game/modding/worlds/mod_worlds.h"

namespace detip::native::modding {

namespace {

// Every feature, in the order each step runs them. A feature's functions are declared in a header of its own folder
// (game/modding/<feature>). The packets come before the names, whose shop catalogs name a packet, and the names
// before the species, whose table's rows have a class. The items and the mazes come before the pinatas, which live
// in homes and romance in mazes.
constexpr feature_s kFeatures[] = {
    {.name = "game", .declare = DeclareGame},
    {.name = "models", .declare = models::DeclareModels},
    {.name = "materials", .makeAssets = materials::ReadMaterials},
    {.name = "mazes", .makeAssets = mazes::MakeMazes},
    {.name = "items", .declare = items::DeclareItems, .tags = items::AddTags, .makeAssets = items::MakeAssets},
    {.name = "pinatas", .declare = pinatas::DeclarePinatas, .tags = pinatas::AddTags, .makeAssets = pinatas::MakeAssets},
    {.name = "strategies", .declare = strategies::DeclareStrategies, .makeAssets = strategies::AddStrategies},
    {.name = "packets", .declare = packets::DeclareFeature, .tags = packets::AddTags, .makeAssets = packets::MakeAssets, .worldLeft = packets::WorldLeft},
    {.name = "names", .declare = names::Declare, .ready = names::ReportUnused},
    {.name = "worlds", .declare = worlds::DeclareWorlds, .tags = worlds::AddTags, .makeAssets = worlds::MakeAssets, .worldEntered = worlds::WorldEntered},
    {.name = "avatars", .ready = avatars::Ready, .tick = avatars::Tick, .worldEntered = avatars::ObjectsOfWorld},
    {.name = "species", .declare = DeclareSpecies, .worldEntered = SpeciesWorldEntered},
    {.name = "budget", .ready = budget::TakeModTags},
    {.name = "variants", .declare = variants::DeclareVariants, .makeAssets = variants::ReadVariants, .tick = variants::TickVariants},
};

}  // namespace

std::span<const feature_s> Features() {
  return kFeatures;
}

}  // namespace detip::native::modding
