// pad_info, native: pad info objects, a source of input of one of four kinds behind a function table: generic (always
// blank), net sync (fed from the network), player (one port) and read all (every port together).

#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pad/pad.h"

namespace detip::native::pad {

namespace {

// nullsub_1, li r3,0 and li r3,1 as the tables share them.
void Null(padInfo_s*) {}
void NullSet(padInfo_s*, uint32_t) {}
uint32_t ReturnZero(const padInfo_s*) {
  return 0;
}
uint32_t ReturnOne(const padInfo_s*) {
  return 1;
}

// A kind of info's function table, as padInfoInit fills it.
struct padInfoFuncs {
  padInfoFunc release;
  padInfoFunc reset;
  padInfoFunc update;
  padInfoGetFunc getPlayer;
  padInfoSetFunc setPlayer;
  padInfoSetFunc setBlock;
  padInfoGetFunc isControllerPresent;
  padInfoWhoFunc whoReleasedButton;
  padInfoWhoFunc whoPressedButton;
  padInfoWhoFunc whoHeldButton;
  padInfoWhoFunc whoHasThisButtonActive;
};

// By padInfoType_e less one: generic, net sync, player, read all.
const padInfoFuncs kFuncs[4] = {
    {Null, padInfoReadAllReset, padInfoGenericUpdate, ReturnZero, NullSet, NullSet, ReturnOne, padInfoGenericWhoHeldButton, padInfoGenericWhoHeldButton, padInfoGenericWhoHeldButton, padInfoGenericWhoHeldButton},
    {Null, padInfoReadAllReset, padInfoNetSyncUpdate, ReturnZero, NullSet, NullSet, ReturnOne, padInfoGenericWhoHeldButton, padInfoGenericWhoHeldButton, padInfoGenericWhoHeldButton, padInfoGenericWhoHeldButton},
    {Null, padInfoReadAllReset, padInfoPlayerUpdate, padInfoReadAllGetPlayer, padInfoPlayerSetPlayer, NullSet, padInfoPlayerIsControllerPresent, padInfoPlayerWhoReleasedButton, padInfoPlayerWhoPressedButton, padInfoPlayerWhoHeldButton, padInfoPlayerWhoHasThisButtonActive},
    {Null, padInfoReadAllReset, padInfoReadAllUpdate, padInfoReadAllGetPlayer, padInfoPlayerSetPlayer, padInfoReadAllSetBlock, padInfoReadAllIsControllerPresent, padInfoReadAllWhoReleasedButton, padInfoReadAllWhoPressedButton, padInfoReadAllWhoHeldButton, padInfoReadAllWhoHasThisButtonActive},
};

}  // namespace

// padInfoInit(slot, type, padType): *slot becomes a new cleared info of type for the padType manager stack, with no
// player and a blank history, its kind's function table (none for an unknown type), and reset.
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t type, uint32_t padType) {
  padInfo_s* const created = static_cast<padInfo_s*>(gl::glMemAlloc(sizeof(padInfo_s)));
  *slot = created;
  std::memset(created, 0, sizeof(padInfo_s));
  created->properties |= 1;
  created->type = type;
  created->player = 0xFFFFFFFF;
  created->padType = padType;
  created->listNode.prevPtr = nullptr;
  created->listNode.nextPtr = nullptr;
  padHistorySetup(&created->history);
  if (type - 1 <= 3) {
    const padInfoFuncs& funcs = kFuncs[type - 1];
    created->release = funcs.release;
    created->reset = funcs.reset;
    created->update = funcs.update;
    created->whoHasThisButtonActive = funcs.whoHasThisButtonActive;
    created->whoHeldButton = funcs.whoHeldButton;
    created->whoPressedButton = funcs.whoPressedButton;
    created->whoReleasedButton = funcs.whoReleasedButton;
    created->isControllerPresent = funcs.isControllerPresent;
    created->setBlock = funcs.setBlock;
    created->setPlayer = funcs.setPlayer;
    created->getPlayer = funcs.getPlayer;
  }
  for (padInfo_s* chained = *slot; chained != nullptr; chained = reinterpret_cast<padInfo_s*>(chained->listNode.nextPtr.get())) {
    chained->reset(chained);
  }
}
DETIP_NATIVE(sub_82254150, padInfoInit);

// padInfoRelease(info): takes info out of its chain, lets its kind release it, and frees it.
void padInfoRelease(padInfo_s* info) {
  info->properties &= ~1u;
  if (ds::dsLinkedListNode_s* prev = info->listNode.prevPtr) {
    prev->nextPtr = info->listNode.nextPtr;
  }
  if (ds::dsLinkedListNode_s* next = info->listNode.nextPtr) {
    next->prevPtr = info->listNode.prevPtr;
  }
  info->listNode.prevPtr = nullptr;
  info->listNode.nextPtr = nullptr;
  info->release(info);
  gl::glMemFree(info);
}
DETIP_NATIVE(sub_82254400, padInfoRelease);

// padInfoUpdate(info): updates info and every info chained after it, each followed by its update callback if it has
// one.
void padInfoUpdate(padInfo_s* info) {
  for (padInfo_s* chained = info; chained != nullptr; chained = reinterpret_cast<padInfo_s*>(chained->listNode.nextPtr.get())) {
    chained->update(chained);
    if (const padInfoCallbackFunc callback = chained->updateCallback) {
      callback(chained, chained->updateCallbackPtr);
    }
  }
}
DETIP_NATIVE(sub_82254488, padInfoUpdate);

// padInfoSetButtonsManual(info, buttons) (name proposed, the beta's padInfoSetButtonsManual with
// padHistorySetButtonsManual inlined): adds buttons to the current page and works out pressed and released again
// against the previous page. Held becomes all the current buttons, as in the original.
void padInfoSetButtonsManual(padInfo_s* info, uint32_t buttons) {
  padHistory_s* history = &info->history;
  padHistoryPage_s* current = &history->history[history->currentPage];
  const padHistoryPage_s* previous = &history->history[MakePageIndexSafe(history->currentPage - 1)];
  const uint32_t before = previous->buttons;
  current->buttons |= buttons;
  CurrentPage(history)->pressed = current->buttons & ~before;
  CurrentPage(history)->released = before & ~current->buttons;
  CurrentPage(history)->held = current->buttons;
}
DETIP_NATIVE(sub_822544F0, padInfoSetButtonsManual);

}  // namespace detip::native::pad
