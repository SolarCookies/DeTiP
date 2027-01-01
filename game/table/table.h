#pragma once

// table, native: the game's data tables, built from their assets and looked up by pinata tag. The helpers each table
// file keeps to itself (the meAddAssetIntoList and meAddEntriesForTagRange of each table, meAddAssetInToTable,
// meAddAssetIntoRuntimeTable) are defined there, marked with their guest symbols.

#include <cstdint>

#include "game/table/table_types.h"

namespace detip::native::table {

int32_t meBinarySearchList(void* block, void* key);
int32_t meSortList(const void* a, const void* b);

void tableAnimalImpactInit(tableAnimalImpact_s* table);
uint32_t tableAnimalImpactGetPokesRequired(const tableAnimalImpact_s* impact, int32_t aggression);
const tableAnimalImpactChances_s* tableAnimalImpactGetNormalChances(const tableAnimalImpact_s* impact, int32_t entry);
const tableAnimalImpactChances_s* tableAnimalImpactGetAngryChances(const tableAnimalImpact_s* impact, int32_t entry);

void tableAnimPerchesInit(tableAnimPerches_s* table);
uint32_t tableAnimPerchesGetCanUsePerch(const tableAnimPerches_s* table, int32_t tag, const char* animName, uint32_t* canUse);

void tableAnimWeightsInit(tableAnimWeights_s* table);
int32_t tableAnimWeightsGetTagIndex(const tableAnimWeights_s* table, int32_t tag);
int32_t tableAnimWeightsGetAnimIndex(const tableAnimWeights_s* table, int32_t tagIndex, const char* animName);
int32_t tableAnimWeightsGetLoopMinMax(const tableAnimWeights_s* table, int32_t tagIndex, const char* animName, uint32_t* loopMin, uint32_t* loopMax);

void tableBreakCountInit(tableBreakCount_s* table);
uint32_t tableBreakCountGetBreakAttempts(const tableBreakCount_s* table, int32_t tag, int32_t impactType);

void tableInterruptMethodsInit(Ptr<tableInterruptMethodHandlers_s>* tablePtr);

void tableJointEffectsInit(tableJointEffects_s* table);
int32_t tableJointEffectsGetTagIndex(const tableJointEffects_s* table, int32_t tag);
uint32_t tableJointEffectsGetEnabledEffects(const tableJointEffects_s* table, int32_t tagIndex, const char* animName);

void tableMainInit(tableMainWorkspace_s* workspace);
void tableMainRelease(tableMainWorkspace_s* workspace);

void tableStrategyWeightsInit(tableStrategyWeights_s* table, int32_t id);
const uint16_t* tableStrategyWeightsGetWeights(const tableStrategyWeights_s* table, int32_t tag);

}  // namespace detip::native::table
