// pinatajuice_inst_fields, native: the juice's fields other modules read and write in place on the guest, so none of
// these are guest functions (pinatajuice_inst_fields.h).

#include "game/pinatajuice/pinatajuice_inst_fields.h"
#include "game/avatar/avatar.h"
#include "game/game/game.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::pinatajuice {

namespace {

// The bonus and the multiplier the fields at +600 and +636 are.
constexpr uint32_t kBonusCurrentValue = 3;
constexpr uint32_t kMultiplierCompetition = 6;

// A function given to a slot of another shape (pinatajuice_inst_fields.h): the slot's type of it.
template <typename Slot, typename Function>
Slot AsSlot(Function function) {
  return reinterpret_cast<Slot>(reinterpret_cast<void (*)()>(function));
}

}  // namespace

void pinatajuiceInstSetCanPlaceHere(pinatajuiceInst_s* juice, pinatajuiceSurfaceCheckFunc func) {
  juice->surfaceCheck = func;
}

void pinatajuiceInstSetSurfaceCheck(pinatajuiceInst_s* juice, pinatajuiceSurfaceCheckFunc func) {
  juice->surfaceCheck = func;
}

void pinatajuiceInstSetObjectCanBePlaced(pinatajuiceInst_s* juice, uint32_t (*function)(avatar::avatarInst_s*)) {
  juice->surfaceCheck = AsSlot<pinatajuiceSurfaceCheckFunc>(function);
}

void pinatajuiceSetCanBeEaten(pinatajuiceInst_s* juice, uint32_t (*canBeEaten)(avatar::avatarInst_s*)) {
  juice->surfaceCheck = AsSlot<pinatajuiceSurfaceCheckFunc>(canBeEaten);
}

void pinatajuiceInstSetPlaceCheck(pinatajuiceInst_s* juice, pinatajuicePlaceCheckFunc func) {
  juice->placeCheck = func;
}

void pinatajuiceInstSetPlaceHere(pinatajuiceInst_s* juice, uint32_t (*func)(avatar::avatarInst_s*)) {
  juice->placeCheck = AsSlot<pinatajuicePlaceCheckFunc>(func);
}

void pinatajuiceInstSetObjectPlaceHere(pinatajuiceInst_s* juice, uint32_t (*function)(avatar::avatarInst_s*, const ml::mlVec*)) {
  juice->placeCheck = AsSlot<pinatajuicePlaceCheckFunc>(function);
}

pinatajuicePlaceCheckFunc pinatajuiceGetPlaceCheck(const pinatajuiceInst_s* juice) {
  return juice->placeCheck;
}

int32_t (*pinatajuiceInstGetPlaceHere(const pinatajuiceInst_s* juice))(avatar::avatarInst_s*, const ml::mlVec*, const ml::mlRot_s*) {
  return AsSlot<int32_t (*)(avatar::avatarInst_s*, const ml::mlVec*, const ml::mlRot_s*)>(juice->placeCheck.get());
}

void pinatajuiceInstSetImpactHandler(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func) {
  juice->onImpact = AsSlot<pinatajuiceOnImpactFunc>(func);
}

void pinatajuiceInstSetImpactHandlerSecond(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func) {
  juice->onImpactHard = AsSlot<pinatajuiceOnImpactFunc>(func);
}

void pinatajuiceInstSetHardImpactHandler(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func) {
  juice->onImpactHard = AsSlot<pinatajuiceOnImpactFunc>(func);
}

void pinatajuiceInstSetImpactReply(pinatajuiceInst_s* juice, uint32_t (*func)(avatar::avatarInst_s*)) {
  juice->onImpact = AsSlot<pinatajuiceOnImpactFunc>(func);
}

void pinatajuiceInstSetHardImpactReply(pinatajuiceInst_s* juice, uint32_t (*func)(avatar::avatarInst_s*)) {
  juice->onImpactHard = AsSlot<pinatajuiceOnImpactFunc>(func);
}

