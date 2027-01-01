#pragma once

// cheats, native only: what the game's code asks Immune Pinatas, No Fights, Always Visit, Always Reside, Always
// Romanceable, Undoable Variants, Always Trap Pinatas, No Ruffians, No Pesters and Always Happy (cheats_pinatas.cpp,
// docs/native_cheats.md). Each answers as the game's own rules do while its cheat is off.

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity {

struct entityBodyPinataInst_s;
struct entitySceneControlPinataRuffianLists_s;

}  // namespace detip::native::entity

namespace detip::native::requirements {

struct reqAnimal_Structure_s;

}  // namespace detip::native::requirements

namespace detip::native::cheats {

// Immune Pinatas, from supportPinataMsg_Send_SetHealth: whether the health set is refused. Every way a pinata falls ill
// sets its health below a half; the doctor's cure (1) still goes through.
bool cheatsImmuneRefusesHealth(avatar::avatarInst_s* target, float health);

// No Fights, from the two ways a fight starts (supportPinataAnimalTryToFight, supportPinataActorTryToAttack) and the
// strategies that only set out to fight (ApproachRival, RuffianPickFight, PestStartFight IntendToDo): whether they are
// refused.
bool cheatsNoFights();

// Always Visit, Always Reside, Always Romanceable, from requirementsMet before it evaluates: whether the requirement is
// met because it fills one of a cheat's requirement slots of a tag (approach and enter, resident, mate and mate hybrid).
bool cheatsRequirementMet(const requirements::reqAnimal_Structure_s* requirement);

// From requirementsManagerOpen once it made a tag's unit, and requirementsManagerRelease: the requirements the slots
// hold changed.
void cheatsRequirementUnitsChanged();

// Undoable Variants, from entityStrategyPinataAnimalEat_meLogEat when the meal made no change possible: a variant that
// ate milk starts fading back to its own colours.
void cheatsVariantAte(avatar::avatarInst_s* actor, avatar::avatarInst_s* food);

// From the pinata actor's fades (pinataactorTickInst) after it faded a variant's colour: a variant on its way back
// fades out instead, losing its variant colour at the end. Whether it is fading back.
bool cheatsVariantFadesBack(avatar::avatarInst_s* actor, float step);

// Always Trap Pinatas, from trapsManagerWillAnimalBeTrapped and trapsManagerCanAnimalEscape: whether every catch is
// sure and no escape happens.
bool cheatsAlwaysTrap();

// From meProcessExpiredTrap: the percent an expired trap catches with, 100 while the cheat is on.
int32_t cheatsExpiredTrapChance(int32_t chance);

// No Ruffians, from the ruffians controller wherever it asks whether scarer props are out: whether the ruffians are
// kept away as a scarer prop keeps them.
bool cheatsNoRuffians();

// No Pesters, from meAddRuffianToBeCreated and meCreateDastardos: whether Professor Pester and his first game self are
// kept away.
bool cheatsNoPesters();

// From the ruffians controller's tick (meInstTick) at its end: Professor Pester in the garden sent off.
void cheatsRuffiansTicked(entity::entitySceneControlPinataRuffianLists_s* lists);

// From generator2CreateListAdd: whether the visitor generator refuses the tag (a sour pinata).
bool cheatsRefusesVisitor(int32_t tag);

// Always Happy, from entityBodyPinataHappyMeterGetValue and meWretchedTick: whether the body's happiness reads full
// (13): a pinata animal, not a sour, with a happy meter.
bool cheatsStaysHappy(entity::entityBodyPinataInst_s* body);

}  // namespace detip::native::cheats
