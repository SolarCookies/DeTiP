// entity_strategy_pinata_animal_interrupt, native: the interrupts that break into a pinata animal's strategy (being
// hit, called, scared and the like) and their handlers.
//
// The strategy keeps its interrupt state in _interrupt (entityStrategyPinataAnimalInterrupt_s): the unhandled
// interrupts as two masks (subMasks), the pending interrupt and its handler method, and wasSleepActive. A mask has its
// group in the top four bits (1 or 2) and one interrupt per bit in the other 28, so an empty mask of group g is
// g << 28.
//
// What an interrupt does depends on the strategy running: the actor's interrupt handler table (one per special
// character, entity_strategy_pinata_animal_interrupt_methodtable.cpp) holds a row per strategy from 1051 on: the
// strategy id, then a handler definition (the next strategy and the handler method) per interrupt.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// An interrupt mask: its group in the top four bits (1 or 2), one interrupt per bit in the other 28.
constexpr uint32_t kGroupMask = 0xF0000000;
constexpr uint32_t kGroupFirst = 0x10000000;
constexpr uint32_t kGroupSecond = 0x20000000;
constexpr uint32_t kInterruptMask = 0x0FFFFFFF;
constexpr uint32_t kInterruptBits = 28;
constexpr uint32_t kInterruptCount = 39;  // 28 in the first group, 11 in the second

// The handler methods of a definition (the interruptmethods asset gives each strategy and interrupt one).
constexpr int32_t kMethodExitToNext = 1;     // the strategy exits; the next strategy is requested
constexpr int32_t kMethodRequestNext = 2;    // the next strategy is requested for when the strategy ends
constexpr int32_t kMethodTryNext = 3;        // the next strategy is tried now
constexpr int32_t kMethodIgnore = 4;         // handled by doing nothing
constexpr int32_t kMethodBlock = 5;          // not handled: the strategy keeps the interrupt out
constexpr int32_t kMethodExitAndChoose = 6;  // the strategy exits and the animal picks something else
constexpr int32_t kMethodExit = 7;           // the strategy exits; nothing is requested
constexpr uint32_t kMethodCount = 7;


// Each group's mask of every interrupt (820E6D40) and the interrupts in priority order (820E6D48), guest constant data.
constexpr uint32_t kGroupAllMasks[2] = {0x1FFFFFFF, 0x2FFFFFFF};
constexpr uint32_t kInterruptOrder[kInterruptCount] = {
    0x20000200, 0x10000001, 0x20000008, 0x10000002, 0x10000004, 0x10000008, 0x20000010, 0x20000004, 0x10000010, 0x10000020,
    0x10000040, 0x10000080, 0x10000100, 0x10000200, 0x10000400, 0x14000000, 0x10000800, 0x12000000, 0x20000020, 0x10001000,
    0x20000400, 0x11000000, 0x20000080, 0x10002000, 0x10004000, 0x10400000, 0x10008000, 0x10010000, 0x10020000, 0x10040000,
    0x10080000, 0x10100000, 0x10200000, 0x10800000, 0x18000000, 0x20000001, 0x20000002, 0x20000040, 0x20000100,
};

// The priority of each interrupt index built from the order (83DBE1C0, 1 the highest) and its initialised flag before
// it (83DBE1BC): the strategies' file statics.
uint32_t gPriorityTable[kInterruptCount];
uint32_t gPriorityTableInitialised;

// The group of a mask, 1 or 2 (1 for any other top nibble).
uint32_t Group(uint32_t mask) {
  return (mask & kGroupMask) == kGroupSecond ? 2u : 1u;
}

// The group's word of the unhandled masks.
uint32_t& GroupWord(interruptMask_s* interrupt, uint32_t group) {
  return interrupt->subMasks[group - 1];
}

// The interrupts of mask taken out of the unhandled masks of its group.
void ClearHandled(interruptMask_s* interrupt, uint32_t mask) {
  const uint32_t group = Group(mask);
  uint32_t& word = GroupWord(interrupt, group);
  word = ((word & ~mask) & kInterruptMask) | (group << 28);
}

// No interrupt left unhandled.
void ResetUnhandled(interruptMask_s* interrupt) {
  interrupt->subMasks[0] = kGroupFirst;
  interrupt->subMasks[1] = kGroupSecond;
}

