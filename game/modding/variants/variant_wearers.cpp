#include "game/modding/variants/variant_wearers.h"

#include <atomic>
#include <format>
#include <mutex>
#include <shared_mutex>
#include <string_view>
#include <utility>

#include "fabric/content/content.h"
#include "game/actor/actor.h"
#include "game/app/app_scene_types.h"
#include "game/avatar/avatar_types.h"
#include "game/game/game.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/modding/modding.h"
#include "game/modding/modding_species.h"
#include "game/modding/modding_world.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_notes.h"
#include "game/modding/variants/variant_traits.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

constexpr const char* kSavePart = "custom_variants";
constexpr int32_t kAnimalClass = 0;  // supportPinataTagClass_e
constexpr float kBlendStart = 0.0f;
constexpr float kBlendDone = 1.0f;

struct Table {
  std::shared_mutex mutex;
  WearerNotes notes;
  std::atomic<bool> any = false;  // whether there is one, for the pinatas of a game without
  bool justRead = false;          // read from a save whose pinatas may not all be there yet

  // Under the lock, after the notes were changed.
  void Changed() { any = !notes.Empty(); }
};

Table& Wearers() {
  static Table table;
  return table;
}

WearerId IdOf(const avatar::avatarInst_s* actor) {
  const obj::gameIdComplete_s& id = actor->objectInstance._id.complete;
  return {.id = id.id, .key = static_cast<int8_t>(id.key), .session = id.save};
}

// The pinata's entry; null for none and for one of another species, whose number this pinata has taken over. Under the lock.
Wearer* Find(Table& table, const avatar::avatarInst_s* actor) {
  const auto found = table.notes.wearers.find(IdOf(actor));
  return found != table.notes.wearers.end() && found->second.tag == actor->_pinata.tag ? &found->second : nullptr;
}

// One whose variant lives in the garden whatever it has moves in.
void MoveIn(avatar::avatarInst_s* actor, const Requirement& requirement) {
  if (requirement.traits.resident && support::pinata_animal::BodyFlag(support::pinata_animal::Body(actor), pinataactor::kFlagResident) == 0) {
    support::supportPinataMsg_Send_SetResident(actor, 1, 1);
  }
}

// The pinata of the species with this id, however often it was saved: its id counts its saves too, up to about 15, and starts over.
avatar::avatarInst_s* OwnerOf(const WearerId& id, int32_t tag) {
  constexpr uint8_t kMostSaves = 20;
  obj::gameIdComplete_s number{.id = static_cast<uint16_t>(id.id), .key = static_cast<uint8_t>(id.key), .save = static_cast<uint8_t>(id.session)};
  for (number.unknown_03 = 0; number.unknown_03 <= kMostSaves; ++number.unknown_03) {
    if (avatar::avatarInst_s* const owner = game::gameIdFindOwner(&number, 0u, 1u); owner != nullptr && owner->_pinata.tag == tag) {
      return owner;
    }
  }
  return nullptr;
}

void SetSpecies(Wearer& wearer, int32_t tag) {
  wearer.tag = tag;
  wearer.species = tags::Info(tag).mod != nullptr ? SpeciesRowOf(tag) : std::string();
}

void Put(const avatar::avatarInst_s* actor, Wearer wearer) {
  SetSpecies(wearer, actor->_pinata.tag);
  Table& table = Wearers();
  std::unique_lock lock(table.mutex);
  table.notes.Put(IdOf(actor), std::move(wearer));
  table.Changed();
}

std::string Save() {
  Table& table = Wearers();
  std::shared_lock lock(table.mutex);
  return WriteNotes(table.notes);
}

// With no mod on, when the table isn't read or saved: the pinata is noted straight in what the save keeps for the mods.
void NoteForLater(const avatar::avatarInst_s* actor, Wearer wearer) {
  SetSpecies(wearer, actor->_pinata.tag);
  WorldSaveChangeKept(kSavePart, [&](std::string_view kept) {
    WearerNotes notes = ReadNotes(kept);
    notes.Put(IdOf(actor), std::move(wearer));
    return WriteNotes(notes);
  });
}

