// player_mvp, native: the player's most valuable pinata lists (stage 1 game/player/player_mvp.cpp): one list per
// leaderboard (197 of them: the best ten animals and a flag), and the orderings the leaderboards sort them by.
//
// The source map also puts here the player details net sync (message 87): the details of a session member's player
// packed for another machine, and unpacked there into a player made for it.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/garden/garden.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_save.h"
#include "lib/crt/crt.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr uint32_t kLeaderboardAll = 2;  // the leaderboard every animal also counts on

// The MVP sort orders (supportPinataLeaderboardBoard_s.unknown_04): the lowest first, the highest first, any other
// unsorted.
constexpr uint32_t kSortLowestFirst = 0;
constexpr uint32_t kSortHighestFirst = 1;

// What decides whether an animal counts: the game session's garden mode and the garden that does not count.
constexpr int32_t kGameModeGarden = 2;
constexpr char kExcludedGardenName[] = "aid_script_pinata_game_newfrontend_garden";  // 0x82112088
constexpr uint32_t kNoMachine = 101;  // objIdIsLocal's save for no machine

// A new entry's label kind (its flags byte).
constexpr uint8_t kLabelKindNone = 4;

// The description component the lists are saved into (type 18, version 3).
constexpr uint32_t kSaveComponentType = 18;
constexpr uint32_t kSaveComponentVersion = 3;

// The node types.
constexpr uint32_t kNodeMVPUnit = 0xFFFFB3E0u;       // -19488 as the original passes it
constexpr uint32_t kNodeGlobalId = 6002;
constexpr uint32_t kNodeGameIdComplete = 6001;
constexpr uint32_t kNodeFloatEntry = 0xFFFFB3DEu;    // -19490 as the original passes it
constexpr uint32_t kNodeLabelRawData = 0xFFFFB404u;  // -19452 as the original passes it

// The player details message (87, channel 4) and its pinata permissions pack (the pinata net workspace's +592, its bit
// count at +600).
constexpr uint32_t kMsgDetails = 87;
constexpr uint32_t kMsgDetailsChannel = 4;
constexpr uint32_t kSessionKeyCurrent = 101;
constexpr uint32_t kPackPermissions = 592;

// The header of the player details message (31 bytes, the original's frame): whether the member has a player here
// (a word), then the key, credits, points (0 while not valid), level, time (a float's bits) and the profile's label,
// each word big endian and unaligned as stw leaves it.
struct playerDetailsHeader_s {
  uint8_t hasPlayer[4];
  uint8_t key;
  uint8_t credits[4];
  uint8_t points[4];
  uint8_t level[4];
  uint8_t time[4];
  uint8_t label[sizeof(support::supportPinataLabelRawData_s)];
};
static_assert(sizeof(playerDetailsHeader_s) == 31);

// An entry's ids reset as a new one's are: the global id cleared, no machine.
void ClearIds(playerMVPEntry_s* entry) {
  gl::glMemClear1(entry->globalId, 0, sizeof(entry->globalId));
  entry->gameId.id = 0;
  entry->gameId.key = 0xFF;
  entry->gameId.unknown_03 = 0;
  entry->gameId.save = 0;
}

// An entry reset as a new one is (the clear the original inlines): no name and no ids.
void ClearEntry(playerMVPEntry_s* entry) {
  entry->name[0] = 0;
  ClearIds(entry);
}

// The last entry of a list.
playerMVPEntry_s* LastEntry(const playerMVPList_s* list) {
  return reinterpret_cast<playerMVPEntry_s*>(list->entries.top - list->entries.blockSize);
}

playerMVPEntry_s* FirstEntry(const playerMVPList_s* list) {
  return reinterpret_cast<playerMVPEntry_s*>(list->entries.base.get());
}

// The order of two values, as the sort callbacks give it: 1, -1 or 0 (a NaN orders equal).
template <typename T>
int32_t Order(T a, T b, bool maxBest) {
  if (maxBest ? a < b : a > b) {
    return 1;
  }
  if (maxBest ? a > b : a < b) {
    return -1;
  }
  return 0;
}