// The handler definition of an interrupt index while strategyId runs. The table has a row for each of the game's
// strategies. Native only: a custom strategy gives its own definition or has that of the strategy it is like, and an id
// without a row has Stand's, where the original reads past the table.
const interruptHandlerDefinition_s* Definition(const table::interruptHandlerTableRow_s* table, uint32_t strategyId, uint32_t index) {
  if (const custom::Program* const program = custom::Find(static_cast<int32_t>(strategyId))) {
    if (const interruptHandlerDefinition_s* const own = custom::InterruptOverride(static_cast<int32_t>(strategyId), index)) {
      return own;
    }
    strategyId = static_cast<uint32_t>(program->like);
  }
  const uint32_t row = strategyId - table::kInterruptFirstStrategyId;
  constexpr uint32_t kStandRow = custom::kStandId - table::kInterruptFirstStrategyId;
  return &table[row < static_cast<uint32_t>(table::kInterruptStrategies) ? row : kStandRow].definitions[index];
}

}  // namespace

// entityStrategyPinataAnimalInterruptIsActivelyHandledByStrategy(strategy, strategyId, actor): whether strategyId
// handles interrupt 11 of the first group (mask 0x10000800) with a method from 1 to 9 other than kMethodBlock; never
// for none.
int32_t entityStrategyPinataAnimalInterruptIsActivelyHandledByStrategy(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, avatar::avatarInst_s* actor) {
  (void)strategy;
  if (strategyId == kStrategyIdNone) {
    return 0;
  }
  const uint32_t index = entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(kGroupFirst | 0x800u);
  const table::interruptHandlerTableRow_s* table = entityStrategyPinataAnimalInterruptGetHandlerMethodTable(actor);
  const uint32_t method = static_cast<uint32_t>(Definition(table, static_cast<uint32_t>(strategyId), index)->handlerMethod);
  if (method - 1 > 8) {
    return 0;
  }
  return static_cast<int32_t>(method) == kMethodBlock ? 0 : 1;
}
DETIP_NATIVE(sub_824A71F0, entityStrategyPinataAnimalInterruptIsActivelyHandledByStrategy);

// entityStrategyPinataAnimalInterruptHandleMask(strategy, mask): 1 when any interrupt of the two word mask is
// unhandled, and then all of them are taken out of the unhandled masks (each word's group from the mask); else 0.
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask) {
  interruptMask_s* interrupt = &strategy->_interrupt.unhandledInterruptMask;
  bool any = false;
  for (uint32_t i = 0; i < 2 && !any; ++i) {
    any = ((mask->subMasks[i] & interrupt->subMasks[i]) & kInterruptMask) != 0;
  }
  if (!any) {
    return 0;
  }
  // The original reads both unhandled words before it stores the first, and the mask's second word after.
  const uint32_t first = mask->subMasks[0];
  const uint32_t unhandledSecond = interrupt->subMasks[1];
  interrupt->subMasks[0] = ((interrupt->subMasks[0] & ~first) & kInterruptMask) | (first & kGroupMask);
  const uint32_t second = mask->subMasks[1];
  interrupt->subMasks[1] = ((unhandledSecond & ~second) & kInterruptMask) | (second & kGroupMask);
  return 1;
}
DETIP_NATIVE(sub_824A7720, entityStrategyPinataAnimalInterruptHandleMask);

// entityStrategyPinataAnimalInterruptHandleSingle(strategy, mask): whether any interrupt of mask was unhandled; they
// are taken out of the unhandled masks either way.
int32_t entityStrategyPinataAnimalInterruptHandleSingle(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask) {
  interruptMask_s* interrupt = &strategy->_interrupt.unhandledInterruptMask;
  const int32_t unhandled = ((GroupWord(interrupt, Group(mask)) & mask) & kInterruptMask) != 0 ? 1 : 0;
  ClearHandled(interrupt, mask);
  return unhandled;
}
DETIP_NATIVE(sub_824A7790, entityStrategyPinataAnimalInterruptHandleSingle);

// entityStrategyPinataAnimalInterrupt_meCallExitInterrupted(strategy): the current strategy's ExitInterrupted, when it
// has one, after its move is aborted and the home is told the strategy changed.
void entityStrategyPinataAnimalInterrupt_meCallExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t current = strategy->_selector.staticTableActiveEntryIndex;
  if (current == -1) {
    return;
  }
  entityStrategyPinataSelectorEntry_s* entry = &static_cast<entityStrategyPinataSelectorEntry_s*>(strategy->_selector.table)[current];
  if (entry == nullptr || entry->exitInterrupted == nullptr) {
    return;
  }
  entityStrategyPinataAnimalMoveAbort(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  entry->exitInterrupted(strategy);
}
DETIP_NATIVE(sub_824A7D60, entityStrategyPinataAnimalInterrupt_meCallExitInterrupted);

