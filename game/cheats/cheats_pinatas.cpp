// cheats, native only: Immune Pinatas, No Fights, Always Visit, Always Reside, Always Romanceable, Undoable Variants, Always Trap, No Ruffians, No Pesters, Always Happy (cheats.h, cheats_pinatas.h, docs/native_cheats.md).
//
// Each cheat answers the game's own code at the point stage 1 hooks (src/modding/cheats/cheats_pinatas.cpp), so the
// game asks it live and gets its own rules back the moment the cheat is off. None writes the save.
//
// Immune Pinatas. Every way a pinata falls ill sets its health to a quarter through supportPinataMsg_Send_SetHealth
// (message 457): a poisonous food, a weed, seed or sweet eaten, the wretched happy meter, losing a fight, a pest's
// poison, too many shovel hits. Below a half the body's handler makes it sick and the Sick strategy follows; at a half
// or more it is cured. So a health below a half is refused, and the doctor's cure (1) still goes through. (Stage 1 lets
// the health another box sends through; the native program has no co-op yet.)
//
// No Fights. A fight is a fight controller the scene's factory makes for two pinatas: through
// supportPinataAnimalTryToFight (a rival met or approached, a rampage, a guarded baby, a pest's fight) or
// supportPinataActorTryToAttack (a ruffian or a guard going for its target). Both refused make no fight; their callers
// already take a refusal, as the game refuses a target that cannot fight. The strategies that set out only to fight
// (ApproachRival, RuffianPickFight, PestStartFight) are not chosen either. PlayFight, the pinatas' play game, stays.
//
// Always Visit, Always Reside, Always Romanceable. requirementsMet runs a requirement wherever the game asks one. A
// requirement is one of the cheats' when a tag's requirements unit holds it in one of their slots: 0 approach and 1
// enter (the species appears, then comes in), 5 resident, 3 mate and 16 mate hybrid; the just for fun mode's own visit
// and resident requirements count too. Whatever the slot holds is met while its cheat is on and evaluated again once
// it is off; nothing is rewritten. A visit requirement with a DoesNotJustComeIn test is left to the game: that species
// never comes by itself.
//
// Undoable Variants. A variant stays the variant it became: the game lets only a pinata that is no variant change into
// one (supportPinataAnimalEvolveGetTypePossible asks supportPinataAnimalIsVariant first). The cheat adds the way back:
// a variant that drinks milk, when the meal made no change possible, fades back to its own colours at the rate the game
// fades a variant in, then loses its variant colour and can become any variant again. Not when milk is one of its
// species' variant items: milk would make it that variant again. A fade started finishes even if the cheat is turned
// off meanwhile.
//
// Always Trap Pinatas. A pinata walking into a baited trap is caught by a roll against the manager's catch chance
// (trapsManagerWillAnimalBeTrapped, sure for pests) and may still get away by a roll against the escape table
// (trapsManagerCanAnimalEscape). A trap left behind with its bait catches by itself once its time runs out
// (meProcessExpiredTrap), by a roll against the expired trap's chance. The cheat makes every catch sure and every
// escape fail, and the expired trap's chance 100 for that roll only.
//
// No Ruffians, No Pesters. The ruffians controller brings the four ruffians (390 to 393) and Professor Pester (403),
// who comes with them. While scarer props are out (its numSwordsInGarden) no ruffian but Professor Pester is queued,
// the queued ones are dropped, random visits stop and every ruffian in the garden leaves, all but the ones freeing a
// helper. No Ruffians answers that question yes wherever the controller asks it; the count itself stays the game's.
// No Pesters keeps Professor Pester away: never queued, and one in the garden leaves as a ruffian leaves (behaviour
// state 9). His first game self (Helper_dastardos, 402) is never made, and no sour pinata (an animal with "pest" in its
// name, supportPinataTagIsPest) is brought by the visitor generator. Sours already in the garden stay.
//
// Always Happy. A pinata's happiness is its happy meter's value, -13 to 13 (entityBodyPinataHappyMeterGetValue), and
// everything that follows from it asks that value: its mode (romance mood, crying, the wretched mode that makes it
// ill), the mode flags its strategies read, the juice's happiest mark. So the value reads 13 for every pinata animal
// with a meter that is not a sour, as the game itself makes it for an adult once the player has stat 9217. The meter's
// events still come and go underneath, so the game's value is back the moment the cheat is off. Its face follows the
// meter's events (meWretchedTick weights the happy and sad blend shapes by their sum), which also read 13. The sweet
// and sour meter is a meter of its own and stays the game's.