const playerMVPEntry_s* EntryOf(const void* entry) {
  return static_cast<const playerMVPEntry_s*>(entry);
}

// The player a session member's details are about: none for a member who is not set or whose user is a guest, else
// this machine's active player.
playerInst_s* DetailsPlayer(uint32_t key) {
  if (live::liveSessionGroupUserIsSet(0u, key) == 0) {
    return nullptr;
  }
  const live::liveSessionUser_s* user = live::liveSessionGroupGetUser(0u, key);
  if (live::liveSessionUserGetGuest(user) != 0) {
    return nullptr;
  }
  return playerInstGetCurrentPlayer();
}

}  // namespace

// playerMVPClear(mvp): every list emptied, its entries cleared first.
void playerMVPClear(playerMVPInst_s* mvp) {
  for (playerMVPList_s& list : mvp->lists) {
    uint8_t* const top = list.entries.top;
    list.requiresLeaderboardUpdate = 0;
    for (uint8_t* block = list.entries.base; block < top; block += sizeof(playerMVPEntry_s)) {
      ClearEntry(reinterpret_cast<playerMVPEntry_s*>(block));
    }
    list.entries.listSize = 0;
    list.entries.top = list.entries.base.get();
  }
}
DETIP_NATIVE(sub_8252F060, playerMVPClear);

// playerMVPAnimalValueChanged(mvp, animal): the animal's value worked out and passed to its leaderboard's list and to
// the list of all animals; nothing on a client machine.
void playerMVPAnimalValueChanged(playerMVPInst_s* mvp, avatar::avatarInst_s* animal) {
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  const int32_t value = support::supportPinataMsg_Send_CalculateValue(animal, 0u, 0u);
  const uint32_t leaderboard = support::supportPinataLeaderboardsGetLeaderboardFromAnimal(animal->_pinata.tag);
  if (static_cast<int32_t>(leaderboard) == static_cast<int32_t>(kLeaderboards)) {
    return;
  }
  mePlayerMVPValueChanged(mvp, leaderboard, value, animal);
  mePlayerMVPValueChanged(mvp, kLeaderboardAll, value, animal);
}
DETIP_NATIVE(sub_8252F320, playerMVPAnimalValueChanged);

// meCompareMVPListEntriesMaxBest(a, b): the higher score first.
int32_t meCompareMVPListEntriesMaxBest(const void* a, const void* b) {
  return Order(EntryOf(a)->data.intValue, EntryOf(b)->data.intValue, true);
}
DETIP_NATIVE(sub_8252F398, meCompareMVPListEntriesMaxBest);

// meCompareMVPListEntriesMinBest(a, b): the lower score first.
int32_t meCompareMVPListEntriesMinBest(const void* a, const void* b) {
  return Order(EntryOf(a)->data.intValue, EntryOf(b)->data.intValue, false);
}
DETIP_NATIVE(sub_8252F3C0, meCompareMVPListEntriesMinBest);

// meCompareMVPListEntriesMaxBestFloat(a, b) (name proposed): the higher float score first.
int32_t meCompareMVPListEntriesMaxBestFloat(const void* a, const void* b) {
  return Order(EntryOf(a)->data.floatTime, EntryOf(b)->data.floatTime, true);
}
DETIP_NATIVE(sub_8252F3E8, meCompareMVPListEntriesMaxBestFloat);

// meCompareMVPListEntriesMinBestFloat(a, b) (name proposed): the lower float score first.
int32_t meCompareMVPListEntriesMinBestFloat(const void* a, const void* b) {
  return Order(EntryOf(a)->data.floatTime, EntryOf(b)->data.floatTime, false);
}
DETIP_NATIVE(sub_8252F418, meCompareMVPListEntriesMinBestFloat);