// entityStrategyPinataAnimalInterrupt_meHandleInterrupt(strategy, interrupt, definition, mask): an unhandled interrupt
// handled by its definition's method, which takes it out of the unhandled masks unless the strategy exits with it
// pending (methods 1 and 7). 0 when the method does not handle it (kMethodBlock, or a next strategy that cannot be
// done); always 1 while a controller drives the animal.
int32_t entityStrategyPinataAnimalInterrupt_meHandleInterrupt(entityStrategyPinataAnimalInst_s* strategy, interruptMask_s* interrupt, const interruptHandlerDefinition_s* definition, uint32_t mask) {
  if (strategy->_controller != nullptr) {
    return 1;
  }
  const uint32_t method = static_cast<uint32_t>(definition->handlerMethod);
  if (method - 1 >= kMethodCount) {
    return 1;
  }
  entityStrategyPinataAnimalInterrupt_s& state = strategy->_interrupt;
  int32_t handled = 1;
  switch (static_cast<int32_t>(method)) {
    case kMethodExitToNext:
      state.pendingInterrupt = mask;
      state.pendingMethod = kMethodExitToNext;
      strategy->_selector.priorityNextStrategy = static_cast<int32_t>(definition->defaultNextStrategy);
      entityStrategyPinataAnimalInterrupt_meCallExitInterrupted(strategy);
      return 1;
    case kMethodRequestNext:
      state.pendingInterrupt = mask;
      state.pendingMethod = kMethodRequestNext;
      strategy->_selector.priorityNextStrategy = static_cast<int32_t>(definition->defaultNextStrategy);
      break;
    case kMethodTryNext:
      if (entityStrategyPinataSelectorTryToDo(strategy, static_cast<int32_t>(definition->defaultNextStrategy), &strategy->_selector) == 0) {
        handled = 0;
      }
      break;
    case kMethodIgnore:
      break;
    case kMethodBlock:
      handled = 0;
      break;
    case kMethodExitAndChoose:
      entityStrategyPinataAnimalInterrupt_meCallExitInterrupted(strategy);
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      break;
    case kMethodExit:
      state.pendingInterrupt = mask;
      state.pendingMethod = kMethodExit;
      entityStrategyPinataAnimalInterrupt_meCallExitInterrupted(strategy);
      return 1;
  }
  ClearHandled(interrupt, mask);
  return handled;
}
DETIP_NATIVE(sub_824A7B80, entityStrategyPinataAnimalInterrupt_meHandleInterrupt);

// entityStrategyPinataAnimalInterruptRunDefaultHandler(strategy): each tick, the unhandled interrupts handled in
// priority order by the running strategy's handler table, until one is handled (then all are dropped). A pending exit
// (methods 1 and 7) whose strategy has finished its goals ends with the animal picking something else and every
// interrupt dropped; a pending interrupt met again, or of a higher priority than the next unhandled one, drops them all
// too.
void entityStrategyPinataAnimalInterruptRunDefaultHandler(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t current = static_cast<int32_t>(strategy->_strategy.strategyId);
  const table::interruptHandlerTableRow_s* table = entityStrategyPinataAnimalInterruptGetHandlerMethodTable(actor);
  if (current == kStrategyIdNone) {
    return;
  }
  entityStrategyPinataAnimalInterrupt_s& state = strategy->_interrupt;
  interruptMask_s* interrupt = &state.unhandledInterruptMask;
  const int32_t pending = state.pendingMethod;
  actor::actorMindInst_s* mind = ActorMind(actor);
  bool clearPending = false;
  bool chooseAgain = false;
  if (pending == kMethodExitToNext || pending == kMethodExit) {
    if (GoalListEmpty(mind)) {
      clearPending = true;
      chooseAgain = true;
    }
  } else if (pending == kMethodRequestNext) {
    clearPending = strategy->_selector.priorityNextStrategy == kStrategyIdNone;
  }
  if (clearPending) {
    state.pendingInterrupt = 0;
    state.pendingMethod = 0;
    if (chooseAgain) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      ResetUnhandled(interrupt);
      return;
    }
  }

  if (interrupt->subMasks[0] == kGroupFirst && interrupt->subMasks[1] == kGroupSecond) {
    return;
  }
  for (uint32_t i = 0; i < kInterruptCount; ++i) {
    const uint32_t mask = kInterruptOrder[i];
    if (((GroupWord(interrupt, Group(mask)) & mask) & kInterruptMask) == 0) {
      continue;
    }
    const uint32_t pendingInterrupt = state.pendingInterrupt;
    if (pendingInterrupt != 0) {
      if (mask == pendingInterrupt) {
        ResetUnhandled(interrupt);
        return;
      }
      const uint32_t pendingPriority = gPriorityTable[entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(pendingInterrupt)];
      const uint32_t priority = gPriorityTable[entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(mask)];
      if (pendingPriority < priority) {
        ResetUnhandled(interrupt);
        return;
      }
    }
    const interruptHandlerDefinition_s* definition = Definition(table, static_cast<uint32_t>(current), entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(mask));
    if (entityStrategyPinataAnimalInterrupt_meHandleInterrupt(strategy, interrupt, definition, mask) != 0) {
      ResetUnhandled(interrupt);
      return;
    }
  }
}
DETIP_NATIVE(sub_824A7820, entityStrategyPinataAnimalInterruptRunDefaultHandler);