#include "game/cheats/cheats_pinatas.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/modding/variants/variant_traits.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/modding/variants/variant_meals.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

using avatar::avatarInst_s;
using requirements::reqAnimal_Structure_s;

constexpr int32_t kTagClassAnimal = 0;

// Immune Pinatas

constexpr float kSickBelow = 0.5f;

// Always Visit, Always Reside, Always Romanceable

// The requirement slots of a tag's unit (reqAnimalSet_e) the cheats meet.
constexpr uint32_t kRequirementApproach = 0;
constexpr uint32_t kRequirementEnter = 1;
constexpr uint32_t kRequirementMate = 3;
constexpr uint32_t kRequirementResident = 5;
constexpr uint32_t kRequirementMateHybrid = 16;

enum Kind : uint8_t { kVisit = 1, kReside = 2, kRomance = 4 };

constexpr Kind kKinds[] = {kVisit, kReside, kRomance};
constexpr Cheat kKindCheats[] = {Cheat::kAlwaysVisit, Cheat::kAlwaysReside, Cheat::kAlwaysRomanceable};

struct Slot {
  uint32_t index;
  Kind kind;
};

constexpr Slot kSlots[] = {
    {kRequirementApproach, kVisit},
    {kRequirementEnter, kVisit},
    {kRequirementResident, kReside},
    {kRequirementMate, kRomance},
    {kRequirementMateHybrid, kRomance},
};

// A requirement held in a cheat's slot: the kinds of slot it fills and the tag of the first unit seen holding it.
struct SlotRequirement {
  uint8_t kinds = 0;
  int32_t tag = 0;
};

// The requirements the units' slots hold, by address. Built again once a unit is made or the units close.
struct SlotRequirements {
  std::unordered_map<const reqAnimal_Structure_s*, SlotRequirement> held;
  bool built = false;
  uint8_t logged = 0;  // the kinds whose cheat met a requirement, logged once
};

SlotRequirements gSlots;

// Whether the requirement has a DoesNotJustComeIn test: the species never comes by itself.
bool NeverComesIn(const reqAnimal_Structure_s* requirement) {
  for (const reqAnimal_Structure_s* entry = requirement; entry->type != requirements::kEntryEnd; ++entry) {
    if (entry->type == requirements::kEntryDoesNotJustComeIn) {
      return true;
    }
  }
  return false;
}

void Mark(const reqAnimal_Structure_s* requirement, Kind kind, int32_t tag) {
  if (requirement == nullptr || (kind == kVisit && NeverComesIn(requirement))) {
    return;
  }
  SlotRequirement& held = gSlots.held[requirement];
  if (held.kinds == 0) {
    held.tag = tag;
  }
  held.kinds |= kind;
}

void BuildSlots() {
  gSlots.held.clear();
  gSlots.built = true;
  const requirements::requirementsManager_s& manager = requirements::requirementsGetWorkspace()->manager;
  if (manager.initialised == 0 || manager.lookup == nullptr) {
    return;
  }
  for (uint32_t tag = 0; tag < static_cast<uint32_t>(tags::End()); ++tag) {
    const requirements::requirementsManagerUnit_s* unit = manager.lookup[tag];
    if (unit == nullptr || unit->tag != static_cast<int32_t>(tag)) {
      continue;
    }
    for (const Slot& slot : kSlots) {
      Mark(unit->requirements[slot.index], slot.kind, unit->tag);
    }
    Mark(unit->justForFun1, kVisit, unit->tag);
    Mark(unit->justForFun5, kReside, unit->tag);
  }
}

