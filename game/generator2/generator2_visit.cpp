// generator2_visit, native: visits, the species that come for a while and leave: whether a species' own visit is due,
// a visit's time to its next slot, and the visit's serialisers.

#include <cstdint>

#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

// The species that is due once the stats player has either of two stats.
constexpr int32_t kTagAlwaysComes = 65;
constexpr uint32_t kStatAlwaysComesA = 9205;
constexpr uint32_t kStatAlwaysComesB = 9221;

bool PlayerHasStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, StatsPlayer()) != 0;
}

}  // namespace

// generator2VisitIsSpeciesDue(generator, data) (name proposed): whether an activated species' own visit is due. Species
// 65 is due once the player has stat 9205 (with none of it in the garden) or 9221. Otherwise not with a died or sold
// penalty running; due before it first appeared, as the garden's only resident with no visitors, before its first
// visit when it meets its requirements and has no visitors, after a visit while it has no residents and started its
// residency requirements, while its been eaten timer runs, and always in the tutorial.
uint32_t generator2VisitIsSpeciesDue(const generator2Generator_s* generator, const generator2ActivationData_s* data) {
  if (data->tag == kTagAlwaysComes && data->isActivated != 0) {
    if (PlayerHasStat(kStatAlwaysComesA) && data->numResident == 0 && data->numNonResident == 0) {
      return 1;
    }
    if (PlayerHasStat(kStatAlwaysComesB)) {
      return 1;
    }
  }
  if (data->isActivated == 0) {
    return 0;
  }
  if (data->diedPenaltyTimer > 0.0f || data->soldPenaltyTimer > 0.0f) {
    return 0;
  }
  if (data->hasAppeared == 0) {
    return 1;
  }
  const int32_t residents = data->numResident;
  if (residents == 1 && data->numNonResident == 0) {
    return 1;
  }
  if (data->hasVisited == 0) {
    if (data->reqsMetEnter != 0 && data->numNonResident == 0) {
      return 1;
    }
  } else if (residents == 0 && data->hasStartedResidencyReqs != 0) {
    return 1;
  }
  if (data->beenEatenTimer > 0.0f) {
    return 1;
  }
  return IsTrapAreaScene(generator->sceneId) ? 1u : 0u;
}
DETIP_NATIVE(sub_824F0170, generator2VisitIsSpeciesDue);

// generator2VisitCreate(visit, sceneId): the visit's time to its next slot, the slot time of the scene's animals (see
// NextSlotSeconds).
void generator2VisitCreate(generator2Visit_s* visit, int32_t sceneId) {
  const int32_t animals = CountVisitors(sceneId);
  const float unit = RandomUnit();
  visit->runtime.timeToNextSlot = NextSlotSeconds(animals, visit->fullNumAnimals, visit->emptyMeanSlotTime, visit->fullMeanSlotTime, visit->timeRandomFactor, unit);
}
DETIP_NATIVE(sub_824F0300, generator2VisitCreate);

// generator2VisitRuntime_Serialise(stream, runtime): the time to the next visit slot and the current slot. Returns 1.
int32_t generator2VisitRuntime_Serialise(serialise::serialiseStream_s* stream, generator2VisitRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2VisitRuntime_s));
  RWFloat(stream, &runtime->timeToNextSlot, "timeToNextSlot");
  RWInt(stream, &runtime->currVisitSlot, "currVisitSlot");
  return 1;
}
DETIP_NATIVE(sub_824F0470, generator2VisitRuntime_Serialise);

// generator2Visit_Serialise(stream, visit): the three slot counts, the three times and the runtime as a structure.
// Returns 1.
int32_t generator2Visit_Serialise(serialise::serialiseStream_s* stream, generator2Visit_s* visit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2Visit_s));
  RWInt(stream, &visit->emptyMeanSlotTime, "emptyMeanSlotTime");
  RWInt(stream, &visit->fullMeanSlotTime, "fullMeanSlotTime");
  RWInt(stream, &visit->fullNumAnimals, "fullNumAnimals");
  RWFloat(stream, &visit->timeRandomFactor, "timeRandomFactor");
  RWFloat(stream, &visit->nightSlotTimeScale, "nightSlotTimeScale");
  RWFloat(stream, &visit->minAwakeTimeLeft, "minAwakeTimeLeft");
  RWStructure(stream, &visit->runtime, "runtime", kNodeVisitRuntime, 1, generator2VisitRuntime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824F0560, generator2Visit_Serialise);

}  // namespace detip::native::generator2
