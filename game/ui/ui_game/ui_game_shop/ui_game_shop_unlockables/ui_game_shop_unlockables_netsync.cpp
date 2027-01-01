// ui_game_shop_unlockables_netsync, native: the shop unlocks between boxes (stage 1
// game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_netsync.cpp, docs/re/shop.md): the host
// sends each item it unlocks (message 326) and a joining player's whole list (message 93); a client unlocks what the
// host has into the host's manager. Also the search of the loaded shopUnlockables tables for a tag's row, the report of
// a trigger value to the manager's trigger lists, and the save writer that puts the unlocked items and waiting rows into
// a profile.

#include <cstdint>
#include <cstdlib>

#include "core/native.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_support.h"
#include "game/ui/ui_game/ui_game_shop_pending.h"

namespace detip::native::ui {

using namespace unlockables;

namespace {

using platform::online::netPackInst_s;
using RowPtr = Ptr<uiGameShopUnlockablesRow_s>;

// The pinata pack workspace's packs the messages use (byte offsets into it): a tag, and the count of tags at the
// message's start.
constexpr uint32_t kTagPack = 272;
constexpr uint32_t kCountPack = 432;

constexpr uint32_t kMsgUnlockSingleItem = 326;
constexpr uint32_t kMsgUnlockedItems = 93;
constexpr uint32_t kChannel = 6;

// The outbox send of a message to one box (liveMsgsOutboxSendEx's fixed arguments as the pinata messages pass them).
constexpr uint32_t kSendKey = 101;

// playerInst_s.flags: the player's unlocks arrived.
constexpr uint32_t kPlayerFlagHasUnlocks = 2;

// Tags a player's list never sends: three ranges of tags every profile unlocks by itself.
constexpr int32_t kUnsentRanges[][2] = {{929, 948}, {951, 970}, {1111, 1176}};

// The save: a waiting row is description component 9 (version 20), its 40 bytes 68 bytes into the component.
constexpr uint32_t kDescComShopRow = 9;
constexpr uint32_t kDescComShopRowVersion = 20;
constexpr uint32_t kDescComData = 68;

bool IsSent(int32_t tag) {
  for (const auto& range : kUnsentRanges) {
    if (!(tag < range[0]) && !(tag > range[1])) {
      return false;
    }
  }
  return true;
}

netPackInst_s* PinataPack(uint32_t offset) {
  return platform::online::netPackPinataGetPack(offset);
}

// A received live message unpacked into a data buffer.
uint8_t* UnpackLiveMsg(const platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* const buffer = live::GetDataBuffer(0u);
  platform::online::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  return buffer;
}

// The sort key of a tag's row, for an unlock from the host's table.
//
// Retail quirk: a tag without a row reads its sort key from guest address 40; natively it is 0 then.
uint32_t RowSortKey(const uiGameShopUnlockablesRow_s* row) {
  return row != nullptr ? row->record.sortKey : 0u;
}

// The tag unlocked into the host's manager from its table row, unless it is there already.
//
// Retail quirk: a missing host manager is read at low guest addresses; natively nothing is unlocked then.
void UnlockFromHostTable(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag) {
  if (manager == nullptr) {
    return;
  }
  if (uiGameShopUnlockablesManagerInstIsTagUnlocked(manager, tag) != 0) {
    return;
  }
  const uiGameShopUnlockablesRow_s* const row = meTryToUnlockForHost(manager, tag);
  _uiGameShopUnlockablesManagerUnlockItem(manager, tag, 0u, RowSortKey(row), 1u);
}

// The index of the lowest set bit of `bits`, 0 for none.
uint32_t LowestSetBit(uint32_t bits) {
  uint32_t index = 0;
  if (bits == 0) {
    return 0;
  }
  while ((bits & 1u) == 0) {
    ++index;
    bits >>= 1;
    if (!(index < 32)) {
      return 0;
    }
  }
  return index;
}

// An unlocked entry as the save keeps it: its fields, then no waiting bits.
uiGameShopUnlockableSaved_s SavedOfEntry(const uiGameShopUnlockedEntry_s* entry) {
  uiGameShopUnlockableSaved_s saved{};
  saved.tag = entry->tag;
  saved.tagClass = entry->tagClass;
  saved.kind = entry->kind;
  saved.newCount = entry->newCount;
  saved.sortKey = entry->sortKey;
  saved.unlocksMore = entry->unlocksMore;
  saved.buyable = entry->buyable;
  saved.index = entry->index;
  saved.source = 0;
  saved.triggers = 0;
  return saved;
}

}  // namespace

// uiGameShopUnlockablesManagerInstSave(manager, a, desc): the profile save of a manager: every unlocked entry (with a
// 0 word after its 36 bytes), then every row still waiting on a trigger, under the trigger list of its lowest waiting
// bit, as a component of the tag, its class and its waiting bits. (The second argument is not read.)
//
// Retail quirks: an entry's source word is saved as it is in memory (always 0, as every entry is made); a waiting row's
// words at +8 and +16 to +32 are never written, so the original saves what its stack frame held there; natively they
// are 0.
void uiGameShopUnlockablesManagerInstSave(uiGameShopUnlockablesManagerInst_s* manager, [[maybe_unused]] uint32_t a, desc::descList_s* desc) {
  const uint32_t count = manager->unlocked.listSize;
  for (uint32_t index = 0; index < count; ++index) {
    const uiGameShopUnlockableSaved_s saved = SavedOfEntry(EntryAt(&manager->unlocked, index));
    desc::descAddShopUnlockable(&saved, 0u, desc);
  }
  uiGameShopUnlockableSaved_s rowRecord{};
  for (uint32_t list = 0; list < kTriggerLists; ++list) {
    const uiGameShopUnlockablesTriggerList_s* const triggers = TriggerListOf(manager, list);
    const RowPtr* const top = TriggerElementsEnd(triggers);
    for (const RowPtr* node = TriggerElements(triggers); node < top; ++node) {
      const uiGameShopUnlockablesRow_s* const row = *node;
      if (static_cast<int32_t>(LowestSetBit(row->waiting)) != static_cast<int32_t>(triggers->bit)) {
        continue;
      }
      const int32_t tag = row->record.tag;
      rowRecord.tag = tag;
      rowRecord.tagClass = static_cast<uint32_t>(support::supportPinataTagClassify(tag));
      rowRecord.newCount = 0;
      rowRecord.triggers = (*node)->waiting;
      uint8_t* const com = desc::descComAdd(desc, kDescComShopRow, kDescComShopRowVersion);
      if (com != nullptr) {
        *reinterpret_cast<uiGameShopUnlockableSaved_s*>(com + kDescComData) = rowRecord;
      }
    }
  }
}
DETIP_NATIVE(sub_825B1F88, uiGameShopUnlockablesManagerInstSave);

// meTryToUnlockForHost(manager, tag): the row of a tag in the manager's loaded tables, the first table first; null for
// none (and always for tag 2260).
uiGameShopUnlockablesRow_s* meTryToUnlockForHost(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag) {
  for (const ds::dsLinkedListNode_s* link = manager->tables.nextPtr; link != nullptr; link = link->nextPtr) {
    const uiGameShopUnlockablesTableInst_s* const table = reinterpret_cast<const uiGameShopUnlockablesTableNode_s*>(link)->table;
    const uint32_t count = table->count;
    uiGameShopUnlockablesRow_s* const rows = table->rows;
    for (uint32_t index = 0; index < count; ++index) {
      uiGameShopUnlockablesRow_s* const row = &rows[index];
      if (tag == row->record.tag && tag != kShopTagNone) {
        return row;
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_825B1F08, meTryToUnlockForHost);

// meCompressUnlockedItem(buffer, bit, tag): a tag packed into a message at *bit, which moves on past it.
void meCompressUnlockedItem(uint8_t* buffer, uint32_t* bit, int32_t tag) {
  const int32_t value = tag;
  netPackInst_s* const pack = PinataPack(kTagPack);
  platform::online::netPackInstCompressTo(pack, buffer, &value, 0u, *bit);
  *bit += platform::online::netPackInstGetFirstEntryBits(pack);
}
DETIP_NATIVE(sub_825B2D90, meCompressUnlockedItem);

// uiGameShopUnlockablesNetSyncSendUnlockSingleItem(tag): the host tells every connected box about a tag it unlocked.
void uiGameShopUnlockablesNetSyncSendUnlockSingleItem(int32_t tag) {
  uint32_t bits = 0;
  uint8_t* const buffer = live::GetDataBuffer(1u);
  meCompressUnlockedItem(buffer, &bits, tag);
  live::SendToSessionMembers(kMsgUnlockSingleItem, buffer, bits);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825B2798, uiGameShopUnlockablesNetSyncSendUnlockSingleItem);

// uiGameShopUnlockablesNetSyncHandleUnlockSingleItem(msg, msgOffset): a tag the host unlocked, unlocked into the host's
// manager here from its table row.
void uiGameShopUnlockablesNetSyncHandleUnlockSingleItem(const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  int32_t value = kShopTagNone;
  uint8_t* const buffer = UnpackLiveMsg(msg, msgOffset);
  platform::online::netPackInstCompressFrom(PinataPack(kTagPack), buffer, &value, 0u, 0u);
  live::ReleaseDataBuffer(buffer);
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return;
  }
  UnlockFromHostTable(ManagerOfPlayer(host), value);
}
DETIP_NATIVE(sub_825B28E0, uiGameShopUnlockablesNetSyncHandleUnlockSingleItem);

// uiGameShopUnlockablesNetSyncSendUnlockedItems(player, address): a player's unlocked tags sent to one box: the count
// first (filled in last), the player's session key, then each tag but the ones every profile unlocks.
//
// Retail quirk: a player without unlockables walks the list at guest address 8; natively it sends no tags then.
void uiGameShopUnlockablesNetSyncSendUnlockedItems(player::playerInst_s* player, const platform::online::liveMsgAddress_s* address) {
  const uiGameShopUnlockablesManagerInst_s* const manager = ManagerOfPlayer(player);
  uint8_t* const buffer = live::GetDataBuffer(1u);
  uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(player->key)));
  netPackInst_s* const countPack = PinataPack(kCountPack);
  netPackInst_s* const keyPack = platform::online::netPackGetCursorMemberPack();
  uint32_t bit = platform::online::netPackInstGetSizeInBits(countPack);
  platform::online::netPackInstCompressTo(keyPack, buffer, &value, 0u, bit);
  const uint32_t keyBits = platform::online::netPackInstGetFirstEntryBits(keyPack);
  bit += keyBits;
  uint32_t count = 0;
  if (manager != nullptr) {
    netPackInst_s* const tagPack = PinataPack(kTagPack);
    const uint8_t* const top = manager->unlocked.top;
    for (const uint8_t* block = manager->unlocked.base; block < top; block += sizeof(uiGameShopUnlockedEntry_s)) {
      const int32_t tag = reinterpret_cast<const uiGameShopUnlockedEntry_s*>(block)->tag;
      if (!IsSent(tag)) {
        continue;
      }
      value = static_cast<uint32_t>(tag);
      platform::online::netPackInstCompressTo(tagPack, buffer, &value, 0u, bit);
      ++count;
      bit += platform::online::netPackInstGetFirstEntryBits(tagPack);
    }
  }
  value = count;
  platform::online::netPackInstCompressTo(countPack, buffer, &value, 0u, 0u);
  platform::online::liveMsgsOutboxSendEx(0u, kSendKey, 1u, kMsgUnlockedItems, kChannel, nullptr, buffer, bit, address, 0u, 1u, 0u, 0u);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825B29E0, uiGameShopUnlockablesNetSyncSendUnlockedItems);

// uiGameShopUnlockablesNetSyncHandleUnlockedItems(msg, msgOffset): a player's unlocked tags arrived: the player marked
// as having them, each tag unlocked into the host's manager from its table row, then every tag of the garden player's
// own list too.
//
// Retail quirks: no host or garden player reads guest address 7792, and a sender key with no player writes its flags
// at guest address 7820; natively a missing manager is passed over and a missing sender is not marked.
void uiGameShopUnlockablesNetSyncHandleUnlockedItems(const platform::online::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t key = 0;
  uint32_t value = 0;
  uiGameShopUnlockablesManagerInst_s* const hostManager = ManagerOfPlayer(player::playerMainGetHost());
  const uiGameShopUnlockablesManagerInst_s* const gardenManager = ManagerOfPlayer(player::playerInstGetCurrentPlayer());
  uint8_t* const buffer = UnpackLiveMsg(msg, msgOffset);
  netPackInst_s* const countPack = PinataPack(kCountPack);
  platform::online::netPackInstCompressFrom(countPack, buffer, &value, 0u, 0u);
  uint32_t bit = platform::online::netPackInstGetSizeInBits(countPack);
  bit += net::netPackCommonCompressSessionKeyFrom(buffer, &key, bit);
  player::playerInst_s* const sender = player::playerInstGetFromKey(key);
  if (sender != nullptr) {
    sender->flags |= kPlayerFlagHasUnlocks;
  }
  netPackInst_s* const tagPack = PinataPack(kTagPack);
  for (uint32_t left = value; left != 0; --left) {
    int32_t tag = kShopTagNone;
    platform::online::netPackInstCompressFrom(tagPack, buffer, &tag, 0u, bit);
    bit += platform::online::netPackInstGetFirstEntryBits(tagPack);
    UnlockFromHostTable(hostManager, tag);
  }
  live::ReleaseDataBuffer(buffer);
  if (gardenManager == nullptr || hostManager == nullptr) {
    return;
  }
  const uint8_t* const top = gardenManager->unlocked.top;
  for (const uint8_t* block = gardenManager->unlocked.base; block < top; block += sizeof(uiGameShopUnlockedEntry_s)) {
    const int32_t tag = reinterpret_cast<const uiGameShopUnlockedEntry_s*>(block)->tag;
    const uiGameShopUnlockablesRow_s* const row = meTryToUnlockForHost(hostManager, tag);
    if (FindUnlockedEntry(hostManager, tag) == nullptr) {
      _uiGameShopUnlockablesManagerUnlockItem(hostManager, tag, 0u, RowSortKey(row), 1u);
    }
  }
}
DETIP_NATIVE(sub_825B2B80, uiGameShopUnlockablesNetSyncHandleUnlockedItems);

// uiGameShopUnlockablesManagerInstCheckTrigger(manager, trigger, tag, kind) (name proposed): a trigger value reported
// to the manager: kinds 0 and 5 to 7 check the value against trigger list 1 and lists 6 to 8; kinds 1 to 4 check the
// species (base tag) of the value against trigger list `trigger` (1 based).
//
// Retail quirk: another kind jumps through the original's unchecked jump table; natively it stops the program.
void uiGameShopUnlockablesManagerInstCheckTrigger(uiGameShopUnlockablesManagerInst_s* manager, uint32_t trigger, int32_t tag, uint32_t kind) {
  switch (kind) {
    case 0:
      uiGameShopUnlockablesTriggerListCheckU32(TriggerListOf(manager, 0), static_cast<uint32_t>(tag), meItemUnlockedCallback, manager);
      return;
    case 1:
    case 2:
    case 3:
    case 4: {
      const int32_t species = support::supportPinataAnimalGetBaseTag(tag);
      uiGameShopUnlockablesTriggerListCheckTag(TriggerListOf(manager, trigger - 1), species, meItemUnlockedCallback, manager);
      return;
    }
    case 5:
    case 6:
    case 7:
      uiGameShopUnlockablesTriggerListCheckU32(TriggerListOf(manager, kind), static_cast<uint32_t>(tag), meItemUnlockedCallback, manager);
      return;
    default:
      std::abort();
  }
}
DETIP_NATIVE(sub_825B26C0, uiGameShopUnlockablesManagerInstCheckTrigger);

}  // namespace detip::native::ui