// entityStrategyPinataAnimalInterruptClearAllHandledByStrategy(strategy, strategyId): as strategyId ends, the
// unhandled interrupts it ignores or blocks (methods 4 and 5) are dropped.
void entityStrategyPinataAnimalInterruptClearAllHandledByStrategy(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId) {
  const table::interruptHandlerTableRow_s* table = entityStrategyPinataAnimalInterruptGetHandlerMethodTable(Actor(strategy));
  if (strategyId == kStrategyIdNone) {
    return;
  }
  interruptMask_s* interrupt = &strategy->_interrupt.unhandledInterruptMask;
  bool any = false;
  for (uint32_t i = 0; i < 2 && !any; ++i) {
    any = ((kGroupAllMasks[i] & interrupt->subMasks[i]) & kInterruptMask) != 0;
  }
  if (!any) {
    return;
  }
  for (uint32_t w = 0; w < 2; ++w) {
    // Each word's interrupts by the group in its top nibble, read once.
    const uint32_t groupBits = interrupt->subMasks[w] & kGroupMask;
    const uint32_t bits = Group(groupBits) == 1 ? kInterruptBits : kInterruptCount - kInterruptBits;
    uint32_t bit = 1;
    for (uint32_t n = 0; n < bits; ++n, bit <<= 1) {
      const uint32_t mask = bit | groupBits;
      const int32_t method = Definition(table, static_cast<uint32_t>(strategyId), entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(mask))->handlerMethod;
      if (method >= kMethodIgnore && method <= kMethodBlock) {
        ClearHandled(interrupt, mask);
      }
    }
  }
}
DETIP_NATIVE(sub_824A7A18, entityStrategyPinataAnimalInterruptClearAllHandledByStrategy);

// entityStrategyPinataAnimalInterrupt_meInitialisePriorityOrderTable(): each interrupt index's priority, its place in
// the priority order (1 the first, 40 for one not in it), and the table marked initialised.
void entityStrategyPinataAnimalInterrupt_meInitialisePriorityOrderTable() {
  for (uint32_t index = 0; index < kInterruptCount; ++index) {
    const uint32_t mask = ((index / kInterruptBits + 1) << 28) | (1u << (index % kInterruptBits));
    uint32_t place = 0;
    while (place < kInterruptCount && kInterruptOrder[place] != mask) {
      ++place;
    }
    gPriorityTable[index] = place + 1;
  }
  gPriorityTableInitialised = 1;
}
DETIP_NATIVE(sub_824A7E40, entityStrategyPinataAnimalInterrupt_meInitialisePriorityOrderTable);

// interruptMask_Serialise(stream, mask): the two subMasks (8 bytes).
int32_t interruptMask_Serialise(serialise::serialiseStream_s* stream, interruptMask_s* mask) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(interruptMask_s)));
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    serialise::RWInt(stream, &mask->subMasks[i], "subMasks");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824A7F18, interruptMask_Serialise);

