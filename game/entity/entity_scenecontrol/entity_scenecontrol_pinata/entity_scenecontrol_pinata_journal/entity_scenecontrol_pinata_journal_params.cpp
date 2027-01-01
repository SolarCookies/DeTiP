// entity_scenecontrol_pinata_journal_params, native: the parameters the pinata journal hands the xui scene of a page it
// opens. A page of the journal's history is turned into the small block the page's scene reads, and the scene to open
// (the kind out).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal/entity_scenecontrol_pinata_journal_params.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The scenes of the journal's pages.
constexpr uint32_t kSceneEntry = 49;
constexpr uint32_t kSceneEntryUnclassified = 50;
constexpr uint32_t kSceneHowToA = 68;
constexpr uint32_t kSceneHowToB = 69;
constexpr uint32_t kSceneNone = 150;

// The journal's allocations: glMemAlloc of the block's size, its contents left as they are.
template <typename Block>
Block* Alloc() {
  return static_cast<Block*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(Block))));
}

// A block holding the page, for the scene `scene`.
void* PageBlock(entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, uint32_t scene) {
  auto* const block = Alloc<entitySceneControlPinataJournalPageParams_s>();
  block->page = page;
  *sceneOut = scene;
  return block;
}

}  // namespace

// entitySceneControlPinataJournal_meAllocAndInitJournalEntryParams(page, sceneOut, a): an entry page's block {content,
// page, a}; its scene is 49 for a tag of classes 0, 5, 6 and 36 (a class 36 tag is first moved 589 down to its base
// tag), else 50.
void* entitySceneControlPinataJournal_meAllocAndInitJournalEntryParams(entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, uint32_t a) {
  constexpr int32_t kClassVariant = 36;
  constexpr int32_t kVariantTagOffset = 589;
  auto* const block = Alloc<entitySceneControlPinataJournalEntryParams_s>();
  block->section = page->section;
  block->page = page;
  block->a = a;
  const int32_t tagClass = support::supportPinataTagClassify(page->tag);
  if (tagClass == kClassVariant) {
    page->tag -= kVariantTagOffset;
  }
  const bool entry = tagClass == 0 || tagClass == 5 || tagClass == 6 || tagClass == kClassVariant;
  *sceneOut = entry ? kSceneEntry : kSceneEntryUnclassified;
  return block;
}
DETIP_NATIVE(sub_823E4728, entitySceneControlPinataJournal_meAllocAndInitJournalEntryParams);

// meAllocAndInitJournalHowToParams(page, sceneOut, howTo): a how to page (content 59 or 60) gets a block {page, -, the
// 8 bytes at howTo} and scene 68 or 69; any other page gets nothing (null). The original's inlined copy (XMemCpy, or a
// byte loop for a destination in the upper half of the address space) is a plain copy here.
void* meAllocAndInitJournalHowToParams(entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, const uint8_t* howTo) {
  constexpr int32_t kContentHowToA = 59;
  constexpr int32_t kContentHowToB = 60;
  const int32_t content = page->section;
  if (content != kContentHowToA && content != kContentHowToB) {
    return nullptr;
  }
  auto* const block = Alloc<entitySceneControlPinataJournalHowToParams_s>();
  block->page = page;
  if (block->howTo != howTo) {
    std::memcpy(block->howTo, howTo, sizeof(block->howTo));
  }
  *sceneOut = content == kContentHowToA ? kSceneHowToA : kSceneHowToB;
  return block;
}
DETIP_NATIVE(sub_823E4850, meAllocAndInitJournalHowToParams);

// entitySceneControlPinataJournalAllocAndInitParamsForPage(inst, page, sceneOut, a): the block and scene of a page by
// its kind; kinds 14, 15 and above 17 open nothing (scene 150, no block). A kind whose sub choice matches no scene
// leaves the scene as it was.
void* entitySceneControlPinataJournalAllocAndInitParamsForPage(entitySceneControlPinataJournalInst_s* inst, entitySceneControlPinataJournalPage_s* page, uint32_t* sceneOut, uint32_t a) {
  switch (page->id) {
    case 0: {
      auto* const block = Alloc<entitySceneControlPinataJournalMenuParams_s>();
      block->page = page;
      block->first = 1;
      block->last = 0;
      *sceneOut = 77;
      return block;
    }
    case 1:
      return PageBlock(page, sceneOut, 48);
    case 2:
      return entitySceneControlPinataJournal_meAllocAndInitJournalEntryParams(page, sceneOut, a);
    case 3:
      return PageBlock(page, sceneOut, 51);
    case 4: {
      auto* const block = Alloc<entitySceneControlPinataJournalPageParams_s>();
      block->page = page;
      switch (page->awards) {
        case 1:
          *sceneOut = 55;
          break;
        case 2:
          *sceneOut = 56;
          break;
        case 3:
          *sceneOut = 57;
          break;
        default:
          break;
      }
      return block;
    }
    case 5:
      return PageBlock(page, sceneOut, 54);
    case 6:
    case 7: {
      auto* const block = Alloc<entitySceneControlPinataJournalListParams_s>();
      block->page = page;
      block->second = page->id == 7 ? 1u : 0u;
      *sceneOut = 53;
      return block;
    }
    case 8:
      return PageBlock(page, sceneOut, 62);
    case 9:
      return PageBlock(page, sceneOut, 52);
    case 10:
      return PageBlock(page, sceneOut, 61);
    case 11:
      return PageBlock(page, sceneOut, 58);
    case 12: {
      // A leaderboard page: its board's (index2) three or four columns choose the scene.
      auto* const block = Alloc<entitySceneControlPinataJournalPageParams_s>();
      block->page = page;
      const uint32_t columns = support::supportPinataLeaderboardsGetColumns()[page->index2].count;
      if (columns == 3) {
        *sceneOut = 59;
      } else if (columns == 4) {
        *sceneOut = 60;
      }
      return block;
    }
    case 13:
      return PageBlock(page, sceneOut, 63);
    case 16:
      return PageBlock(page, sceneOut, 67);
    case 17:
      return meAllocAndInitJournalHowToParams(page, sceneOut, inst->photos);
    default:
      *sceneOut = kSceneNone;
      return nullptr;
  }
}
DETIP_NATIVE(sub_823E4988, entitySceneControlPinataJournalAllocAndInitParamsForPage);

}  // namespace detip::native::entity::scenecontrol
