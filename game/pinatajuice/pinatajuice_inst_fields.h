#pragma once

// pinatajuice, native: the juice's fields other modules read and write in place on the guest (native only, unmarked):
// the functions each class sets on its avatar's juice (+0x1A4 to +0x1C8), and the values behind two others.
//
// The classes set functions of different shapes in the same slot: one that ignores the arguments past those it takes, as
// the original's do (the caller always passes them all), or one whose answer the slot's caller does not read.

#include <cstdint>

#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::pinatajuice {

// +0x1A4, whether the avatar could stand at a position: the paving's, the trap's, the pinata avatar's (always 1) and the
// sweets' (whether a pinata may eat it).
void pinatajuiceInstSetCanPlaceHere(pinatajuiceInst_s* juice, pinatajuiceSurfaceCheckFunc func);
void pinatajuiceInstSetSurfaceCheck(pinatajuiceInst_s* juice, pinatajuiceSurfaceCheckFunc func);
void pinatajuiceInstSetObjectCanBePlaced(pinatajuiceInst_s* juice, uint32_t (*function)(avatar::avatarInst_s*));
void pinatajuiceSetCanBeEaten(pinatajuiceInst_s* juice, uint32_t (*canBeEaten)(avatar::avatarInst_s*));

// +0x1A8, whether the avatar may be placed where it is, or at a position and rotation; null when unset.
void pinatajuiceInstSetPlaceCheck(pinatajuiceInst_s* juice, pinatajuicePlaceCheckFunc func);
void pinatajuiceInstSetPlaceHere(pinatajuiceInst_s* juice, uint32_t (*func)(avatar::avatarInst_s*));
void pinatajuiceInstSetObjectPlaceHere(pinatajuiceInst_s* juice, uint32_t (*function)(avatar::avatarInst_s*, const ml::mlVec*));
pinatajuicePlaceCheckFunc pinatajuiceGetPlaceCheck(const pinatajuiceInst_s* juice);
int32_t (*pinatajuiceInstGetPlaceHere(const pinatajuiceInst_s* juice))(avatar::avatarInst_s*, const ml::mlVec*, const ml::mlRot_s*);

// +0x1AC and +0x1B0, an impact and a hard impact from another avatar.
using pinatajuiceImpactHandlerFunc = uint32_t (*)(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
void pinatajuiceInstSetImpactHandler(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func);
void pinatajuiceInstSetImpactHandlerSecond(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func);
void pinatajuiceInstSetHardImpactHandler(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func);
void pinatajuiceInstSetImpactReply(pinatajuiceInst_s* juice, uint32_t (*func)(avatar::avatarInst_s*));
void pinatajuiceInstSetHardImpactReply(pinatajuiceInst_s* juice, uint32_t (*func)(avatar::avatarInst_s*));
void pinatajuiceInstSetOnImpactSecond(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc function);
void pinatajuiceInstSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc func);
void pinatajuiceSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc onImpact);

// +0x1B4, the avatar moved to a position (and rotation, unless null).
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc function);
void pinatajuiceSetRePos(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc rePos);

// +0x1B8, the avatar's A star occupancy put on or taken off; null when unset.
void pinatajuiceInstSetAdjustOccupancy(pinatajuiceInst_s* juice, pinatajuiceAdjustOccupancyFunc func);
void pinatajuiceInstSetOnInsertFirst(pinatajuiceInst_s* juice, pinatajuiceOnInsertFunc function);
pinatajuiceAdjustOccupancyFunc pinatajuiceInstGetAffectAStar(const pinatajuiceInst_s* juice);

// +0x1C0 to +0x1C8, what the info display asks: the meter's value (a plant's is supportPinataBifGetMeterValue), the
// function told when the list changes and the list's entry at an index.
void pinatajuiceInstSetGetMeterValue(pinatajuiceInst_s* juice, pinatajuiceGetMeterValueFunc function);
void pinatajuiceInstSetBifMeterValue(pinatajuiceInst_s* juice);
pinatajuiceGetMeterValueFunc pinatajuiceInstGetGetMeterValue(const pinatajuiceInst_s* juice);
void pinatajuiceInstSetListChanged(pinatajuiceInst_s* juice, pinatajuiceListChangedFunc changed);
pinatajuiceListEntryFunc pinatajuiceInstGetListEntry(const pinatajuiceInst_s* juice);

// The same two slots on a house's juice: told when a resident moves in or leaves, and the resident of a bed.
void (*pinatajuiceInstGetOnResident(const pinatajuiceInst_s* juice))(avatar::avatarInst_s*, avatar::avatarInst_s*, uint32_t);
void pinatajuiceInstSetDisplayOccupant(pinatajuiceInst_s* juice, avatar::avatarInst_s* (*func)(avatar::avatarInst_s*, uint32_t));

// The value bonus the sweets read (+600) and the value multiplier a competition scores by (+636).
int32_t pinatajuiceGetCurrentValue(const pinatajuiceInst_s* juice);
float* pinatajuiceGetCompetitionScore(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice
