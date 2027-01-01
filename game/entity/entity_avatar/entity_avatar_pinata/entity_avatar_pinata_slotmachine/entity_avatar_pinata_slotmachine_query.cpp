// entity_avatar_pinata_slotmachine_query, native: the checks of the slot machine's ability tables (whether an ability
// is on, whether its action may run) and the tables themselves.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"

namespace detip::native::entity {

using namespace slotmachine;

namespace {

// The owner's queries the checks ask.
constexpr uint32_t kQueryCanBuy = 12;
constexpr uint32_t kQueryHasAnyMoney = 13;
constexpr uint32_t kQueryCanBuyCrate = 15;
constexpr uint32_t kQueryCanDeliverCrate = 16;
constexpr uint32_t kQueryCanSwap = 50;
constexpr uint32_t kQueryCanCollectAnimal = 54;
constexpr uint32_t kQueryCanReleaseAnimal = 55;
constexpr uint32_t kQueryCanFetchAnimal = 56;
constexpr uint32_t kQueryCanHuntClass = 57;

constexpr int32_t kTagClassItem = 32;  // the tag of a whole class's item
constexpr uint32_t kCrateReturned = 0x2;
constexpr uint32_t kCrateIncoming = 0x20;
constexpr uint32_t kCrateLocked = 0x4;
constexpr uint32_t kSessionMembers = 4;
constexpr uint32_t kConnected = 0x1;
constexpr uint32_t kDisconnecting = 0x2;
constexpr int32_t kStageFull = 2;  // the player stage of full permissions
constexpr uint32_t kGiftSlotCrates = 1;
constexpr uint32_t kGiftSlotAccessories = 5;

// The crate record an item's label indexes.
const support::supportPinataCrate_s* CrateOf(const Item* item) {
  return support::supportPinataCrateTableGetCrate(item->label);
}

}  // namespace

// entityAvatarPinataSlotMachine_meQueryCanHunt(machine, item): a class item (tag 32) asks its owner query 57; any other
// item whether it can be bought (12, yes without an owner).
uint32_t entityAvatarPinataSlotMachine_meQueryCanHunt(avatarInst_s* machine, Item* item) {
  if (item->tag == kTagClassItem) {
    return Query(machine, kQueryCanHuntClass, nullptr, 0u);
  }
  return Query(machine, kQueryCanBuy, item, 1u);
}
DETIP_NATIVE(sub_82366A20, entityAvatarPinataSlotMachine_meQueryCanHunt);

// entityAvatarPinataSlotMachine_meQueryCanBuy(machine, item): the owner's query 12 (yes without an owner).
uint32_t entityAvatarPinataSlotMachine_meQueryCanBuy(avatarInst_s* machine, Item* item) {
  return Query(machine, kQueryCanBuy, item, 1u);
}
DETIP_NATIVE(sub_82366AC0, entityAvatarPinataSlotMachine_meQueryCanBuy);

// entityAvatarPinataSlotMachine_meQueryCanBuyCrate(machine, item): the owner's queries 12 and then 15, both needed.
uint32_t entityAvatarPinataSlotMachine_meQueryCanBuyCrate(avatarInst_s* machine, Item* item) {
  if (SlotMachineOf(machine)->callBack != nullptr && Query(machine, kQueryCanBuy, item, 0u) == 0) {
    return 0;
  }
  return Query(machine, kQueryCanBuyCrate, item, 0u);
}
DETIP_NATIVE(sub_82366AE8, entityAvatarPinataSlotMachine_meQueryCanBuyCrate);

// entityAvatarPinataSlotMachine_meQueryCanDeliverCrate(machine, item): the owner's query 16.
uint32_t entityAvatarPinataSlotMachine_meQueryCanDeliverCrate(avatarInst_s* machine, Item* item) {
  return Query(machine, kQueryCanDeliverCrate, item, 0u);
}
DETIP_NATIVE(sub_82366B70, entityAvatarPinataSlotMachine_meQueryCanDeliverCrate);

// entityAvatarPinataSlotMachine_meQueryHasAnyGuests(machine): whether any of the four session members is a connected
// guest (its connection flags 1 and not 2) that has a player.
uint32_t entityAvatarPinataSlotMachine_meQueryHasAnyGuests([[maybe_unused]] avatarInst_s* machine) {
  int32_t guests = 0;
  live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
  for (uint32_t i = 0; i < kSessionMembers; ++i) {
    if (session == nullptr) {
      continue;
    }
    live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
    if (members == nullptr) {
      continue;
    }
    const live::liveConnection_s* connection = live::liveSessionGroupGetConnection(members, static_cast<int8_t>(i));
    if (connection == nullptr) {
      continue;
    }
    const uint32_t flags = live::liveConnectionGetFlags(connection);
    if ((flags & kConnected) == 0 || (flags & kDisconnecting) != 0) {
      continue;
    }
    if (player::playerInstGetFromKey(i) != nullptr) {
      ++guests;
    }
  }
  return guests > 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82366C08, entityAvatarPinataSlotMachine_meQueryHasAnyGuests);

// entityAvatarPinataSlotMachine_meQueryCanReturnCrate(machine, item) (name proposed): on a client, not a crate that is
// incoming or locked.
uint32_t entityAvatarPinataSlotMachine_meQueryCanReturnCrate([[maybe_unused]] avatarInst_s* machine, Item* item) {
  const support::supportPinataCrate_s* crate = CrateOf(item);
  if (!IsClient()) {
    return 1;
  }
  const uint32_t flags = support::supportPinataCrateGetFlags(crate);
  return (flags & kCrateIncoming) != 0 || (flags & kCrateLocked) != 0 ? 0u : 1u;
}
DETIP_NATIVE(sub_82366CB8, entityAvatarPinataSlotMachine_meQueryCanReturnCrate);

// entityAvatarPinataSlotMachine_meQueryCrateNotReturned(machine, item): a crate not returned yet can be used while the
// default user is signed in to Live.
uint32_t entityAvatarPinataSlotMachine_meQueryCrateNotReturned([[maybe_unused]] avatarInst_s* machine, Item* item) {
  if ((support::supportPinataCrateGetFlags(CrateOf(item)) & kCrateReturned) != 0) {
    return 0;
  }
  return static_cast<uint32_t>(live::liveUserGroupIsDefaultUserSignedInLive());
}
DETIP_NATIVE(sub_82366D40, entityAvatarPinataSlotMachine_meQueryCrateNotReturned);

// entityAvatarPinataSlotMachine_meQueryCrateCanForward(): outside just for fun mode, while the default user is signed in
// to Live.
uint32_t entityAvatarPinataSlotMachine_meQueryCrateCanForward() {
  if (JustForFun()) {
    return 0;
  }
  return static_cast<uint32_t>(live::liveUserGroupIsDefaultUserSignedInLive());
}
DETIP_NATIVE(sub_82366D78, entityAvatarPinataSlotMachine_meQueryCrateCanForward);

// entityAvatarPinataSlotMachine_meQueryCanFetchAnimal(machine, item): the owner's query 56.
uint32_t entityAvatarPinataSlotMachine_meQueryCanFetchAnimal(avatarInst_s* machine, Item* item) {
  return Query(machine, kQueryCanFetchAnimal, item, 0u);
}
DETIP_NATIVE(sub_82366D98, entityAvatarPinataSlotMachine_meQueryCanFetchAnimal);

// entityAvatarPinataSlotMachine_meQueryCanCollectAnimal(machine, item): the owner's query 54.
uint32_t entityAvatarPinataSlotMachine_meQueryCanCollectAnimal(avatarInst_s* machine, Item* item) {
  return Query(machine, kQueryCanCollectAnimal, item, 0u);
}
DETIP_NATIVE(sub_82366DC0, entityAvatarPinataSlotMachine_meQueryCanCollectAnimal);

// entityAvatarPinataSlotMachine_meQueryCanReleaseAnimal(machine, item): the owner's query 55.
uint32_t entityAvatarPinataSlotMachine_meQueryCanReleaseAnimal(avatarInst_s* machine, Item* item) {
  return Query(machine, kQueryCanReleaseAnimal, item, 0u);
}
DETIP_NATIVE(sub_82366DE8, entityAvatarPinataSlotMachine_meQueryCanReleaseAnimal);

// entityAvatarPinataSlotMachine_meAmIHosting(): unless a running session has no results ready.
uint32_t entityAvatarPinataSlotMachine_meAmIHosting() {
  const live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
  if (session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetResultsReady(session) == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82366E10, entityAvatarPinataSlotMachine_meAmIHosting);

// entityAvatarPinataSlotMachine_meQueryHasAnyMoney(machine, item): the owner's query 13.
uint32_t entityAvatarPinataSlotMachine_meQueryHasAnyMoney(avatarInst_s* machine, Item* item) {
  return Query(machine, kQueryHasAnyMoney, item, 0u);
}
DETIP_NATIVE(sub_82366E50, entityAvatarPinataSlotMachine_meQueryHasAnyMoney);

// entityAvatarPinataSlotMachine_meQueryCanGoBack(machine): on the items list, when it can.
uint32_t entityAvatarPinataSlotMachine_meQueryCanGoBack(avatarInst_s* machine) {
  const Inst* part = SlotMachineOf(machine);
  return part->list == 2 && part->canGoBack != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82366EA0, entityAvatarPinataSlotMachine_meQueryCanGoBack);

// entityAvatarPinataSlotMachine_meQueryCanGift(machine, item): by this box's gift slot (its session key among the
// nine): slot 1 gifts items of kind 10, slot 5 items of kind 4.
uint32_t entityAvatarPinataSlotMachine_meQueryCanGift([[maybe_unused]] avatarInst_s* machine, Item* item) {
  const uint32_t slot = GiftSlot();
  if (slot == kNoGiftSlot) {
    return 0;
  }
  if (slot == kGiftSlotCrates) {
    return item->kind == kKindCrate ? 1u : 0u;
  }
  if (slot == kGiftSlotAccessories && item->kind == kKindAccessory) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82366EC8, entityAvatarPinataSlotMachine_meQueryCanGift);

// entityAvatarPinataSlotMachine_meQueryCanSwap(machine, item): the owner's query 50, with full permissions.
uint32_t entityAvatarPinataSlotMachine_meQueryCanSwap(avatarInst_s* machine, Item* item) {
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack == nullptr) {
    return 0;
  }
  const uint32_t permitted = entityAvatarPinataSlotMachine_meQueryHaveFullPermissions();
  const uint32_t result = static_cast<uint32_t>(callBack(machine, kQueryCanSwap, item, part->owner));
  return result & permitted;
}
DETIP_NATIVE(sub_82366FB0, entityAvatarPinataSlotMachine_meQueryCanSwap);

// entityAvatarPinataSlotMachine_meQueryHaveFullPermissions(): whether the current player (the tutorial's while the
// tutorial or just for fun mode runs and it has one) has the full permissions stage (2).
uint32_t entityAvatarPinataSlotMachine_meQueryHaveFullPermissions() {
  const player::playerInst_s* current = player::playerInstGetCurrentPlayer();
  if (current == nullptr) {
    return 0;
  }
  return player::playerInstGetStage(current) == kStageFull ? 1u : 0u;
}
DETIP_NATIVE(sub_82367028, entityAvatarPinataSlotMachine_meQueryHaveFullPermissions);

namespace {

// The checks the tables hold, each as a table calls it (machine, item, action). The guest's are the functions above,
// whose spare arguments they ignore, and three pieces of code IDA defines no function for (native only, unmarked):
// 0x82366B98, 0x82366E78 and 0x82367020.
template <uint32_t (*Check)(avatarInst_s*, Item*)>
uint32_t CheckItem(avatarInst_s* machine, Item* item, [[maybe_unused]] uint32_t action) {
  return Check(machine, item);
}

template <uint32_t (*Check)(avatarInst_s*)>
uint32_t CheckMachine(avatarInst_s* machine, [[maybe_unused]] Item* item, [[maybe_unused]] uint32_t action) {
  return Check(machine);
}

template <uint32_t (*Check)()>
uint32_t CheckNone([[maybe_unused]] avatarInst_s* machine, [[maybe_unused]] Item* item, [[maybe_unused]] uint32_t action) {
  return Check();
}

// 0x82366B98: anything but the totem pieces 467 to 474 for a player in the starter stage (the current player, as the
// player workspace picks it).
uint32_t CheckNotStarterTotem([[maybe_unused]] avatarInst_s* machine, Item* item, [[maybe_unused]] uint32_t action) {
  constexpr int32_t kFirstTotem = 467;
  constexpr int32_t kLastTotem = 474;
  const player::playerInst_s* current = player::playerInstGetCurrentPlayer();
  if (current == nullptr || static_cast<uint32_t>(player::playerInstGetStage(current)) >= static_cast<uint32_t>(kStageFull)) {
    return 1;
  }
  if (item->tag < kFirstTotem) {
    return 1;
  }
  return item->tag <= kLastTotem ? 0u : 1u;
}

// 0x82366E78: the owner's query 12, no without an owner.
uint32_t CheckCanBuyOrNot(avatarInst_s* machine, Item* item, [[maybe_unused]] uint32_t action) {
  return Query(machine, kQueryCanBuy, item, 0u);
}

// The checks several tables share; kFull stands for 0x82367020, a jump to meQueryHaveFullPermissions.
constexpr auto kCanBuy = CheckItem<entityAvatarPinataSlotMachine_meQueryCanBuy>;
constexpr auto kFull = CheckNone<entityAvatarPinataSlotMachine_meQueryHaveFullPermissions>;
constexpr auto kCanGoBack = CheckMachine<entityAvatarPinataSlotMachine_meQueryCanGoBack>;
constexpr auto kCanSwap = CheckItem<entityAvatarPinataSlotMachine_meQueryCanSwap>;
constexpr auto kCanGift = CheckItem<entityAvatarPinataSlotMachine_meQueryCanGift>;

// The rows of one table: the ability, its slot and its checks (null for none). Rows 2 to 4 default to {0, 2}, {0, 3}
// and {82, 5}.
struct Row {
  int32_t action;
  uint32_t slot;
  entityAvatarPinataSlotMachineCheck enabled;
  entityAvatarPinataSlotMachineCheck allowed;
};

struct TableRows {
  int32_t offset;  // from 0x820E7FD0
  Row rows[kSlotMachineAbilities];
};

constexpr Row kRow2 = {0, 2, nullptr, nullptr};
constexpr Row kRow3 = {0, 3, nullptr, nullptr};
constexpr Row kRow4 = {82, 5, nullptr, nullptr};

// The guest's tables from 0x820E7FD0 - 1760 to 0x820E7FD0 + 1120, 80 bytes each.
constexpr TableRows kTables[] = {
    {-1760, {{125, 0, CheckItem<entityAvatarPinataSlotMachine_meQueryCanReturnCrate>, CheckItem<entityAvatarPinataSlotMachine_meQueryCanDeliverCrate>}, {84, 1, nullptr, nullptr}, {126, 2, CheckItem<entityAvatarPinataSlotMachine_meQueryCrateNotReturned>, nullptr}, {127, 3, CheckNone<entityAvatarPinataSlotMachine_meQueryCrateCanForward>, nullptr}, kRow4}},
    {-1680, {{123, 0, nullptr, CheckItem<entityAvatarPinataSlotMachine_meQueryCanBuyCrate>}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1600, {{124, 0, nullptr, nullptr}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1520, {{150, 0, nullptr, CheckCanBuyOrNot}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1440, {{152, 0, nullptr, kCanBuy}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1360, {{0, 0, nullptr, nullptr}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1280, {{162, 0, nullptr, kCanBuy}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1200, {{162, 0, nullptr, kCanBuy}, {167, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1120, {{163, 0, nullptr, kFull}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-1040, {{163, 0, nullptr, kFull}, {167, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-960, {{164, 0, nullptr, kCanSwap}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-880, {{164, 0, nullptr, kCanSwap}, {167, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-800, {{165, 0, nullptr, kCanGift}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-720, {{165, 0, nullptr, kCanBuy}, {167, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-640, {{165, 0, nullptr, kCanGift}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-560, {{165, 0, nullptr, kCanBuy}, {81, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-480, {{166, 0, nullptr, nullptr}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-400, {{118, 0, nullptr, nullptr}, {119, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-320, {{10, 0, nullptr, CheckItem<entityAvatarPinataSlotMachine_meQueryCanHunt>}, {84, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-240, {{165, 0, nullptr, nullptr}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {-160, {{7, 0, CheckNotStarterTotem, kCanBuy}, {81, 1, kCanGoBack, nullptr}, kRow2, kRow3, kRow4}},
    {-80, {{3, 0, nullptr, nullptr}, {84, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {0, {{7, 0, nullptr, kCanBuy}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {80, {{7, 0, nullptr, kCanBuy}, {84, 1, kCanGoBack, nullptr}, kRow2, kRow3, kRow4}},
    {160, {{3, 0, nullptr, nullptr}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {240, {{145, 0, CheckMachine<entityAvatarPinataSlotMachine_meQueryHasAnyGuests>, nullptr}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {320, {{147, 0, CheckNone<entityAvatarPinataSlotMachine_meAmIHosting>, nullptr}, {84, 1, nullptr, nullptr}, {143, 2, CheckNone<entityAvatarPinataSlotMachine_meAmIHosting>, nullptr}, {146, 3, nullptr, nullptr}, kRow4}},
    {400, {{155, 0, nullptr, CheckItem<entityAvatarPinataSlotMachine_meQueryHasAnyMoney>}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {480, {{7, 0, nullptr, nullptr}, {84, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {560, {{7, 0, nullptr, CheckItem<entityAvatarPinataSlotMachine_meQueryCanFetchAnimal>}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {640, {{83, 0, nullptr, CheckItem<entityAvatarPinataSlotMachine_meQueryCanCollectAnimal>}, {25, 1, nullptr, nullptr}, {16, 2, CheckItem<entityAvatarPinataSlotMachine_meQueryCanReleaseAnimal>, nullptr}, kRow3, kRow4}},
    {720, {{0, 0, nullptr, nullptr}, {84, 1, kCanGoBack, nullptr}, kRow2, kRow3, kRow4}},
    {800, {{3, 0, nullptr, nullptr}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {880, {{9, 0, nullptr, nullptr}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {960, {{163, 0, nullptr, kFull}, {161, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {1040, {{7, 0, nullptr, kCanBuy}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
    {1120, {{7, 0, nullptr, kCanBuy}, {25, 1, nullptr, nullptr}, kRow2, kRow3, kRow4}},
};

constexpr uint32_t kTableCount = static_cast<uint32_t>(sizeof(kTables) / sizeof(kTables[0]));
constexpr int32_t kTableStep = 80;

// The tables built once as native allocations (a machine keeps a pointer to the one it applied).
entityAvatarPinataSlotMachineAbilityTable_s* BuiltTables() {
  static entityAvatarPinataSlotMachineAbilityTable_s* tables = [] {
    auto* built = NewArray<entityAvatarPinataSlotMachineAbilityTable_s>(kTableCount);
    for (uint32_t t = 0; t < kTableCount; ++t) {
      for (uint32_t r = 0; r < kSlotMachineAbilities; ++r) {
        const Row& row = kTables[t].rows[r];
        entityAvatarPinataSlotMachineAbility_s& ability = built[t].abilities[r];
        ability.action = row.action;
        ability.slot = row.slot;
        ability.enabled = row.enabled;
        ability.allowed = row.allowed;
      }
    }
    return built;
  }();
  return tables;
}

}  // namespace

// entityAvatarPinataSlotMachineGetAbilityTable(offset): the guest's table at 0x820E7FD0 + offset (native only). Null
// past the tables (an item type above 13, for which the guest reads the data after them).
const entityAvatarPinataSlotMachineAbilityTable_s* entityAvatarPinataSlotMachineGetAbilityTable(int32_t offset) {
  const int32_t index = (offset - kTables[0].offset) / kTableStep;
  if (index < 0 || index >= static_cast<int32_t>(kTableCount)) {
    return nullptr;
  }
  return &BuiltTables()[index];
}

}  // namespace detip::native::entity
