// pad_manager, native: stacks of pad infos, one per padManagerPad_e. The info on top of a stack reads input each frame;
// the ones pushed under it are kept reset until they are on top again.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list.h"
#include "game/pad/pad.h"
#include "game/pad/pad_pending.h"

namespace detip::native::pad {

namespace {

padInfo_s* NextInChain(const padInfo_s* info) {
  return reinterpret_cast<padInfo_s*>(info->listNode.nextPtr.get());
}

// Resets info and every info chained after it.
void ResetChain(padInfo_s* info) {
  for (padInfo_s* chained = info; chained != nullptr; chained = NextInChain(chained)) {
    chained->reset(chained);
  }
}

// The unit on top of a manager's stack (callers know the stack is not empty).
padManagerUnit_s* TopUnit(const padManager_s& manager) {
  const ds::dsList_s* list = manager.list;
  return reinterpret_cast<padManagerUnit_s*>(list->top - list->blockSize);
}

padManager_s& Manager(uint32_t padType) {
  return padManagerGetWorkspace()[padType];
}

// strncpy_s(dest, 128, src, 127).
void CopyName(char* dest, const char* src) {
  uint32_t length = 0;
  while (length < 127 && src[length] != 0) {
    dest[length] = src[length];
    ++length;
  }
  dest[length] = 0;
}

}  // namespace

padManager_s* padManagerGetWorkspace() {
  static padManager_s* const managers = static_cast<padManager_s*>(AllocateCleared(sizeof(padManager_s) * kManagerCount));
  return managers;
}

// padManagerTick(): on every stack the top info is updated (reset instead while the stack is locked) and every info
// under it reset, each unit stamped with the frame.
void padManagerTick() {
  for (int index = 0; index < kManagerCount; ++index) {
    padManager_s& manager = padManagerGetWorkspace()[index];
    if (manager.size == 0) {
      continue;
    }
    padManagerUnit_s* top = TopUnit(manager);
    const uint32_t ticks = app::appGetTickCount();
    if (manager.lock == 0) {
      padInfoUpdate(top->pad);
    } else {
      ResetChain(top->pad);
    }
    top->lastTickUpdated = ticks;
    for (padManagerUnit_s* below = reinterpret_cast<padManagerUnit_s*>(manager.list->base.get()); below < top; ++below) {
      ResetChain(below->pad);
      below->lastTickUpdated = ticks;
    }
  }
}
DETIP_NATIVE(sub_822545B0, padManagerTick);

// padManagerPush(info, name): info goes on top of its stack under name, and the old top is no longer active.
void padManagerPush(padInfo_s* pad, const char* name) {
  padManager_s& manager = Manager(pad->padType);
  if (manager.size != 0) {
    TopUnit(manager)->active = 0;
  }
  padManagerUnit_s* unit = static_cast<padManagerUnit_s*>(ds::dsListInsert(&manager.list));
  unit->pad = pad;
  CopyName(unit->name, name);
  unit->lastTickUpdated = 0;
  unit->active = 1;
  ++manager.size;
}
DETIP_NATIVE(sub_82254690, padManagerPush);

// padManagerPop(info): takes info off its stack, wherever it is. When it was the top, the info under it becomes active
// and is updated at once, its unit stamped -1.
void padManagerPop(padInfo_s* pad) {
  padManager_s& manager = Manager(pad->padType);
  padInfo_s* top = nullptr;
  if (manager.size != 0) {
    top = TopUnit(manager)->pad;
  }
  const bool wasTop = top == pad;
  ds::dsList_s* const list = manager.list;
  padManagerUnit_s* const end = reinterpret_cast<padManagerUnit_s*>(list->top.get());
  for (padManagerUnit_s* unit = reinterpret_cast<padManagerUnit_s*>(list->base.get()); unit < end; ++unit) {
    if (unit->pad != pad) {
      continue;
    }
    ds::dsListRemoveBlock(manager.list, unit);
    --manager.size;
    if (manager.size != 0 && wasTop) {
      padManagerUnit_s* newTop = TopUnit(manager);
      newTop->active = 1;
      padInfoUpdate(newTop->pad);
      newTop->lastTickUpdated = 0xFFFFFFFF;
    }
    return;
  }
}
DETIP_NATIVE(sub_82254720, padManagerPop);

// padManagerIsActive(info): 1 when info is the top of its stack or chained after it, else 0.
int32_t padManagerIsActive(padInfo_s* pad) {
  const padManager_s& manager = Manager(pad->padType);
  if (manager.size == 0) {
    return 0;
  }
  for (const padInfo_s* chained = TopUnit(manager)->pad; chained != nullptr; chained = NextInChain(chained)) {
    if (chained == pad) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_822547F8, padManagerIsActive);

// padManagerIsActiveConnected(disconnectedPad, padType): asks each info of the active chain whether its controller is
// present; the first that is not is stored in *disconnectedPad (null if none) and its answer, 0, returned. 1 when all
// are, or the stack is empty.
int32_t padManagerIsActiveConnected(void** disconnectedPad, uint32_t unit) {
  *disconnectedPad = nullptr;
  uint32_t present = 1;
  const padManager_s& manager = Manager(unit);
  if (manager.size == 0) {
    return static_cast<int32_t>(present);
  }
  for (padInfo_s* chained = TopUnit(manager)->pad; chained != nullptr;) {
    present = chained->isControllerPresent(chained);
    if (present == 0) {
      *disconnectedPad = chained;
    }
    chained = NextInChain(chained);
    if (present == 0) {
      break;
    }
  }
  return static_cast<int32_t>(present);
}
DETIP_NATIVE(sub_82254858, padManagerIsActiveConnected);

}  // namespace detip::native::pad
