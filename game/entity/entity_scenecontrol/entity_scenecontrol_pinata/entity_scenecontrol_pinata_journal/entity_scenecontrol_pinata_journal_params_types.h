#pragma once

// entity_scenecontrol_pinata_journal_params, native: the parameter blocks the pinata journal hands the xui scene of a
// page it opens, each made from a page of its history (entitySceneControlPinataJournalPage_s) and freed once the scene
// is open. The guest's sizes are the ones glMemAlloc is given.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal_types.h"

namespace detip::native::entity::scenecontrol {

// The block of most pages: the page alone (4 bytes).
struct entitySceneControlPinataJournalPageParams_s {
  Ptr<entitySceneControlPinataJournalPage_s> page;
};

// The menu page's block (32 bytes): 1, the page, and its last word cleared; the rest is left as allocated.
struct entitySceneControlPinataJournalMenuParams_s {
  uint32_t first;
  Ptr<entitySceneControlPinataJournalPage_s> page;
  uint8_t unknown_08[20];
  uint32_t last;
};

// An entry page's block (12 bytes): the page's content, the page and the opener's value.
struct entitySceneControlPinataJournalEntryParams_s {
  int32_t section;
  Ptr<entitySceneControlPinataJournalPage_s> page;
  uint32_t a;
};

// The block of the list pages of kinds 6 and 7 (8 bytes): the page and whether it is kind 7.
struct entitySceneControlPinataJournalListParams_s {
  Ptr<entitySceneControlPinataJournalPage_s> page;
  uint32_t second;
};

// A how to page's block (16 bytes): the page, then the 8 bytes of the how to (the photos' asset id).
struct entitySceneControlPinataJournalHowToParams_s {
  Ptr<entitySceneControlPinataJournalPage_s> page;
  uint8_t unknown_04[4];
  uint8_t howTo[8];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataJournalPageParams_s) == 4 && sizeof(entitySceneControlPinataJournalMenuParams_s) == 32 && sizeof(entitySceneControlPinataJournalEntryParams_s) == 12);
static_assert(sizeof(entitySceneControlPinataJournalListParams_s) == 8 && sizeof(entitySceneControlPinataJournalHowToParams_s) == 16 && offsetof(entitySceneControlPinataJournalHowToParams_s, howTo) == 8);
#endif

}  // namespace detip::native::entity::scenecontrol
