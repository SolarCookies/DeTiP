// bif_spec, native: the bif spec parser: its state reset, a plant's parts made from a spec's items by the item
// handlers, and the growth stage a catalyst reaches through the catalyst handlers.
//
// The spec items are the bifspecpinata loader's record (dbBifSpecItem_s, bif_types.h): the next item is the next record. The two handler tables are the guest's constant tables, by item type:
// the item handlers (0x820E8D68, reached through the pointer at 0x82BDA61C) and the catalyst handlers (0x820E8D18).

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

// The item types with no handler of their own (the end and 10 to 13) have nullsub_1 (0x8249E9D0).
void NullItemHandler([[maybe_unused]] bifSpecInst_s* spec, [[maybe_unused]] const dbBifSpecItem_s* item, [[maybe_unused]] support::supportPinataBifJournalData_s* done) {}

// The item handlers by item type (0x820E8D68).
constexpr bifSpecItemHandlerFunc kItemHandlers[dbBifSpecItem_MAX] = {
    NullItemHandler,                 // 0 the end
    meHandleItemChildSectionBegin,   // 1
    meHandleItemChildSectionEnd,     // 2
    meHandleItemBranchTemplate,      // 3
    meHandleItemBranch,              // 4
    meHandleItemFruitPointTemplate,  // 5
    meHandleItemFruitPoint,          // 6
    meHandleItemHead,                // 7
    meHandleItemHeadTemplate,        // 8
    meHandleItemPerchPath,           // 9
    NullItemHandler,                 // 10
    NullItemHandler,                 // 11
    NullItemHandler,                 // 12
    NullItemHandler,                 // 13
    meHandleItemVegBoostTemplate,    // 14
    meHandleItemVegBoost,            // 15
    meHandleItemBudTemplate,         // 16
    meHandleItemBud,                 // 17
    meHandleItemVegetableTemplate,   // 18
    meHandleItemVegetable,           // 19
};

// The catalyst handlers by item type (0x820E8D18): only the branches, buds and vegetable boosts take catalysts.
constexpr bifSpecCatalystHandlerFunc kCatalystHandlers[dbBifSpecItem_MAX] = {
    nullptr, nullptr, nullptr, nullptr, bifSpecCatalystBranch, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, bifSpecCatalystVegBoost, nullptr, bifSpecCatalystBud, nullptr, nullptr,
};

// A catalyst taker counted, when the caller counts them.
void CountCatalystTaker(uint32_t* count) {
  if (count != nullptr) {
    ++*count;
  }
}

// The parent stack emptied: when the stack has any parent, every node taken off the top and freed.
void FreeParents(bifSpecInst_s* spec) {
  ds::dsLinkedListNode_s* end = &spec->parents;
  for (ds::dsLinkedListNode_s* node = spec->parents.prevPtr; node != nullptr; node = node->prevPtr) {
    end = node;
  }
  uint32_t count = 0;
  for (ds::dsLinkedListNode_s* node = end->nextPtr; node != nullptr; node = node->nextPtr) {
    ++count;
  }
  if (count == 0) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = spec->parents.nextPtr; node != nullptr; node = spec->parents.nextPtr) {
    ds::dsLinkedListNode_s* previous = node->prevPtr;
    if (previous != nullptr) {
      previous->nextPtr = node->nextPtr;
    }
    ds::dsLinkedListNode_s* next = node->nextPtr;
    if (next != nullptr) {
      next->prevPtr = node->prevPtr;
    }
    node->prevPtr = nullptr;
    node->nextPtr = nullptr;
    gl::glMemFree(node);
  }
}

// The table the parser reads a spec's items with (0x82BDA61C): the normal one unless a reader swapped in its own.
const bifSpecItemHandlerFunc* g_itemHandlers = kItemHandlers;

}  // namespace

const bifSpecItemHandlerFunc*& bifSpecGetItemHandlerTable() {
  return g_itemHandlers;
}

const bifSpecItemHandlerFunc* bifSpecGetNormalItemHandlers() {
  return kItemHandlers;
}

// bifSpecInstReset(spec): the parent stack freed and the parser's state cleared (its group lists and journal fields are
// left as they are).
void bifSpecInstReset(bifSpecInst_s* spec) {
  FreeParents(spec);
  spec->parents.prevPtr = nullptr;
  spec->parents.nextPtr = nullptr;
  spec->itemsHandled = 0;
  spec->sectionParent = nullptr;
  spec->factory = nullptr;
  spec->animCounter = nullptr;
  spec->owner = nullptr;
  spec->animAidStem = nullptr;
  spec->branchTemplate = nullptr;
  spec->fruitPointTemplate = nullptr;
  spec->headTemplate = nullptr;
  spec->vegBoostTemplate = nullptr;
  spec->budTemplate = nullptr;
  spec->vegetableTemplate = nullptr;
}
DETIP_NATIVE(sub_822BE1C8, bifSpecInstReset);