// entityStrategyPinataAnimalInterrupt_Serialise(stream, interrupt): the interrupt state (20 bytes):
// unhandledInterruptMask, pendingInterrupt, pendingMethod, wasSleepActive.
int32_t entityStrategyPinataAnimalInterrupt_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInterrupt_s* interrupt) {
  constexpr uint32_t kNodeInterruptMask = static_cast<uint32_t>(-22488);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalInterrupt_s)));
  serialise::RWStructure(stream, &interrupt->unhandledInterruptMask, "unhandledInterruptMask", kNodeInterruptMask, 1, interruptMask_Serialise);
  serialise::RWInt(stream, &interrupt->pendingInterrupt, "pendingInterrupt");
  serialise::RWIntLeaveSuccess(stream, &interrupt->pendingMethod, "pendingMethod");
  serialise::RWBool(stream, &interrupt->wasSleepActive, "wasSleepActive");
  return 1;
}
DETIP_NATIVE(sub_824A7FC8, entityStrategyPinataAnimalInterrupt_Serialise);

// interruptHandlerDefinition_Serialise(stream, definition): defaultNextStrategy and handlerMethod (8 bytes).
int32_t interruptHandlerDefinition_Serialise(serialise::serialiseStream_s* stream, interruptHandlerDefinition_s* definition) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(interruptHandlerDefinition_s)));
  serialise::RWIntLeaveSuccess(stream, &definition->defaultNextStrategy, "defaultNextStrategy");
  serialise::RWIntLeaveSuccess(stream, &definition->handlerMethod, "handlerMethod");
  return 1;
}
DETIP_NATIVE(sub_824A8168, interruptHandlerDefinition_Serialise);