// playerMVPGetAnimalEntry(mvp, animal) (name proposed): the animal's entry in its leaderboard's list, null for none.
// The original tests the list's address for 0, which only a null mvp at leaderboard 0 gives; natively a null mvp
// answers null.
playerMVPEntry_s* playerMVPGetAnimalEntry(playerMVPInst_s* mvp, const avatar::avatarInst_s* animal) {
  if (animal == nullptr) {
    return nullptr;
  }
  const uint32_t leaderboard = support::supportPinataLeaderboardsGetLeaderboardFromAnimal(animal->_pinata.tag);
  if (static_cast<int32_t>(leaderboard) == static_cast<int32_t>(kLeaderboards)) {
    return nullptr;
  }
  if (mvp == nullptr) {
    return nullptr;
  }
  return mePlayerMVPGetAnimalEntry(&mvp->lists[leaderboard], animal);
}
DETIP_NATIVE(sub_8252F448, playerMVPGetAnimalEntry);

// mePlayerMVPGetAnimalEntry(list, animal): the list's entry with the animal's global id, null for none.
playerMVPEntry_s* mePlayerMVPGetAnimalEntry(playerMVPList_s* list, const avatar::avatarInst_s* animal) {
  if (animal == nullptr) {
    return nullptr;
  }
  const uint8_t* id = pinatajuice::JuiceOf(animal)->globalId;
  uint8_t* const top = list->entries.top;
  for (uint8_t* block = list->entries.base; block < top; block += sizeof(playerMVPEntry_s)) {
    playerMVPEntry_s* entry = reinterpret_cast<playerMVPEntry_s*>(block);
    if (game::gameGlobalIdAreEqual(id, entry->globalId) != 0) {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8252F4B0, mePlayerMVPGetAnimalEntry);

// playerMVPKill(mvp): every list's entries cleared and its allocation freed (unless the spare list cache keeps it),
// then the lists themselves. The original also skips a base of -1, which a native pointer never holds.
void playerMVPKill(Ptr<playerMVPInst_s>* mvp) {
  for (playerMVPList_s& list : (*mvp)->lists) {
    uint8_t* const top = list.entries.top;
    for (uint8_t* block = list.entries.base; block < top; block += sizeof(playerMVPEntry_s)) {
      ClearEntry(reinterpret_cast<playerMVPEntry_s*>(block));
    }
    uint8_t* const base = list.entries.base;
    if (base != nullptr && ds::meKeepSpareList(&list.entries) == 0) {
      gl::glMemFree(list.entries.base);
    }
    list.entries.base = nullptr;
    list.entries.top = nullptr;
    list.entries.max = nullptr;
    list.entries.listSize = 0;
    list.entries.blockSize = 0;
    list.entries.allocSize = 0;
  }
  gl::glMemFree(mvp->get());
  *mvp = nullptr;
}
DETIP_NATIVE(sub_8252EF88, playerMVPKill);

// playerMVPSave(mvp, desc): every list copied into the saved form (its flag, then its entries, the rest cleared), and
// that copied into a new component of the description. The original builds the saved form in its frame.
void playerMVPSave(const playerMVPInst_s* mvp, desc::descList_s* desc) {
  playerMVPSavedList_s* saved = NewArray<playerMVPSavedList_s>(kLeaderboards);
  gl::glMemClear1(saved, 0, sizeof(playerMVPSavedList_s) * kLeaderboards);
  playerMVPSavedList_s* slot = saved;
  for (const playerMVPList_s& list : mvp->lists) {
    const uint8_t* entry = list.entries.base;
    const uint8_t* const top = list.entries.top;
    slot->requiresLeaderboardUpdate = list.requiresLeaderboardUpdate;
    for (playerMVPEntry_s* copy = slot->entries; entry < top; entry += sizeof(playerMVPEntry_s), ++copy) {
      if (static_cast<const void*>(copy) != static_cast<const void*>(entry)) {
        std::memcpy(copy, entry, sizeof(playerMVPEntry_s));
      }
    }
    ++slot;
  }
  uint8_t* component = desc::descComAdd(desc, kSaveComponentType, kSaveComponentVersion);
  if (component != nullptr) {
    std::memcpy(component + desc::kDescComData, saved, sizeof(playerMVPSavedList_s) * kLeaderboards);
  }
  DeleteArray(saved);
}
DETIP_NATIVE(sub_8252F0F0, playerMVPSave);

// playerMVPAddSavedEntry(mvp, saved): the lists rebuilt from their saved form: each list's flag, then every saved entry
// whose id is not empty appended (dsList2Insert inlined), then the list sorted.
void playerMVPAddSavedEntry(playerMVPInst_s* mvp, const playerMVPSavedList_s* saved) {
  uint8_t emptyId[16];
  gl::glMemClear1(emptyId, 0, sizeof(emptyId));
  for (uint32_t leaderboard = 0; leaderboard < kLeaderboards; ++leaderboard, ++saved) {
    playerMVPList_s& list = mvp->lists[leaderboard];
    list.requiresLeaderboardUpdate = saved->requiresLeaderboardUpdate;
    for (const playerMVPEntry_s& entry : saved->entries) {
      if (game::gameGlobalIdAreEqual(emptyId, entry.globalId) != 0) {
        continue;
      }
      ds::dsList2_s& entries = list.entries;
      if (entries.top.get() == entries.max.get()) {
        uint8_t* const base = entries.base;
        const uint32_t used = static_cast<uint32_t>(entries.top - base);
        const uint32_t size = static_cast<uint32_t>(entries.allocSize * entries.blockSize) + used;
        uint8_t* grown = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
        entries.base = grown;
        entries.top = grown + used;
        entries.max = grown + size;
      }
      uint8_t* const block = entries.top;
      entries.listSize = static_cast<uint16_t>(entries.listSize + 1);
      entries.top = block + entries.blockSize;
      if (static_cast<const void*>(block) != static_cast<const void*>(&entry)) {
        std::memcpy(block, &entry, sizeof(playerMVPEntry_s));
      }
    }
    mePlayerMVPSortList(&list, leaderboard);
  }
}
DETIP_NATIVE(sub_8252F1F0, playerMVPAddSavedEntry);

// mePlayerMVPValueChanged(mvp, leaderboard, value, animal): an animal's new score offered to a leaderboard's list. It
// gets in when the list has room or the score beats the list's last; an animal already listed keeps its entry, else a
// full list drops its last. The entry is then set (and the list sorted) by mePlayerMVPEntrySet.
void mePlayerMVPValueChanged(playerMVPInst_s* mvp, uint32_t leaderboard, int32_t value, avatar::avatarInst_s* animal) {
  if (mePlayerMVPCanCountAnimal(animal) == 0) {
    return;
  }
  playerMVPList_s* list = &mvp->lists[leaderboard];
  if (!(value > 0)) {
    return;
  }
  const uint32_t count = list->entries.listSize;
  playerMVPEntry_s* entry = nullptr;
  if (count == 0) {
    list->requiresLeaderboardUpdate = 1;
  } else {
    playerMVPEntry_s* last = LastEntry(list);
    const bool getsIn = last->data.intValue < value || count < kMVPListLength;
    const bool counted = list->requiresLeaderboardUpdate != 0 || FirstEntry(list)->data.intValue < value;
    list->requiresLeaderboardUpdate = counted ? 1u : 0u;
    if (!getsIn) {
      return;
    }
    entry = mePlayerMVPGetAnimalEntry(list, animal);
    if (entry == nullptr && count == kMVPListLength) {
      list->entries.top = reinterpret_cast<uint8_t*>(last);
      list->entries.listSize = static_cast<uint16_t>(count - 1);
    }
  }
  if (entry == nullptr) {
    // The guest takes the block with dsList2Insert, as the heap left it, and mePlayerMVPEntrySet never sets the time
    // score, the name past its end, the id's last byte or the padding, so the profile save kept heap leftovers there
    // and two saves of the same game differed. Natively the block starts clear; nothing reads those bytes.
    entry = static_cast<playerMVPEntry_s*>(ds::dsList2InsertAndClear(&list->entries));
  }
  mePlayerMVPEntrySet(entry, leaderboard, animal, value, list);
}
DETIP_NATIVE(sub_8252F710, mePlayerMVPValueChanged);

// playerMVPFloatValueChanged(mvp, leaderboard, extra, value) (name proposed): a float score offered to a leaderboard's
// list, the lowest first: it gets in when the list has room or the score is below the list's last (a full list drops its
// last), as a new entry with the score and extra as its tag, and the list is sorted. The original takes the score in
// f1 and compares it in double; a float's comparisons are the same.
void playerMVPFloatValueChanged(playerMVPInst_s* mvp, uint32_t leaderboard, uint32_t extra, float value) {
  playerMVPList_s* list = &mvp->lists[leaderboard];
  const uint32_t count = list->entries.listSize;
  if (count == 0) {
    list->requiresLeaderboardUpdate = 1;
  } else {
    playerMVPEntry_s* last = LastEntry(list);
    const bool getsIn = last->data.floatTime > value || count < kMVPListLength;
    const bool counted = list->requiresLeaderboardUpdate != 0 || FirstEntry(list)->data.floatTime > value;
    list->requiresLeaderboardUpdate = counted ? 1u : 0u;
    if (!getsIn) {
      return;
    }
    if (count == kMVPListLength) {
      list->entries.top = reinterpret_cast<uint8_t*>(last);
      list->entries.listSize = static_cast<uint16_t>(count - 1);
    }
  }
  // Cleared natively, where the guest leaves the block as the heap did (the int score, the name past its first
  // character and the padding went into the profile save as leftovers; see mePlayerMVPValueChanged).
  playerMVPEntry_s* entry = static_cast<playerMVPEntry_s*>(ds::dsList2InsertAndClear(&list->entries));
  entry->data.floatTime = value;
  entry->tag = static_cast<int32_t>(extra);
  ClearIds(entry);
  entry->name[0] = 0;
  gl::glMemClear1(&entry->label, 0, sizeof(entry->label));
  entry->label.flags = kLabelKindNone;
  mePlayerMVPSortList(list, leaderboard);
}
DETIP_NATIVE(sub_8252F818, playerMVPFloatValueChanged);

// mePlayerMVPSortList(list, leaderboard): the list sorted by its leaderboard's order (the int or the float score, the
// highest or the lowest first) when it holds any entry.
void mePlayerMVPSortList(playerMVPList_s* list, uint32_t leaderboard) {
  const support::supportPinataLeaderboardBoard_s& board = support::supportPinataLeaderboardsGetBoards()[leaderboard];
  const uint32_t order = board.unknown_04;
  if (order != kSortLowestFirst && order != kSortHighestFirst) {
    return;
  }
  uint8_t* const first = list->entries.base;
  const bool byInt = board.isInt != 0;
  if (!(list->entries.top.get() > first)) {
    return;
  }
  crt::CompareFunc compare = nullptr;
  if (order == kSortHighestFirst) {
    compare = byInt ? meCompareMVPListEntriesMaxBest : meCompareMVPListEntriesMaxBestFloat;
  } else {
    compare = byInt ? meCompareMVPListEntriesMinBest : meCompareMVPListEntriesMinBestFloat;
  }
  crt::qsort(first, list->entries.listSize, list->entries.blockSize, compare);
}
DETIP_NATIVE(sub_8252F938, mePlayerMVPSortList);

// mePlayerMVPCanCountAnimal(animal) (name proposed): whether an animal (null for the top most garden) counts toward the
// lists: never in the just for fun mode with a tutorial player, only while the garden is played, not in the excluded
// garden, and for an animal, not the object a load just read and not one another machine owns.
int32_t mePlayerMVPCanCountAnimal(const avatar::avatarInst_s* animal) {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  if (workspace->justForFunFlag != 0 && workspace->tutorialPlayer) {
    return 0;
  }
  if (game::gameSessionGetMode() != kGameModeGarden) {
    return 0;
  }
  const app::appScene_s* scene = animal == nullptr ? garden::gardenMainGetTopMostGardenScene() : animal->scene.get();
  if (scene == nullptr) {
    return 0;
  }
  if (gl::glStringCompare(scene->sceneName, kExcludedGardenName) == 0) {
    return 0;
  }
  if (animal == nullptr) {
    return 1;
  }
  if (serialise::serialiseManagerGetLoadedObject() == &animal->objectInstance) {
    return 0;
  }
  const obj::gameIdComplete_s& id = animal->objectInstance._id.complete;
  const int8_t slot = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  return slot == -1 ? 1 : 0;
}
DETIP_NATIVE(sub_8252FA08, mePlayerMVPCanCountAnimal);

// playerMVPFloatEntry_Serialise(stream, entry) (name proposed): a float score and an int. Returns 1.
int32_t playerMVPFloatEntry_Serialise(serialiseStream_s* stream, playerMVPFloatEntry_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerMVPFloatEntry_s));
  serialise::RWFloat(stream, &entry->floatTime, "floatTime");
  serialise::RWInt(stream, &entry->intValue, "intValue");
  return 1;
}
DETIP_NATIVE(sub_8252FAD8, playerMVPFloatEntry_Serialise);

