#pragma once

// generator2, the visitor generator, native: which species may come to a garden, when the next visitor slot opens,
// which visitor it brings and how it is spawned, the animals remembered to come back, and the visitors waiting for
// their bundles, and their serialisers (generator2SerialiseInstall puts them in the serialise node type table, which the
// guest has as constant data; it runs once before a save is loaded). The remote sighting's message pack and unpack
// (meGenerator2GeneratorCheckSightingAwardSet, generator2GeneratorHandleRemoteSighting) work on the guest's net buffer
// and stay in stage 1.

#include <cstdint>

#include "game/generator2/generator2_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::garden {
struct gardenMain_s;
}  // namespace detip::native::garden

namespace detip::native::pinatajuice {
struct pinatajuiceInst_s;
}  // namespace detip::native::pinatajuice

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::generator2 {

// generator2_activelist.cpp
void generator2ActiveList_meUpdateAnimalCounts(garden::gardenMain_s* gardenMain, int32_t sceneId, generator2ActiveList_s* activeList);
void generator2ActiveListTick(garden::gardenMain_s* gardenMain, int32_t sceneId, generator2ActiveList_s* activeList, int32_t reqsToUpdate);
uint32_t generator2ActiveListCanVisitAt(const garden::gardenMain_s* gardenMain, generator2ActiveList_s* activeList, int32_t tag, float offset);
generator2ActiveList_s* generator2ActiveListCreate(float eatenBoostMinutes, float diedPenaltyMinutes);
uint32_t generator2ActiveListSetEvent(generator2ActiveList_s* activeList, int32_t tag, uint32_t event, int32_t sceneId, uint32_t value);
void generator2ActiveListStoreMemories(generator2ActiveList_s* activeList, pinatajuice::pinatajuiceInst_s* juice);
void generator2ActiveList_meUpdateEntry(garden::gardenMain_s* gardenMain, int32_t sceneId, generator2ActiveList_s* activeList, generator2ActivationData_s* data);
int32_t generator2ActiveListRuntime_Serialise(serialise::serialiseStream_s* stream, generator2ActiveListRuntime_s* runtime);
int32_t generator2ActivationResidentData_Serialise(serialise::serialiseStream_s* stream, generator2ActivationResidentData_s* data);
int32_t generator2ActivationData_Serialise(serialise::serialiseStream_s* stream, generator2ActivationData_s* data);
int32_t generator2ActiveList_Serialise(serialise::serialiseStream_s* stream, generator2ActiveList_s* activeList);

// generator2_createlist.cpp
void meFreeBlock(generator2CreateListUnit_s* block);
void generator2CreateListTick(generator2Generator_s* generator, garden::gardenMain_s* gardenMain);
int32_t generator2CreateListAdd(generator2Generator_s* generator, garden::gardenMain_s* gardenMain, int32_t tag, uint32_t kind);

// generator2_generator.cpp
void generator2GeneratorSetPendingAppearance(generator2Generator_s* generator, int32_t tag);
uint32_t generator2GeneratorGetSpeciesHasAppeared(const generator2Generator_s* generator, int32_t tag);
void generator2GeneratorSetAnimalHasVisited(generator2Generator_s* generator, const avatar::avatarInst_s* avatar);
uint32_t generator2GeneratorGetSpeciesHasVisited(const generator2Generator_s* generator, int32_t tag);
void generator2GeneratorSetSpeciesCanDoQuickVisit(generator2Generator_s* generator, int32_t tag, uint32_t canDo);
void generator2GeneratorSetSpeciesHasDied(generator2Generator_s* generator, int32_t tag);
uint32_t generator2GeneratorAreVisitRequirementsMet(const generator2Generator_s* generator, int32_t tag);
void generator2GeneratorAddSpeciesNonResident(generator2Generator_s* generator, int32_t tag);
int32_t generator2GeneratorGetSpeciesNumAnimals(const generator2Generator_s* generator, int32_t tag, uint32_t unused, int32_t* numNonResident);
void generator2Generator_meGenerateNextSlotTime(generator2Generator_s* generator);
void meTickSlotGeneration(garden::gardenMain_s* gardenMain, generator2Generator_s* generator);
void meGenerator2GeneratorCheckSightingAwardCheck(avatar::avatarInst_s* avatar, int32_t tag, int32_t force);
void generator2GeneratorSetAnimalAppearedSuccessfully(avatar::avatarInst_s* avatar, int32_t appeared);
generator2Generator_s* generator2GeneratorCreate(int32_t sceneId, const generator2GeneratorSettings_s* settings, const generator2SlotSettings_s* slotSettings, const generator2Peek_s* peekSettings, const generator2HistorySettings_s* historySettings, const generator2VisitSettings_s* visitSettings);
void generator2GeneratorDelete(Ptr<generator2Generator_s>* generatorPtr);
void generator2GeneratorTick(garden::gardenMain_s* gardenMain, generator2Generator_s* generator);
// Native only: the test options' garden frame (--spawn-pinata, --cursor-to and the rest), which the generator's frame
// runs first. A client in the host's garden has no generator, so the garden's scene control runs it there (generator
// null then).
void generator2GeneratorTickTestOptions(garden::gardenMain_s* gardenMain, generator2Generator_s* generator);
int32_t generator2GeneratorRuntime_Serialise(serialise::serialiseStream_s* stream, generator2GeneratorRuntime_s* runtime);
int32_t generator2Generator_Serialise(serialise::serialiseStream_s* stream, generator2Generator_s* generator);
void generator2SerialiseInstall();

// generator2_peek.cpp
generator2History_s* generator2PeekCreate(const generator2HistorySettings_s* settings);
void generator2PeekAddAnimal(generator2History_s* history, const app::appScene_s* scene, int32_t tag, const char16_t* name, uint32_t unused, uint32_t isWildcard, uint32_t switchId, uint32_t variantColour, float creationPlayedTime);
void generator2PeekApplyToAnimal(generator2History_s* history, const garden::gardenMain_s* gardenMain, avatar::avatarInst_s* avatar);
uint32_t generator2PeekTickCreateAnimal(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Peek_s* peek, const generator2ActiveList_s* activeList);
int32_t generator2Peek_Serialise(serialise::serialiseStream_s* stream, generator2Peek_s* peek);
int32_t generator2PeekAnimalInfo_Serialise(serialise::serialiseStream_s* stream, generator2PeekAnimalInfo_s* info);
int32_t generator2History_Serialise(serialise::serialiseStream_s* stream, generator2History_s* history);

// generator2_slot.cpp
generator2Slot_s* generator2SlotCreate(const generator2SlotSettings_s* settings);
uint32_t generator2SlotStartSlot(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Slot_s* slot, generator2ActiveList_s* activeList);
uint32_t generator2SlotCanSpeciesComeNow(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, int32_t tag, float minAwakeTimeLeft);
avatar::avatarInst_s* spawn_wildpinata(garden::gardenMain_s* gardenMain, int32_t sceneId, int32_t tag, uint32_t kind);
int32_t generator2SlotPlayerLevelChances_Serialise(serialise::serialiseStream_s* stream, generator2SlotPlayerLevelChances_s* chances);
int32_t generator2Slot_Serialise(serialise::serialiseStream_s* stream, generator2Slot_s* slot);

// generator2_slotincreased.cpp
uint32_t generator2SlotIncreasedGenerate(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Slot_s* slot, generator2ActiveList_s* activeList);

// generator2_slotpreferred.cpp
uint32_t generator2SlotPreferredGenerate(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Slot_s* slot, generator2ActiveList_s* activeList, uint32_t force);

// generator2_visit.cpp
uint32_t generator2VisitIsSpeciesDue(const generator2Generator_s* generator, const generator2ActivationData_s* data);
void generator2VisitCreate(generator2Visit_s* visit, int32_t sceneId);
int32_t generator2VisitRuntime_Serialise(serialise::serialiseStream_s* stream, generator2VisitRuntime_s* runtime);
int32_t generator2Visit_Serialise(serialise::serialiseStream_s* stream, generator2Visit_s* visit);

}  // namespace detip::native::generator2