uint8_t WantedKinds() {
  return (cheatsOn(Cheat::kAlwaysVisit) ? kVisit : 0) | (cheatsOn(Cheat::kAlwaysReside) ? kReside : 0) | (cheatsOn(Cheat::kAlwaysRomanceable) ? kRomance : 0);
}

// The first requirement each cheat meets this run.
void LogMet(const SlotRequirement& held, uint8_t met) {
  for (size_t i = 0; i < std::size(kKinds); ++i) {
    if ((met & kKinds[i]) == 0 || (gSlots.logged & kKinds[i]) != 0) {
      continue;
    }
    gSlots.logged |= kKinds[i];
    const CheatInfo& info = cheatsAll()[static_cast<size_t>(kKindCheats[i])];
    platform::LogInfo("cheats: {}: {}'s requirement met, the first of this run", info.label, support::supportPinataTagName(held.tag));
  }
}

// Undoable Variants

constexpr const char* kMilk = "Produce_milk";
constexpr uint32_t kRequirementVariantFirst = 13;  // the three variants' requirements, 13 to 15
constexpr uint32_t kVariants = 3;
constexpr int32_t kEventEaten = 9;                 // requirementsEvents_e: has eaten
constexpr int32_t kNoColour = -1;
constexpr float kFadeRate = 0.15f;                 // a second, as pinataactorTickInst fades a variant in (0x82161138)

// A variant on its way back to its own colours: its game id number (the address may be another actor's later) and how
// far its colour still shows.
struct Revert {
  uint16_t id = 0;
  float blend = 1.0f;
};

struct Variants {
  std::unordered_map<const avatarInst_s*, Revert> reverting;
  const garden::gardenMain_s* garden = nullptr;  // the garden the fades belong to
};

Variants gVariants;

int32_t Milk() {
  static const int32_t milk = support::supportPinataTagGetFromShortName(kMilk);
  return milk;
}

uint16_t IdOf(const avatarInst_s* actor) {
  return actor->objectInstance._id.complete.id;
}

// A food counts as milk when it is milk's tag or another of its name.
bool IsMilk(int32_t food) {
  const int32_t milk = Milk();
  return food == milk || std::strcmp(support::supportPinataTagGetShortestName(food), support::supportPinataTagGetShortestName(milk)) == 0;
}

// Whether milk is one of the actor's variant items: an eat event or a target its variant requirements ask for, or what a
// mod's variant of its species does.
bool MilkIsVariantItem(avatarInst_s* actor) {
  if (modding::variants::IsVariantItemOf(actor->_pinata.tag, Milk())) {
    return true;
  }
  const requirements::requirementsManagerUnit_s* unit = support::pinata_animal::ActorJuice(actor)->requirementsUnit;
  for (uint32_t i = 0; i < kVariants; ++i) {
    const reqAnimal_Structure_s* requirement = requirements::requirementsManagerLookUp(unit, kRequirementVariantFirst + i);
    if (requirement == nullptr) {
      continue;
    }
    if (requirements::requirementsGetIsEventRequirement(requirement, kEventEaten, Milk()) != 0 || requirements::requirementGetIsItemATargetOf(requirement, Milk(), 0) != 0) {
      return true;
    }
  }
  return false;
}

// Always Trap Pinatas

constexpr int32_t kSureChance = 100;

// No Ruffians, No Pesters

constexpr int32_t kTagProfessorPester = 403;
constexpr int32_t kBehaviourFirstPresent = 1;  // wandering outside, trying to enter, entering, in the garden
constexpr int32_t kBehaviourLastPresent = 4;
constexpr int32_t kBehaviourLeave = 9;