// playerMVPUnit_Serialise(stream, list): one list's entries through the dsList2 serialise loop, then its flag. Returns
// 1.
int32_t playerMVPUnit_Serialise(serialiseStream_s* stream, playerMVPList_s* list) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerMVPList_s));
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, &list->entries, sizeof(playerMVPEntry_s), "entries"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, &list->entries, entry)) {
    playerMVPEntry_Serialise(stream, reinterpret_cast<playerMVPEntry_s*>(entry));
  }
  serialise::RWBool(stream, &list->requiresLeaderboardUpdate, "requiresLeaderboardUpdate");
  return 1;
}
DETIP_NATIVE(sub_8252FE20, playerMVPUnit_Serialise);

// playerMVPInst_Serialise(stream, mvp): the 197 lists, each a member structure, in a serialising loop. Returns 1.
int32_t playerMVPInst_Serialise(serialiseStream_s* stream, playerMVPInst_s* mvp) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerMVPInst_s));
  stream->isSerialisingLoop = 1;
  for (playerMVPList_s& list : mvp->lists) {
    serialise::RWStructure(stream, &list, "units", kNodeMVPUnit, 1u, playerMVPUnit_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_8252FF08, playerMVPInst_Serialise);

// mePlayerMVPEntrySet(entry, leaderboard, animal, value, list): the entry filled for an animal (or, for none, cleared as
// an entry of the whole garden, tag 1) with its score, then the list sorted.
void mePlayerMVPEntrySet(playerMVPEntry_s* entry, uint32_t leaderboard, avatar::avatarInst_s* animal, int32_t value, playerMVPList_s* list) {
  entry->data.intValue = value;
  if (animal == nullptr) {
    entry->tag = 1;
    ClearIds(entry);
    entry->name[0] = 0;
    gl::glMemClear1(&entry->label, 0, sizeof(entry->label));
    entry->label.flags = kLabelKindNone;
    mePlayerMVPSortList(list, leaderboard);
    return;
  }
  entry->tag = animal->_pinata.tag;
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(animal);
  if (static_cast<const void*>(entry->globalId) != static_cast<const void*>(juice->globalId)) {
    std::memcpy(entry->globalId, juice->globalId, sizeof(entry->globalId));
  }
  // The original then copies the game id onto itself, which does nothing.
  obj::objIdCopyComplete(&animal->objectInstance, &entry->gameId);
  entry->gameId.key = static_cast<uint8_t>(obj::objIdIsLocal(entry->gameId.key, kNoMachine));
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(juice);
  if (name == nullptr) {
    name = pinataobj::pinataobjGetLocName(animal->_pinata.tag);
  }
  libcmt::wcsncpy_s(entry->name, kMVPNameCharacters, name, kMVPNameCharacters - 1);
  support::supportPinataLabelRawData_s* label = &entry->label;
  const support::supportPinataLabelRawData_s* source = nullptr;
  if (juice != nullptr) {
    source = juice->originalOwnersLabelData;
    if (source == nullptr && juice->labelIsPlayerLabel != 0) {
      source = &support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu)->rawData;
    }
  }
  if (source != nullptr) {
    support::supportPinataLabelSet(label, source);
  } else {
    gl::glMemClear1(label, 0, sizeof(*label));
    label->flags = kLabelKindNone;
  }
  if (support::supportPinataLabelRawDataIsValid(label) == 0) {
    gl::glMemClear1(label, 0, sizeof(*label));
    label->flags = kLabelKindNone;
  }
  mePlayerMVPSortList(list, leaderboard);
}
DETIP_NATIVE(sub_8252F520, mePlayerMVPEntrySet);