// interruptHandlerTableRow_Serialise(stream, row): a strategy's row (316 bytes): currentStrategy and its 39
// definitions.
int32_t interruptHandlerTableRow_Serialise(serialise::serialiseStream_s* stream, table::interruptHandlerTableRow_s* row) {
  constexpr uint32_t kNodeHandlerDefinition = static_cast<uint32_t>(-22486);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(table::interruptHandlerTableRow_s)));
  serialise::RWIntLeaveSuccess(stream, &row->currentStrategy, "currentStrategy");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kInterruptCount; ++i) {
    serialise::RWStructure(stream, &row->definitions[i], "definitions", kNodeHandlerDefinition, 1, interruptHandlerDefinition_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824A8240, interruptHandlerTableRow_Serialise);

// entityStrategyPinataAnimal_meGetInterruptIndex(mask): the index of the mask's lowest interrupt across both groups
// (28 per group; 28 when no bit is set).
uint32_t entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(uint32_t mask) {
  const uint32_t group = (mask & kGroupMask) == kGroupSecond ? 2u : 1u;
  const uint32_t bits = mask & kInterruptMask;
  uint32_t bit = 1;
  uint32_t index = 0;
  while ((bit & bits) == 0) {
    ++index;
    bit <<= 1;
    if (index >= kInterruptBits) {
      break;
    }
  }
  return (group - 1) * kInterruptBits + index;
}
DETIP_NATIVE(sub_824A7DD8, entityStrategyPinataAnimalInterrupt_meGetInterruptIndex);

// entityStrategyPinataAnimalInterruptFire(strategy): each tick, the interrupts raised since the last are gathered from
// the animal's body flags and the strategy's state into the two unhandled masks, replacing them. Most one shot flags
// are cleared as they are read. Group 1 is what happens around the animal (hit, called, a directed command, its parent
// mating or at home, a distressed baby); group 2 what the player does with it (a trick asked, a rest asked for, a
// watering).
void entityStrategyPinataAnimalInterruptFire(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityBodyPinataAnimalInst_s* animal = AsAnimalBody(body);
  const int32_t type = TagClass(actor);
  uint32_t first = kGroupFirst;
  uint32_t second = kGroupSecond;
  // Raises one interrupt of a group when the body's flag byte is set; `clear` clears the flag as it does.
  const auto flag = [&](uint32_t& mask, uint32_t offset, uint32_t bits, bool clear) {
    if (BodyFlag(body, offset) != 0) {
      mask |= bits;
      if (clear) {
        BodyFlag(body, offset) = 0;
      }
    }
  };
  const entityBodyPinataAnimalTricks_s& tricks = animal->_tricks;
  if (tricks.requestedTrick != 0 && (tricks.timerDisabled != 0 || tricks.trickRequestedTimer > 0.0f)) {
    second |= 0x20;  // a trick asked of the animal
  }
  flag(second, 1172, 0x10, true);
  flag(second, 1182, 0x200, true);
  if (BodyFlag(body, 1178) != 0 && strategy->_play.playmateWanted != nullptr) {
    second |= 0x80;
    BodyFlag(body, 1178) = 0;
  }
  flag(second, 1171, 0x8, false);
  flag(first, 1102, 0x1, false);
  if (BodyFlag(body, 1069) != 0 && BodyFlag(ActorBody(actor), 1139) != 0) {
    first |= 0x8;
  }
  if (BodyFlag(body, 1056) != 0 || BodyFlag(body, 1054) != 0) {
    first |= 0x200;
    BodyFlag(body, 1056) = 0;
  }
  flag(first, 1075, 0x4, false);
  flag(first, 1057, 0x20, false);
  flag(first, 1063, 0x2, false);
  flag(first, 1076, 0x80, false);
  flag(first, 1066, 0x100, true);
  if (BodyFlag(body, 1065) != 0 && (TagClass(actor) != 2 || (BodyFlag(body, 1127) == 0 && BodyFlag(body, 1098) == 0))) {
    first |= 0x400;
  }
  flag(first, 1098, 0x800, false);
  flag(first, 1106, 0x2000, true);
  flag(first, 1115, 0x4000, true);
  flag(first, 1116, 0x1000, true);
  flag(first, 1121, 0x8000, true);
  if (strategy->_directed.wanted.isSet != 0) {
    first |= 0x40;  // a directed command waiting
  }
  if (strategy->_moveRequest.expireTimer > 0.0f) {
    first |= 0x02000000;
  }
  flag(first, 1130, 0x10000, true);
  flag(first, 1132, 0x20000, true);
  flag(first, 1135, 0x100000, true);
  // A sleepy animal (type 0 only when its body's +1053 is set) whose time control flag is set and +1161 clear:
  // interrupt 0x40000, remembered in wasSleepActive (which clears the body's +1190 the first time).
  entityStrategyPinataAnimalInterrupt_s& state = strategy->_interrupt;
  if ((type != 0 || BodyFlag(body, 1053) != 0) && PinataBody(body)->timeCtrl.flags[0] != 0 && BodyFlag(body, 1161) == 0) {
    first |= 0x40000;
    if (state.wasSleepActive == 0) {
      state.wasSleepActive = 1;
      BodyFlag(body, 1190) = 0;
    }
  }
  if (state.wasSleepActive != 0 && (first & 0x40000) == 0) {
    state.wasSleepActive = 0;
  }
  if (entityStrategyPinataAnimalParentIsAtHome(strategy) != 0) {
    first |= 0x80000;  // the parent is at home
  }
  if (entityStrategyPinataAnimalParentIsMating(strategy) != 0) {
    first |= 0x200000;  // the parent is mating
  }
  // A distressed baby: every baby of the actor's relations asked, the masks they answer gathered.
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(Actor(strategy));
  pinatajuice::pinatajuiceRelationQuery_s query{};
  query.type = 1;
  query.result = 0;
  query.juice = juice;
  ds::dsListIterateAll(juice->juiceRelations.units, pinatajuice::meGetDistressedMaskForAllBabies, &query);
  if ((query.result & 0x7u & ~0x2u) != 0) {
    first |= 0x10;
  }
  flag(second, 1189, 0x400, true);
  if (animal->_specialAbility.potentialTarget != nullptr) {
    first |= 0x400000;
  }
  if (BodyFlag(body, 1164) != 0) {
    BodyFlag(body, 1164) = 0;
    if (animal->rivalTarget != nullptr) {
      first |= 0x01000000;
    }
  }
  if (animal->burnTimer > 0.0f) {
    first |= 0x04000000;
  }
  if (BodyFlag(body, 1159) != 0) {
    first |= 0x08000000;
  }
  flag(second, 1155, 0x1, false);
  // A rest asked for (isBeingDirectedTo with the rest timer, set by message 576).
  if (strategy->isBeingDirectedTo != 0 && strategy->restTimer > 0.0f) {
    second |= 0x2;
    strategy->isBeingDirectedTo = 0;
  }
  flag(second, 1049, 0x4, false);
  if (BodyFlag(body, 1180) != 0) {
    BodyFlag(body, 1180) = 0;
    state.unhandledInterruptMask.subMasks[0] = first;
    state.unhandledInterruptMask.subMasks[1] = second | 0x100;
    return;
  }
  state.unhandledInterruptMask.subMasks[1] = second;
  state.unhandledInterruptMask.subMasks[0] = first;
}
DETIP_NATIVE(sub_824A72C0, entityStrategyPinataAnimalInterruptFire);

// Whether the priority order table is built (the file static at 0x83DBE1BC, read inline by the strategy constructor).
int32_t entityStrategyPinataAnimalInterruptPriorityOrderTableInitialised() {
  return static_cast<int32_t>(gPriorityTableInitialised);
}

}  // namespace detip::native::entity
