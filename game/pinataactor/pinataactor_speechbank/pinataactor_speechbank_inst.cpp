// pinataactor_speechbank_inst, native: a pinata's speech bank: the phrases it may say, by priority, each with a number
// of repetitions, the strategy it leads to and a type; and gossip when the bank has none.

#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/player/player.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kGossipStrategy = 1000;

speechbankEntry_s* EntryAt(uint8_t* block) {
  return reinterpret_cast<speechbankEntry_s*>(block);
}

// dsListRemoveBlock, inlined: the blocks after `block` moved down over it (when there are any), the list one block
// shorter. The list's size and top are read again after the move.
void RemoveBlockInline(ds::dsList_s* list, uint8_t* block) {
  const uint32_t blockSize = list->blockSize;
  uint8_t* last = list->top.get() - blockSize;
  if (block < last) {
    std::memmove(block, block + blockSize, static_cast<size_t>(last - block));
  }
  uint8_t* top = list->top;
  const uint32_t step = list->blockSize;
  --list->listSize;
  list->top = top - step;
}

// Whether a priority's list has no phrase. A missing list reads as empty (the original reads its words from low guest
// memory, which is zero).
bool IsEmpty(const ds::dsList_s* list) {
  return list == nullptr || list->top == list->base;
}

}  // namespace

// pinataactorSpeechbankInstClearPriority(bank, priority): every phrase of a priority dropped (from the end).
void pinataactorSpeechbankInstClearPriority(pinataactorSpeechbankInst_s* bank, uint32_t priority) {
  if (IsEmpty(bank->list[priority])) {
    return;
  }
  do {
    ds::dsList_s* current = bank->list[priority];
    RemoveBlockInline(current, current->top.get() - current->blockSize);
  } while (bank->list[priority]->top != bank->list[priority]->base);
}
DETIP_NATIVE(sub_825106B0, pinataactorSpeechbankInstClearPriority);

// pinataactorSpeechbankInstRemoveType0(bank, priority) (name proposed): the phrases of type 0 removed from a priority.
// The walk keeps the end it started with and steps past the phrase moved into a removed one's place, as the original
// does.
void pinataactorSpeechbankInstRemoveType0(pinataactorSpeechbankInst_s* bank, uint32_t priority) {
  ds::dsList_s* list = bank->list[priority];
  uint8_t* end = list->top;
  for (uint8_t* entry = list->base; entry < end; entry += sizeof(speechbankEntry_s)) {
    if (EntryAt(entry)->type == 0) {
      RemoveBlockInline(bank->list[priority], entry);
    }
  }
}
DETIP_NATIVE(sub_82510750, pinataactorSpeechbankInstRemoveType0);

// pinataactorSpeechbankInstAddPhrase(bank, phrase, repetitions, priority, nextStrategy, type): a phrase added at a
// priority.
void pinataactorSpeechbankInstAddPhrase(pinataactorSpeechbankInst_s* bank, const char* phrase, int32_t repetitions, uint32_t priority, uint32_t nextStrategy, int32_t type) {
  speechbankEntry_s entry;
  libcmt::strncpy_s(entry.phrase, kSpeechPhraseNameSize, phrase, kSpeechPhraseNameSize - 1);
  entry.repetitions = repetitions;
  entry.nextStrategy = nextStrategy;
  entry.type = type;
  ds::dsListInsertAndSetBlock(&bank->list[priority], &entry);
}
DETIP_NATIVE(sub_825107E0, pinataactorSpeechbankInstAddPhrase);

