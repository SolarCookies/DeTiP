#pragma once

// entity_scenecontrol_pinata_journal_params, native: the pinata journal's page parameter functions (each marked with
// its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal/entity_scenecontrol_pinata_journal_params_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal_types.h"

namespace detip::native::entity::scenecontrol {

void* entitySceneControlPinataJournal_meAllocAndInitJournalEntryParams(entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, uint32_t a);
void* meAllocAndInitJournalHowToParams(entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, const uint8_t* howTo);
void* entitySceneControlPinataJournalAllocAndInitParamsForPage(entitySceneControlPinataJournalInst_s* inst, entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, uint32_t a);

}  // namespace detip::native::entity::scenecontrol