// playerMVPEntry_Serialise(stream, entry): an entry's ids, float score, name block (saved big endian, as the guest's
// wide characters were), tag (its result dropped) and label. Returns 1.
int32_t playerMVPEntry_Serialise(serialiseStream_s* stream, playerMVPEntry_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerMVPEntry_s));
  SerialiseMember(stream, entry->globalId, "globalId", kNodeGlobalId, sizeof(entry->globalId), [&] { game::gameGlobalId_Serialise(stream, entry->globalId); });
  SerialiseMember(stream, &entry->gameId, "gameId", kNodeGameIdComplete, sizeof(entry->gameId), [&] { game::gameIdComplete_Serialise(stream, &entry->gameId); });
  serialise::RWStructure(stream, &entry->data, "data", kNodeFloatEntry, 1u, playerMVPFloatEntry_Serialise);
  serialise::RWBlockArray(stream, entry->name, kMVPNameCharacters, "name");
  serialise::RWTagLeaveSuccess(stream, &entry->tag, "tag");
  serialise::RWStructure(stream, &entry->label, "label", kNodeLabelRawData, 1u, support::supportPinataLabelRawData_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8252FBC8, playerMVPEntry_Serialise);

// playerNetSyncSendDetails(key, address) (name proposed): message 87 to the machine at address: whether the member of
// the key has a player here and, when it does, its credits (999999999 for the tutorial player in the just for fun
// mode), points, level (9999 for that tutorial player), time and label, its permissions, flag and the stats that are
// sent to other machines.
void playerNetSyncSendDetails(uint32_t key, void* address) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint8_t* const bytes = static_cast<uint8_t*>(buffer);
  playerInst_s* player = DetailsPlayer(key);
  playerDetailsHeader_s header{};
  header.key = static_cast<uint8_t>(key);
  StoreWordBigEndian(header.hasPlayer, player != nullptr ? 1u : 0u);
  uint32_t sentBits = 0;
  if (player != nullptr) {
    const bool justForFun = IsJustForFunPlayer(player);
    StoreWordBigEndian(header.credits, justForFun ? kJustForFunCredits : player->credits);
    StoreWordBigEndian(header.points, player->pointsValid != 0 ? player->points : 0u);
    StoreWordBigEndian(header.level, justForFun ? kJustForFunLevel : player->level);
    StoreWordBigEndian(header.time, std::bit_cast<uint32_t>(player->time.playedPinataSecs));
    std::memcpy(header.label, &player->profile->label, sizeof(header.label));
    uint32_t bits = player->permissions;
    net::netPackInstCompressTo(net::netPackPinataGetLivePack(kPackPermissions), buffer, &bits, 0u, 0u);
    const uint32_t permissionBits = net::netPackInstGetBits(net::netPackPinataGetLivePack(kPackPermissions));
    bits = net::netPackPinataCompressBoolTo(bytes, player->syncedFlag, permissionBits) + permissionBits;
    const uint8_t* sendsNet = pinatascript::pinatascriptPlayerStatGetSendsNet();
    for (uint32_t stat = 0; stat < pinatascript::kPinataScriptPlayerStats; ++stat) {
      if (sendsNet[stat] != 0) {
        playerNetSyncCompressStat(player, stat, bytes, &bits);
      }
    }
    sentBits = bits;
  }
  live::liveMsgsOutboxSendEx(0u, kSessionKeyCurrent, 1u, kMsgDetails, kMsgDetailsChannel, &header, buffer, sentBits, address, 0u, 1u, 0u, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8252FFD8, playerNetSyncSendDetails);