// Always Happy

constexpr int32_t kFullHappiness = 13;

// Each cheat's first act this run, logged once.
struct Logged {
  bool immune = false;
  bool noFights = false;
  bool trapCatch = false;
  bool trapExpired = false;
  bool noRuffians = false;
  bool pesterQueued = false;
  bool pesterHome = false;
  bool sour = false;
  std::unordered_set<int32_t> happy;  // by tag
};

Logged gLogged;

}  // namespace

bool cheatsImmuneRefusesHealth(avatarInst_s* target, float health) {
  if (!cheatsOn(Cheat::kImmunePinatas) || !(health < kSickBelow)) {
    return false;
  }
  if (!gLogged.immune) {
    gLogged.immune = true;
    platform::LogInfo("cheats: Immune Pinatas: {} kept from falling ill (health {:.2f} refused)", target != nullptr ? support::supportPinataTagName(target->_pinata.tag) : "a pinata", health);
  }
  return true;
}

bool cheatsNoFights() {
  if (!cheatsOn(Cheat::kNoFights)) {
    return false;
  }
  if (!gLogged.noFights) {
    gLogged.noFights = true;
    platform::LogInfo("cheats: No Fights: a fight refused, or a strategy that sets out to fight not chosen");
  }
  return true;
}

bool cheatsRequirementMet(const reqAnimal_Structure_s* requirement) {
  const uint8_t wanted = WantedKinds();
  if (wanted == 0 || requirement == nullptr) {
    return false;
  }
  if (!gSlots.built) {
    BuildSlots();
  }
  const auto found = gSlots.held.find(requirement);
  if (found == gSlots.held.end() || (found->second.kinds & wanted) == 0) {
    return false;
  }
  LogMet(found->second, found->second.kinds & wanted);
  return true;
}

void cheatsRequirementUnitsChanged() {
  gSlots.built = false;
}

void cheatsVariantAte(avatarInst_s* actor, avatarInst_s* food) {
  if (!cheatsOn(Cheat::kUndoableVariants) || actor == nullptr || food == nullptr || !IsMilk(food->_pinata.tag)) {
    return;
  }
  if (support::supportPinataAnimalIsVariant(actor) == 0 || !support::supportPinataAnimalMayChange(actor)) {
    return;
  }
  const auto found = gVariants.reverting.find(actor);
  if ((found != gVariants.reverting.end() && found->second.id == IdOf(actor)) || MilkIsVariantItem(actor)) {
    return;
  }
  const float blend = support::pinata_animal::PinataActorOf(actor)->variantColBlendTimer;
  gVariants.reverting[actor] = {IdOf(actor), blend};
  platform::LogInfo("cheats: Undoable Variants: a {} variant drank milk and fades back to its own colours", support::supportPinataTagName(actor->_pinata.tag));
}

bool cheatsVariantFadesBack(avatarInst_s* actor, float step) {
  const auto found = gVariants.reverting.find(actor);
  if (found == gVariants.reverting.end()) {
    return false;
  }
  Revert& revert = found->second;
  if (revert.id != IdOf(actor) || support::supportPinataAnimalIsVariant(actor) == 0) {
    gVariants.reverting.erase(found);
    return false;
  }
  revert.blend = std::max(0.0f, revert.blend - kFadeRate * step);
  support::pinata_animal::PinataActorOf(actor)->variantColBlendTimer = revert.blend;
  if (revert.blend > 0.0f) {
    return true;
  }
  entity::entityBodyPinataAnimalSetVariantColour(support::pinata_animal::AnimalBody(actor), kNoColour);
  modding::variants::VariantTakeOff(actor);
  modding::variants::VariantSizeEnd(actor);
  gVariants.reverting.erase(found);
  platform::LogInfo("cheats: Undoable Variants: the {} is no variant any more", support::supportPinataTagName(actor->_pinata.tag));
  return true;
}