void Restore(std::string_view text) {
  WearerNotes notes = ReadNotes(text);
  size_t missing = 0;
  for (auto& [id, wearer] : notes.wearers) {
    if (!wearer.species.empty()) {
      wearer.tag = SpeciesTagOf(wearer.species);
    }
    wearer.requirement = LoadedVariantAssets().FindRequirement(wearer.variant);
    missing += wearer.requirement == nullptr ? 1 : 0;
  }
  if (!notes.wearers.empty()) {
    platform::LogInfo("variants: {} custom variants in the save{}", notes.wearers.size(), missing == 0 ? "" : std::format(", {} of them plain until their mod is back", missing));
  }
  Table& table = Wearers();
  std::unique_lock lock(table.mutex);
  table.notes = std::move(notes);
  table.Changed();
  table.justRead = table.any;
}

// One that went while its mod was off, which the garden may have another of.
void Forget(const Wearer& wearer) {
  const std::string species = !wearer.species.empty() ? wearer.species : SpeciesRowOf(wearer.tag);
  const bool another = !wearer.changing && VariantFreed(wearer.variant, species);
  platform::LogInfo("variants: the {} that was {} went while its mod was off and is forgotten{}", species, wearer.variant, another ? "; the garden may have another" : "");
}

// Whether it is a mod's variant already, its mod loaded or not.
bool IsNoted(const avatar::avatarInst_s* actor) {
  Table& table = Wearers();
  std::shared_lock lock(table.mutex);
  const Wearer* const wearer = Find(table, actor);
  return wearer != nullptr && !wearer->changing;
}

}  // namespace

void VariantWearersDeclare() {
  fabric::content::DeclareWorldSavePart({.name = kSavePart, .save = Save, .restore = Restore});
}

void VariantAfterLoad() {
  Table& table = Wearers();
  if (!table.justRead) {
    return;
  }
  const garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr || garden->scene == nullptr || garden->scene->mode != scene::kSceneModePlay) {
    return;
  }
  table.justRead = false;
  for (avatar::avatarInst_s* const pinata : VariantWearers()) {
    MoveIn(pinata, *VariantWornBy(pinata));
  }
  std::unique_lock lock(table.mutex);
  for (const Wearer& wearer : std::exchange(table.notes.gone, {})) {
    Forget(wearer);
  }
  // A pinata that waits for its mod or for space isn't gone, though nobody has its number meanwhile.
  if (!tags::GardenDormant().Any()) {
    std::erase_if(table.notes.wearers, [](const auto& entry) {
      const auto& [id, wearer] = entry;
      const bool gone = OwnerOf(id, wearer.tag) == nullptr;
      if (gone) {
        Forget(wearer);
      }
      return gone;
    });
  }
  table.Changed();
}

const Requirement* VariantWornBy(const avatar::avatarInst_s* actor) {
  Table& table = Wearers();
  if (!table.any) {
    return nullptr;
  }
  std::shared_lock lock(table.mutex);
  const Wearer* const wearer = Find(table, actor);
  return wearer != nullptr && !wearer->changing ? wearer->requirement : nullptr;
}

std::vector<avatar::avatarInst_s*> VariantWearers() {
  std::vector<avatar::avatarInst_s*> pinatas;
  Table& table = Wearers();
  if (!table.any) {
    return pinatas;
  }
  std::shared_lock lock(table.mutex);
  for (const auto& [id, wearer] : table.notes.wearers) {
    if (wearer.requirement == nullptr || wearer.changing) {
      continue;
    }
    if (avatar::avatarInst_s* const pinata = OwnerOf(id, wearer.tag); pinata != nullptr) {
      pinatas.push_back(pinata);
    }
  }
  return pinatas;
}

bool VariantIsChanging(const avatar::avatarInst_s* actor) {
  Table& table = Wearers();
  if (!table.any) {
    return false;
  }
  std::shared_lock lock(table.mutex);
  const Wearer* const wearer = Find(table, actor);
  return wearer != nullptr && wearer->changing && wearer->requirement != nullptr;
}

void VariantBegin(const avatar::avatarInst_s* actor, const Requirement& requirement) {
  Put(actor, {.variant = requirement.path, .requirement = &requirement, .changing = true});
}