void pinatajuiceInstSetOnImpactSecond(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc function) {
  juice->onImpactHard = function;
}

void pinatajuiceInstSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc func) {
  juice->onImpactHard = func;
}

void pinatajuiceSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc onImpact) {
  juice->onImpactHard = onImpact;
}

void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc function) {
  juice->onSetXZ = function;
}

void pinatajuiceSetRePos(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc rePos) {
  juice->onSetXZ = rePos;
}

void pinatajuiceInstSetAdjustOccupancy(pinatajuiceInst_s* juice, pinatajuiceAdjustOccupancyFunc func) {
  juice->adjustOccupancy = func;
}

void pinatajuiceInstSetOnInsertFirst(pinatajuiceInst_s* juice, pinatajuiceOnInsertFunc function) {
  juice->adjustOccupancy = function;
}

pinatajuiceAdjustOccupancyFunc pinatajuiceInstGetAffectAStar(const pinatajuiceInst_s* juice) {
  return juice->adjustOccupancy;
}

void pinatajuiceInstSetGetMeterValue(pinatajuiceInst_s* juice, pinatajuiceGetMeterValueFunc function) {
  juice->getMeterValue = function;
}

void pinatajuiceInstSetBifMeterValue(pinatajuiceInst_s* juice) {
  juice->getMeterValue = support::supportPinataBifGetMeterValue;
}

pinatajuiceGetMeterValueFunc pinatajuiceInstGetGetMeterValue(const pinatajuiceInst_s* juice) {
  return juice->getMeterValue;
}

void pinatajuiceInstSetListChanged(pinatajuiceInst_s* juice, pinatajuiceListChangedFunc changed) {
  juice->listChanged = changed;
}

pinatajuiceListEntryFunc pinatajuiceInstGetListEntry(const pinatajuiceInst_s* juice) {
  return juice->listEntry;
}

void (*pinatajuiceInstGetOnResident(const pinatajuiceInst_s* juice))(avatar::avatarInst_s*, avatar::avatarInst_s*, uint32_t) {
  return AsSlot<void (*)(avatar::avatarInst_s*, avatar::avatarInst_s*, uint32_t)>(juice->listChanged.get());
}

void pinatajuiceInstSetDisplayOccupant(pinatajuiceInst_s* juice, avatar::avatarInst_s* (*func)(avatar::avatarInst_s*, uint32_t)) {
  juice->listEntry = AsSlot<pinatajuiceListEntryFunc>(func);
}

int32_t pinatajuiceGetCurrentValue(const pinatajuiceInst_s* juice) {
  return juice->extraValueBreakdown.add[kBonusCurrentValue];
}

float* pinatajuiceGetCompetitionScore(pinatajuiceInst_s* juice) {
  return &juice->extraValueBreakdown.multiply[kMultiplierCompetition];
}

}  // namespace detip::native::pinatajuice

// The disintegrate effect's fade: what it takes for the avatar's model (+120) and that model's alpha (+484) is the juice
// and its colour's alpha.
namespace detip::native::avatar {

model::modelInst_s* avatarInstGetFadeModel(const avatarInst_s* avatar) {
  return reinterpret_cast<model::modelInst_s*>(avatarInstGetJuice(avatar));
}

}  // namespace detip::native::avatar

namespace detip::native::gl {

float* glModelGetAlpha(model::modelInst_s* model) {
  return &reinterpret_cast<pinatajuice::pinatajuiceInst_s*>(model)->colour.alpha;
}

}  // namespace detip::native::gl

namespace detip::native::game {

// gameIdFindOwner given an id by the pinata code's name for it (pinatajuice_types.h, the same six bytes).
avatar::avatarInst_s* gameIdFindOwner(const game::gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed) {
  return gameIdFindOwner(reinterpret_cast<const obj::gameIdComplete_s*>(id), requestIfMissing, skipDestroyed);
}

}  // namespace detip::native::game
