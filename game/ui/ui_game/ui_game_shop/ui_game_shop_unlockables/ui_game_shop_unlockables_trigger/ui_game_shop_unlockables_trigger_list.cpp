// ui_game_shop_unlockables_trigger_list, native: the lists of shop unlockable triggers (stage 1
// game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_trigger/
// ui_game_shop_unlockables_trigger_list.cpp, docs/re/shop.md 2.1). Each of the manager's 8 lists holds the table rows
// still waiting on one kind of trigger, sorted by their tags. A row waits on list n while bit n of its waiting bits is
// set; when the game reports a value of that kind, the rows it meets come off the list and are unlocked once nothing
// else holds them.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

using namespace unlockables;

namespace {

using RowPtr = Ptr<uiGameShopUnlockablesRow_s>;

// The trigger lists by their bit.
constexpr uint32_t kTriggerCount = 1;     // met by a count at or above the row's, unsigned
constexpr uint32_t kTriggerTagFirst = 2;  // lists 2 to 5 are met by a tag
constexpr uint32_t kTriggerTagLast = 5;
constexpr uint32_t kTriggerBelowFour = 6;
constexpr uint32_t kTriggerGroup = 7;
constexpr uint32_t kTriggerOneToSix = 8;

// The row's trigger value for list `bit` (1 to 8).
uint32_t TriggerValue(const uiGameShopUnlockablesRow_s* row, uint32_t bit) {
  return row->record.triggerValues[bit - 1];
}

// A row whose trigger was met: its bit cleared, the manager told with the bits left, and its element taken off the
// list. The callback is meItemUnlockedCallback whatever the caller passed (the compiler folded the only one in).
void MeetTrigger(uiGameShopUnlockablesTriggerList_s* triggers, RowPtr* element, uint32_t bit, uiGameShopUnlockablesManagerInst_s* manager) {
  uiGameShopUnlockablesRow_s* const row = *element;
  row->waiting &= ~ShiftLeftWord(1u, bit);
  const uiGameShopUnlockablesRow_s* const met = *element;
  meItemUnlockedCallback(manager, met->record.tag, met->waiting, met->record.sortKey);
  ds::dsList2RemoveBlock(&triggers->list, element);
}

// The walk of a trigger list for one reported value: every waiting row `meets` accepts is met (the walk steps back over
// the element taken off; the original walks by address, the index here wraps below 0 as its address steps back before
// the first element).
template <typename Meets>
void CheckList(uiGameShopUnlockablesTriggerList_s* triggers, uiGameShopUnlockablesManagerInst_s* manager, Meets meets) {
  uint32_t end = static_cast<uint32_t>(TriggerElementsEnd(triggers) - TriggerElements(triggers));
  for (uint32_t index = 0; index < end; ++index) {
    RowPtr* const element = TriggerElements(triggers) + index;
    const uiGameShopUnlockablesRow_s* const row = *element;
    if (row->waiting == 0) {
      continue;
    }
    const uint32_t bit = triggers->bit;
    if (!meets(row, bit)) {
      continue;
    }
    MeetTrigger(triggers, element, bit, manager);
    --index;
    --end;
  }
}

}  // namespace

