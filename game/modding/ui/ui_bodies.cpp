#include "game/modding/ui/ui_bodies.h"

#include <algorithm>
#include <array>
#include <format>
#include <tuple>
#include <utility>

#include "assets/asset_made_store.h"
#include "fabric/names.h"
#include "fabric/ui/widgets.h"
#include "game/modding/modding_species.h"
#include "game/modding/ui/stage/stage_textures.h"
#include "game/modding/variants/variant_assets.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::modding::ui {

namespace {

using fabric::ui::ThingBody;
using fabric::ui::ThingLook;
using fabric::ui::Wearable;

constexpr std::string_view kAnimal = "actor_animal";
constexpr std::string_view kEgg = "avatar_egg";
constexpr std::string_view kAccessory = "avatar_accessory";
constexpr std::string_view kModelType = "model";
constexpr std::string_view kClipType = "anim";

// What the game makes in code rather than says in a file: every egg is one model, with a texture of its species over its
// light (entity_avatar_pinata_egg.cpp).
constexpr std::string_view kEggModel = "aid_model_pinata_avatar_egg_default";
constexpr std::string_view kEggSlot = "Bever_Egg_Light";
constexpr const char* kUsual = "Usual";

// Where an accessory is worn, by its number in the stats. The game has no words for them: these are after what is worn there.
constexpr std::array<std::string_view, 13> kPlaces = {"Head", "Eyes", "Ears", "Nose", "Mouth", "Neck", "Arms", "", "Chest", "Back", "", "Feet", "Medal"};

std::string PlaceNamed(int worn_at) {
  const bool named = worn_at >= 0 && static_cast<size_t>(worn_at) < kPlaces.size() && !kPlaces[static_cast<size_t>(worn_at)].empty();
  return named ? std::string(kPlaces[static_cast<size_t>(worn_at)]) : std::format("Place {}", worn_at);
}

bool IsThere(std::string_view asset) { return assets::ServiceIndex().FindName(asset) >= 0; }

// The assets of a type a name stands for: itself, or all that begin as it does before its *.
std::vector<std::string> Named(std::string_view name, std::string_view type) {
  std::vector<std::string> names;
  if (!name.ends_with('*')) {
    if (IsThere(name)) {
      names.emplace_back(name);
    }
    return names;
  }
  name.remove_suffix(1);
  const assets::Index& index = assets::ServiceIndex();
  for (uint32_t i = 0; i < index.Count(); ++i) {
    if (const assets::IndexRow& row = index.Row(i); row.type == type && row.name.starts_with(name) && row.name.find('#') == std::string::npos) {
      names.push_back(row.name);
    }
  }
  std::ranges::sort(names);
  return names;
}

std::vector<std::string> ModelsOf(const ThingFacts& facts) {
  if (facts.kind == kEgg) {
    return {std::string(kEggModel)};
  }
  return Named(facts.kind == kAccessory ? std::format("aid_accessorymodel_pinata_default_{}", facts.word) : facts.model, kModelType);
}

// When a mod's look is worn, by what it takes the place of.
std::string WhenWorn(const variants::Requirement& requirement) {
  switch (requirement.replaces) {
    case variants::Replaces::kNew: return requirement.item.empty() ? "A variant of the mod's own" : "A variant of the mod's own, for eating: " + requirement.item;
    case variants::Replaces::kWild: return "In place of its wild colours";
    case variants::Replaces::kResident: return "In place of its colours as a resident";
    case variants::Replaces::kVariant1: return "In place of the game's variant 1";
    case variants::Replaces::kVariant2: return "In place of the game's variant 2";
    case variants::Replaces::kVariant3: return "In place of the game's variant 3";
  }
  return {};
}

void AddAnimalLooks(int32_t tag, const ThingFacts& facts, std::vector<ThingLook>& looks) {
  looks.push_back({.name = "Wild", .help = "Before it is a resident of the garden", .wild = true});
  std::string requirements = facts.requirements;
  if (requirements.ends_with('*')) {
    requirements.pop_back();
  }
  for (size_t i = 0; i < facts.variant_colours.size(); ++i) {
    if (facts.variant_colours[i] > 0) {
      std::string item = std::format("{}variant{}", requirements, i + 1);
      looks.push_back({.name = std::format("Variant {}", i + 1), .help = "One of the game's variants of it", .item = IsThere(item) ? std::move(item) : std::string(), .colour = facts.variant_colours[i]});
    }
  }
  for (const variants::Requirement& requirement : variants::LoadedVariantAssets().requirements) {
    if (SpeciesTagOf(requirement.pinata) == tag) {
      looks.push_back({.name = requirement.path.substr(requirement.path.rfind('/') + 1), .help = WhenWorn(requirement), .asset = requirement.path, .wild = requirement.replaces == variants::Replaces::kWild});
    }
  }
}

std::vector<ThingLook> LooksOf(int32_t tag, const ThingFacts& facts, const std::vector<std::string>& models) {
  std::vector<ThingLook> looks{{.name = kUsual}};
  if (facts.kind == kEgg) {
    if (std::string light = std::format("aid_texture_pinata_avatar_egg_{}_light", facts.word); IsThere(light)) {
      looks.front().textures.emplace_back(kEggSlot, std::move(light));
    }
  }
  if (facts.kind == kAnimal) {
    AddAnimalLooks(tag, facts, looks);
  }
  for (Coat& coat : models.empty() ? std::vector<Coat>() : CoatsOf(models.front())) {
    looks.push_back({.name = fabric::ui::Readable(coat.name), .help = "Other textures the game has for it", .textures = std::move(coat.textures)});
  }
  return looks;
}

}  // namespace