// playerNetSyncHandleDetails(msg, msgOffset, keyOut) (name proposed): message 87 received: the key given back through
// keyOut; a key with a player and no player here yet gets one (in the first free player slot), with the message's
// points, level, label, credits (credited, or debited for a negative amount), permissions, flag and stats. Returns
// whether the sender has a player.
uint32_t playerNetSyncHandleDetails(live::liveMsg_s* msg, uint32_t msgOffset, uint8_t* keyOut) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  const uint8_t* const bytes = static_cast<const uint8_t*>(buffer);
  playerDetailsHeader_s header{};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, reinterpret_cast<uint8_t*>(&header), buffer, 0u, msgOffset);
  const uint8_t key = header.key;
  if (keyOut != nullptr) {
    *keyOut = key;
  }
  if (LoadWordBigEndian(header.hasPlayer) != 0 && playerInstGetFromKey(key) == nullptr) {
    playerInst_s* made = playerInstAlloc(key, 0u);
    for (Ptr<playerInst_s>& slot : playerGetWorkspace()->players) {
      if (!slot) {
        slot = made;
        break;
      }
    }
    playerMainReassessHighScores();
    playerInst_s* player = playerInstGetFromKey(header.key);
    profileInst_s* profile = player->profile;
    if (player->pointsValid != 0) {
      meSetPlayerPoints(player, LoadWordBigEndian(header.points), 1u);
    } else {
      player->pendingPoints = LoadWordBigEndian(header.points);
    }
    playerLevelSet(player, static_cast<int32_t>(LoadWordBigEndian(header.level)));
    support::supportPinataLabelSet(&profile->label, reinterpret_cast<const support::supportPinataLabelRawData_s*>(header.label));
    const int32_t credits = static_cast<int32_t>(LoadWordBigEndian(header.credits));
    if (credits < 0) {
      playerCreditsDebit(player, 0u - static_cast<uint32_t>(credits));
    } else {
      playerCreditsCredit(player, static_cast<uint32_t>(credits));
    }
    uint32_t bits = 0;
    net::netPackInstCompressFrom(net::netPackPinataGetLivePack(kPackPermissions), buffer, &bits, 0u, 0u);
    const uint32_t permissionBits = net::netPackInstGetBits(net::netPackPinataGetLivePack(kPackPermissions));
    playerInstSetPermissions(player, bits);
    bits = net::netPackPinataCompressBoolFrom(bytes, &player->syncedFlag, permissionBits) + permissionBits;
    const uint8_t* sendsNet = pinatascript::pinatascriptPlayerStatGetSendsNet();
    for (uint32_t stat = 0; stat < pinatascript::kPinataScriptPlayerStats; ++stat) {
      if (sendsNet[stat] != 0) {
        playerNetSyncDecompressStat(player, static_cast<int32_t>(stat), bytes, &bits);
      }
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return LoadWordBigEndian(header.hasPlayer);
}
DETIP_NATIVE(sub_82530260, playerNetSyncHandleDetails);

}  // namespace detip::native::player