bool cheatsAlwaysTrap() {
  if (!cheatsOn(Cheat::kAlwaysTrap)) {
    return false;
  }
  if (!gLogged.trapCatch) {
    gLogged.trapCatch = true;
    platform::LogInfo("cheats: Always Trap Pinatas: a trap holds what walks into it");
  }
  return true;
}

int32_t cheatsExpiredTrapChance(int32_t chance) {
  if (!cheatsOn(Cheat::kAlwaysTrap)) {
    return chance;
  }
  if (!gLogged.trapExpired) {
    gLogged.trapExpired = true;
    platform::LogInfo("cheats: Always Trap Pinatas: an expired trap catches for sure (the game's chance {})", chance);
  }
  return kSureChance;
}

bool cheatsNoRuffians() {
  if (!cheatsOn(Cheat::kNoRuffians)) {
    return false;
  }
  if (!gLogged.noRuffians) {
    gLogged.noRuffians = true;
    platform::LogInfo("cheats: No Ruffians: the ruffians controller keeps the ruffians away as if scarer props were out");
  }
  return true;
}

bool cheatsNoPesters() {
  if (!cheatsOn(Cheat::kNoPesters)) {
    return false;
  }
  if (!gLogged.pesterQueued) {
    gLogged.pesterQueued = true;
    platform::LogInfo("cheats: No Pesters: Professor Pester kept away");
  }
  return true;
}

void cheatsRuffiansTicked(entity::entitySceneControlPinataRuffianLists_s* lists) {
  if (!cheatsOn(Cheat::kNoPesters) || lists == nullptr || lists->ruffiansControllerInst == nullptr) {
    return;
  }
  using entity::entitySceneControlPinataRuffianNode_s;
  ds::dsLinkedListNode_s* link = lists->ruffiansControllerInst->listRuffians_sentinel.nextPtr;
  while (link != nullptr) {
    auto* node = reinterpret_cast<entitySceneControlPinataRuffianNode_s*>(link);
    link = link->nextPtr;
    const int32_t state = node->currentBehaviourState;
    if (node->tag != kTagProfessorPester || state < kBehaviourFirstPresent || state > kBehaviourLastPresent) {
      continue;
    }
    entity::scenecontrol::entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
    if (!gLogged.pesterHome) {
      gLogged.pesterHome = true;
      platform::LogInfo("cheats: No Pesters: Professor Pester sent off");
    }
  }
}

bool cheatsRefusesVisitor(int32_t tag) {
  if (!cheatsOn(Cheat::kNoPesters) || support::supportPinataTagIsPest(tag) == 0) {
    return false;
  }
  if (!gLogged.sour) {
    gLogged.sour = true;
    platform::LogInfo("cheats: No Pesters: the sour {} refused at the garden's gate", support::supportPinataTagName(tag));
  }
  return true;
}

bool cheatsStaysHappy(entity::entityBodyPinataInst_s* body) {
  if (!cheatsOn(Cheat::kAlwaysHappy) || body == nullptr || body->_happyMeter.initialised == 0) {
    return false;
  }
  const avatarInst_s* actor = body->pinataBody.actorBody.actor;
  if (actor == nullptr) {
    return false;
  }
  const int32_t tag = actor->_pinata.tag;
  if (support::supportPinataTagClassify(tag) != kTagClassAnimal || support::supportPinataTagIsPest(tag) != 0) {
    return false;
  }
  if (gLogged.happy.insert(tag).second) {
    platform::LogInfo("cheats: Always Happy: the {}'s happiness reads full ({})", support::supportPinataTagName(tag), kFullHappiness);
  }
  return true;
}

void cheatsPinatasGardenTick(garden::gardenMain_s* gardenMain) {
  // A fade back belongs to the garden it started in.
  if (gVariants.garden != gardenMain) {
    gVariants.garden = gardenMain;
    gVariants.reverting.clear();
  }
}

}  // namespace detip::native::cheats