// pinataactorSpeechbankInstGetRandomPhrase(bank, phraseDest, nextStrategy, isGossip, type): a random phrase of the type
// from the first priority that has one (its repetitions counted down, the phrase dropped at the last), or, when none
// has and the bank may gossip, a piece of gossip for the current player (the strategy then is 1000).
void pinataactorSpeechbankInstGetRandomPhrase(pinataactorSpeechbankInst_s* bank, char* phraseDest, uint32_t* nextStrategy, uint32_t* isGossip, int32_t type) {
  ds::dsList_s* list = nullptr;
  uint32_t priority = 0;
  bool found = false;
  for (; priority < kSpeechPriorities; ++priority) {
    ds::dsList_s* candidate = bank->list[priority];
    if (IsEmpty(candidate)) {
      continue;
    }
    uint8_t* top = candidate->top;
    uint32_t count = 0;
    for (uint8_t* entry = candidate->base; entry < top; entry += sizeof(speechbankEntry_s)) {
      if (EntryAt(entry)->type == type) {
        ++count;
      }
    }
    if (count != 0) {
      list = bank->list[priority];
      found = list != nullptr;
      break;
    }
  }
  if (!found && bank->randomGossipEnabled != 0) {
    const int32_t tag = avatar::avatarInstGetTag(bank->actor);
    if (support::meGetGossip(tag, player::playerInstGetCurrentPlayer(), phraseDest, 0u) == 0) {
      support::meGetGossip(avatar::avatarInstGetTag(bank->actor), player::playerInstGetCurrentPlayer(), phraseDest, 1u);
    }
    *nextStrategy = kGossipStrategy;
    *isGossip = 1u;
    return;
  }
  speechbankEntry_s* entry = meGetRandomEntryOfTypeFromList(list, type);
  if (entry == nullptr) {
    // No priority has a phrase of the type and the bank may not gossip: the original picks from no list and reads the
    // phrase, its strategy and its repetitions (all zero) from low guest memory, then writes -1 there and removes a
    // block of the list past the bank's three; natively the answer is the empty phrase and nothing is written.
    phraseDest[0] = 0;
    *isGossip = 0u;
    *nextStrategy = 0u;
    return;
  }
  libcmt::strncpy_s(phraseDest, kSpeechPhraseNameSize, entry->phrase, kSpeechPhraseNameSize - 1);
  const uint32_t strategy = entry->nextStrategy;
  const int32_t repetitions = entry->repetitions;
  *isGossip = 0u;
  *nextStrategy = strategy;
  if (repetitions > -1) {
    entry->repetitions = repetitions - 1;
    if (repetitions - 1 < 1) {
      ds::dsListRemoveBlock(bank->list[priority], entry);
    }
  }
}
DETIP_NATIVE(sub_82510840, pinataactorSpeechbankInstGetRandomPhrase);

// meGetRandomEntryOfTypeFromList(list, type): one of the list's entries of a type, picked at random (1 + a random
// fraction of one less than their count, so the last is rarely picked); null when the pick runs past the list, or for
// no list (the original reads an empty list from low guest memory).
speechbankEntry_s* meGetRandomEntryOfTypeFromList(ds::dsList_s* list, int32_t type) {
  if (list == nullptr) {
    return nullptr;
  }
  uint32_t count = 0;
  uint8_t* top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += sizeof(speechbankEntry_s)) {
    if (EntryAt(entry)->type == type) {
      ++count;
    }
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const float span = static_cast<float>(static_cast<int32_t>(count - 1));
  const float random = ml::mlRndInstStepOneToTwo(seed);
  const int32_t pick = ml::fpu::ConvertToInt32TowardZero((random - 1.0f) * span + 1.0f);
  uint8_t* end = list->top;
  int32_t seen = 0;
  for (uint8_t* entry = list->base; entry < end; entry += sizeof(speechbankEntry_s)) {
    if (EntryAt(entry)->type == type) {
      ++seen;
      if (seen == pick) {
        return EntryAt(entry);
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_825109F0, meGetRandomEntryOfTypeFromList);

// pinataactorSpeechbankInst_Serialise(stream, bank): each priority's list of entries, then the gossip flag. Returns 1.
int32_t pinataactorSpeechbankInst_Serialise(serialise::serialiseStream_s* stream, pinataactorSpeechbankInst_s* bank) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinataactorSpeechbankInst_s)));
  for (uint32_t priority = 0; priority < kSpeechPriorities; ++priority) {
    uint8_t* entry = ds::dsListSerialiseInitX(stream, &bank->list[priority], static_cast<int32_t>(sizeof(speechbankEntry_s)), "list[ i ]", 0);
    while (entry != nullptr) {
      speechbankEntry_Serialise(stream, EntryAt(entry));
      entry = ds::dsListSerialiseLoopX(stream, bank->list[priority], entry);
    }
  }
  serialise::RWBool(stream, &bank->randomGossipEnabled, "randomGossipEnabled");
  return 1;
}
DETIP_NATIVE(sub_82510AF8, pinataactorSpeechbankInst_Serialise);

// speechbankEntry_Serialise(stream, entry): the phrase's name (as an asset id structure, cleared when it fails), its
// repetitions, then the next strategy and the type (whose results are not kept). Returns 1.
int32_t speechbankEntry_Serialise(serialise::serialiseStream_s* stream, speechbankEntry_s* entry) {
  constexpr uint32_t kNodeAssetIdText = 1001;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(speechbankEntry_s)));
  bool serialised = false;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, entry->phrase, "phrase", kNodeAssetIdText, 1u) != 0) {
    audio::assetIdText_Serialise(stream, entry->phrase);
    serialised = serialise::serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!serialised) {
    serialise::serialiseStreamRW_Failed(stream, entry->phrase, kSpeechPhraseNameSize);
  }
  serialise::RWInt(stream, &entry->repetitions, "repetitions");
  serialise::RWIntLeaveSuccess(stream, &entry->nextStrategy, "nextStrategy");
  serialise::RWIntLeaveSuccess(stream, &entry->type, "type");
  return 1;
}
DETIP_NATIVE(sub_82510BF8, speechbankEntry_Serialise);

}  // namespace detip::native::pinataactor