void BodyIndex::Build(std::span<const TaggedThing> things) {
  things_.clear();
  accessories_.clear();
  for (const TaggedThing& one : things) {
    things_.emplace(one.thing.path, Known{.tag = one.tag, .facts = one.facts});
    if (one.facts.kind == kAccessory) {
      accessories_.push_back({.name = one.thing.name, .path = one.thing.path, .word = one.facts.word, .worn_at = one.facts.worn_at});
    }
  }
  std::ranges::sort(accessories_, {}, [](const Accessory& one) { return std::tie(one.worn_at, one.name); });
}

ThingBody BodyIndex::BodyOf(std::string_view path, const ClipIndex& clips) const {
  ThingBody body;
  const auto found = things_.find(std::string(path));
  if (found == things_.end()) {
    return body;
  }
  const Known& thing = found->second;
  body.models = ModelsOf(thing.facts);
  body.scale = thing.facts.scale > 0.0f ? thing.facts.scale : 1.0f;
  body.clips = Named(thing.facts.clips, kClipType);
  if (body.clips.empty() && !body.models.empty()) {
    body.clips = clips.ClipsOf(body.models.front());
  }
  body.looks = LooksOf(thing.tag, thing.facts, body.models);
  body.wearables = WearablesOf(thing);
  return body;
}

// Those that have a model for its species (support_pinata_accessory.cpp).
std::vector<Wearable> BodyIndex::WearablesOf(const Known& thing) const {
  std::vector<Wearable> wearables;
  if (thing.facts.kind != kAnimal) {
    return wearables;
  }
  const std::string species = fabric::Lower(support::supportPinataTagGetResourceName(support::supportPinataAnimalGetBaseTag(thing.tag)));
  for (const Accessory& accessory : accessories_) {
    if (std::string model = std::format("aid_accessorymodel_pinata_avatar_animal_{}_{}", species, accessory.word); IsThere(model)) {
      wearables.push_back({.name = accessory.name, .place = PlaceNamed(accessory.worn_at), .thing = accessory.path, .model = std::move(model)});
    }
  }
  return wearables;
}

}  // namespace detip::native::modding::ui