// uiGameShopUnlockablesTriggerListAddEntry(triggers, row): a row added to a trigger list when it waits on it: list 1
// when its value is above 1 (unsigned), lists 2 to 5 when theirs isn't 1, list 6 below 4, list 7 a group of 1 to 22,
// list 8 a value of 1 to 6. The row's bit for the list is set and the list sorted again. Returns whether it was added.
uint32_t uiGameShopUnlockablesTriggerListAddEntry(uiGameShopUnlockablesTriggerList_s* triggers, uiGameShopUnlockablesRow_s* row) {
  const uint32_t bit = triggers->bit;
  bool waits = false;
  switch (bit) {
    case kTriggerCount:
      waits = TriggerValue(row, kTriggerCount) > 1u;
      break;
    case 2:
    case 3:
    case 4:
    case 5:
      waits = TriggerValue(row, bit) != 1u;
      break;
    case kTriggerBelowFour:
      waits = static_cast<int32_t>(TriggerValue(row, kTriggerBelowFour)) < 4;
      break;
    case kTriggerGroup: {
      const int32_t group = static_cast<int32_t>(TriggerValue(row, kTriggerGroup));
      waits = group >= kUnlockablesGroupFirst && group < kUnlockablesGroupEnd;
      break;
    }
    case kTriggerOneToSix: {
      const int32_t value = static_cast<int32_t>(TriggerValue(row, kTriggerOneToSix));
      waits = value > 0 && value < 7;
      break;
    }
    default:
      break;
  }
  if (!waits) {
    return 0;
  }
  ds::dsList2_s* const list = &triggers->list;
  *static_cast<RowPtr*>(ds::dsList2InsertAndClear(list)) = row;
  row->waiting |= ShiftLeftWord(1u, triggers->bit);
  uint8_t* const first = list->base;
  if (list->top.get() > first) {
    crt::qsort(first, list->listSize, list->blockSize, uiGameShopUnlockablesTriggerListCompare);
  }
  return 1;
}
DETIP_NATIVE(sub_825B2F10, uiGameShopUnlockablesTriggerListAddEntry);

// uiGameShopUnlockablesTriggerListCompare(a, b) (name proposed): the sort order of two elements by their rows' tags:
// -1, 0 or 1.
int32_t uiGameShopUnlockablesTriggerListCompare(const void* a, const void* b) {
  const int32_t first = (*static_cast<const RowPtr*>(a))->record.tag;
  const int32_t second = (*static_cast<const RowPtr*>(b))->record.tag;
  if (first < second) {
    return -1;
  }
  return first > second ? 1 : 0;
}
DETIP_NATIVE(sub_825B3070, uiGameShopUnlockablesTriggerListCompare);

// uiGameShopUnlockablesTriggerListSearch(element, key) (name proposed): where a key (a tag) lies against an element's
// row: 1 below it, 2 above it, 0 equal.
int32_t uiGameShopUnlockablesTriggerListSearch(void* element, void* key) {
  const int32_t value = (*static_cast<const RowPtr*>(element))->record.tag;
  const int32_t wanted = *static_cast<const int32_t*>(key);
  if (wanted < value) {
    return 1;
  }
  return wanted > value ? 2 : 0;
}
DETIP_NATIVE(sub_825B30A0, uiGameShopUnlockablesTriggerListSearch);

// uiGameShopUnlockablesTriggerListCheckU32(triggers, value, callback, manager): a value reported to list 1 (rows whose
// value is at most it, unsigned) or to lists 6 to 8 (rows whose value equals it). Lists 2 to 5 take tags.
void uiGameShopUnlockablesTriggerListCheckU32(uiGameShopUnlockablesTriggerList_s* triggers, uint32_t value, [[maybe_unused]] uiGameShopUnlockablesItemCallback callback, uiGameShopUnlockablesManagerInst_s* manager) {
  CheckList(triggers, manager, [value](const uiGameShopUnlockablesRow_s* row, uint32_t bit) {
    switch (bit) {
      case kTriggerCount:
        return value >= TriggerValue(row, kTriggerCount);
      case kTriggerBelowFour:
      case kTriggerGroup:
      case kTriggerOneToSix:
        return TriggerValue(row, bit) == value;
      default:
        return false;
    }
  });
}
DETIP_NATIVE(sub_825B30D0, uiGameShopUnlockablesTriggerListCheckU32);

// uiGameShopUnlockablesTriggerListCheckTag(triggers, tag, callback, manager): a tag reported to lists 2 to 5: the rows
// whose value is the tag.
void uiGameShopUnlockablesTriggerListCheckTag(uiGameShopUnlockablesTriggerList_s* triggers, int32_t tag, [[maybe_unused]] uiGameShopUnlockablesItemCallback callback, uiGameShopUnlockablesManagerInst_s* manager) {
  CheckList(triggers, manager, [tag](const uiGameShopUnlockablesRow_s* row, uint32_t bit) { return bit >= kTriggerTagFirst && bit <= kTriggerTagLast && TriggerValue(row, bit) == static_cast<uint32_t>(tag); });
}
DETIP_NATIVE(sub_825B31F8, uiGameShopUnlockablesTriggerListCheckTag);

}  // namespace detip::native::ui