// bifSpecInstCreateBifCollaboration(spec, items, owner, factory, counter, animAidStem, out, count): as many items as
// are not handled yet, from the first, passed to their handlers (the first section parent any of them opens kept),
// with count cleared group lists for them to join, handed out to out (16 bytes each) afterwards. Returns that first
// section parent.
bifPartInst_s* bifSpecInstCreateBifCollaboration(bifSpecInst_s* spec, const dbBifSpecItem_s* items, avatar::avatarInst_s* owner, bifFactory_s* factory, bifSpecAnimCounter_s* counter, const char* animAidStem, bifSpecInstCollaborationEntry_s* out, int32_t count) {
  spec->factory = factory;
  spec->animCounter = counter;
  spec->owner = owner;
  spec->animAidStem = animAidStem;
  int32_t total = 0;
  if (items != nullptr) {
    for (const dbBifSpecItem_s* item = items; item->common.itemEnum != dbBifSpecItem_Null; item = dbBifSpecItemNext(item)) {
      ++total;
    }
  }
  spec->groupLists = static_cast<ds::dsLinkedListNode_s*>(gl::glMemAlloc(static_cast<uint32_t>(count) * static_cast<uint32_t>(sizeof(ds::dsLinkedListNode_s))));
  for (int32_t index = 0; index < count; ++index) {
    ds::dsLinkedListNode_s& list = spec->groupLists[index];
    list.prevPtr = nullptr;
    list.nextPtr = nullptr;
  }
  bifPartInst_s* firstParent = nullptr;
  const int32_t handled = spec->itemsHandled;
  if (handled < total) {
    const dbBifSpecItem_s* item = items;
    for (int32_t left = total - handled; left != 0; --left) {
      const bifSpecItemHandlerFunc handler = g_itemHandlers[item->common.itemEnum];
      if (handler != nullptr) {
        handler(spec, item, nullptr);
      }
      ++spec->itemsHandled;
      if (firstParent == nullptr && spec->sectionParent) {
        firstParent = spec->sectionParent;
      }
      item = dbBifSpecItemNext(item);
    }
  }
  for (int32_t index = 0; index < count; ++index) {
    const ds::dsLinkedListNode_s& list = spec->groupLists[index];
    bifSpecInstCollaborationEntry_s& entry = out[index];
    entry.list.prevPtr = list.prevPtr;
    entry.list.nextPtr = list.nextPtr;
    entry.unknown_0C = 0;
  }
  gl::glMemFree(spec->groupLists);
  return firstParent;
}
DETIP_NATIVE(sub_822BE2D0, bifSpecInstCreateBifCollaboration);

// bifSpecGetPartCatalystGrowthStage(spec, items, catalyst): the growth stage the catalyst handlers find for the items
// (the first that answers wins), or -1.
int32_t bifSpecGetPartCatalystGrowthStage(bifSpecInst_s* spec, const dbBifSpecItem_s* items, uint32_t catalyst) {
  const uint32_t taken = catalyst;
  int32_t stage = -1;
  if (items->common.itemEnum == dbBifSpecItem_Null) {
    return -1;
  }
  const dbBifSpecItem_s* item = items;
  do {
    const bifSpecCatalystHandlerFunc handler = kCatalystHandlers[item->common.itemEnum];
    if (handler != nullptr && handler(spec, item, &stage, &taken, nullptr) != 0) {
      break;
    }
    item = dbBifSpecItemNext(item);
  } while (item->common.itemEnum != dbBifSpecItem_Null);
  return stage;
}
DETIP_NATIVE(sub_822BE438, bifSpecGetPartCatalystGrowthStage);

// bifSpecCatalystBranch(spec, item, stage, catalyst, count) (name proposed; no function in the IDB): a branch that
// needs a catalyst grows at its growth stage on any catalyst; asked to count, it counts.
int32_t bifSpecCatalystBranch([[maybe_unused]] bifSpecInst_s* spec, const dbBifSpecItem_s* item, int32_t* stage, [[maybe_unused]] const uint32_t* catalyst, uint32_t* count) {
  const dbBifSpecItem_Branch_Structure_s& branch = item->branch;
  if (branch.requiresCatalyst == 0) {
    return 0;
  }
  if (stage != nullptr) {
    *stage = branch.growthStage;
    return 1;
  }
  CountCatalystTaker(count);
  return 0;
}
DETIP_NATIVE(sub_822BE4C8, bifSpecCatalystBranch);

// bifSpecCatalystBud(spec, item, stage, catalyst, count) (name proposed; no function in the IDB): a bud that awaits a
// catalyst grows at its growth stage on a catalyst equal to its mask; otherwise, asked to count, it counts.
int32_t bifSpecCatalystBud([[maybe_unused]] bifSpecInst_s* spec, const dbBifSpecItem_s* item, int32_t* stage, const uint32_t* catalyst, uint32_t* count) {
  const dbBifSpecItem_Bud_Structure_s& bud = item->bud;
  if (bud.requiresCatalyst == 0) {
    return 0;
  }
  if (stage != nullptr && bud.catalystMask == *catalyst) {
    *stage = bud.growthStage;
    return 1;
  }
  CountCatalystTaker(count);
  return 0;
}
DETIP_NATIVE(sub_822BE508, bifSpecCatalystBud);

// bifSpecCatalystVegBoost(spec, item, stage, catalyst, count) (name proposed; no function in the IDB): a vegetable
// boost never answers; asked to count, it counts.
int32_t bifSpecCatalystVegBoost([[maybe_unused]] bifSpecInst_s* spec, [[maybe_unused]] const dbBifSpecItem_s* item, [[maybe_unused]] int32_t* stage, [[maybe_unused]] const uint32_t* catalyst, uint32_t* count) {
  CountCatalystTaker(count);
  return 0;
}
DETIP_NATIVE(sub_822BE558, bifSpecCatalystVegBoost);

}  // namespace detip::native::bif