bool VariantPutOn(avatar::avatarInst_s* actor) {
  if (!VariantIsChanging(actor)) {
    return false;
  }
  const Requirement* requirement = nullptr;
  {
    Table& table = Wearers();
    std::unique_lock lock(table.mutex);
    Wearer& wearer = *Find(table, actor);
    wearer.changing = false;
    requirement = wearer.requirement;
  }
  support::pinata_animal::PinataActorOf(actor)->variantColBlendTimer = kBlendStart;
  VariantSettle(actor, *requirement);
  platform::LogInfo("variants: a {} is {} now", support::supportPinataTagName(actor->_pinata.tag), requirement->path);
  return true;
}

bool VariantPutOnGiven(avatar::avatarInst_s* actor, const Requirement& requirement) {
  if (tags::Info(actor->_pinata.tag).tagClass != kAnimalClass || obj::objInstIsDerivedFrom(&actor->objectInstance, actor::kDefIdActor) == 0 || IsNoted(actor)) {
    return false;
  }
  Put(actor, {.variant = requirement.path, .requirement = &requirement});
  support::pinata_animal::PinataActorOf(actor)->variantColBlendTimer = kBlendDone;
  VariantSettle(actor, requirement);
  platform::LogInfo("variants: a {} is {} from now on", support::supportPinataTagName(actor->_pinata.tag), requirement.path);
  return true;
}

void VariantTakeOff(const avatar::avatarInst_s* actor) {
  Table& table = Wearers();
  if (!table.any) {
    return;
  }
  std::unique_lock lock(table.mutex);
  if (const Wearer* const wearer = Find(table, actor); wearer != nullptr && wearer->requirement != nullptr) {
    table.notes.wearers.erase(IdOf(actor));
    table.Changed();
  }
}

std::u16string VariantPacked(const avatar::avatarInst_s* actor) {
  Table& table = Wearers();
  if (!table.any) {
    return {};
  }
  std::shared_lock lock(table.mutex);
  const Wearer* const wearer = Find(table, actor);
  if (wearer == nullptr || wearer->changing || wearer->requirement == nullptr) {
    return {};
  }
  std::u16string packed;
  for (const char c : wearer->variant) {
    packed.push_back(static_cast<unsigned char>(c));
  }
  return packed;
}

void VariantUnpacked(avatar::avatarInst_s* actor, std::u16string_view packed) {
  std::string variant;
  for (const char16_t c : packed) {
    variant.push_back(static_cast<char>(c));
  }
  const Requirement* const requirement = LoadedVariantAssets().FindRequirement(variant);
  platform::LogInfo("variants: a {} comes out of a crate as {}{}", support::supportPinataTagName(actor->_pinata.tag), variant, requirement != nullptr ? "" : ", plain until its mod is back");
  Wearer wearer{.variant = std::move(variant), .requirement = requirement};
  if (Active()) {
    Put(actor, std::move(wearer));
  } else {
    NoteForLater(actor, std::move(wearer));
  }
  support::pinata_animal::PinataActorOf(actor)->variantColBlendTimer = kBlendDone;
  if (requirement != nullptr) {
    MoveIn(actor, *requirement);
  }
}

std::vector<std::string> VariantsInSave() {
  std::vector<std::string> variants;
  Table& table = Wearers();
  std::shared_lock lock(table.mutex);
  for (const auto& [id, wearer] : table.notes.wearers) {
    if (!wearer.changing) {
      variants.push_back(wearer.variant);
    }
  }
  return variants;
}

uint32_t VariantFingerprint(const avatar::avatarInst_s* actor) {
  Table& table = Wearers();
  if (!table.any) {
    return 0;
  }
  std::shared_lock lock(table.mutex);
  const Wearer* const wearer = Find(table, actor);
  if (wearer == nullptr) {
    return 0;
  }
  uint32_t hash = 2166136261u;  // FNV-1a
  for (const char c : Lowered(wearer->variant)) {
    hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
  }
  return (hash << 1) | (wearer->changing ? 1u : 0u) | 0x80000000u;
}

}  // namespace detip::native::modding::variants
