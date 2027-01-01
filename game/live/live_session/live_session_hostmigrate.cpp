// live_session_hostmigrate, native: host migration (stage 1 game/live/live_session/live_session_hostmigrate.cpp): a new
// host takes the lead (on the online service through the session's host migration), the others are told, and whoever
// is told sets up the new host's address and key.

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_pagelist.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kPropertyAckRequired = 4;
constexpr uint32_t kMsgUserAddedByAll = 19;
constexpr uint32_t kMsgAskToBeHost = 48;
constexpr uint32_t kMsgNewHost = 49;
constexpr uint32_t kInfoSize = sizeof(platform::online::SessionInfo_s);

bool IsSet(const liveSessionUser_s* user) {
  return user != nullptr && (user->properties & kUserInUse) != 0;
}

// A message to every set user of the instance's group (its unique remote keys), sent acked on the voice and data
// channel.
void SendToGroup(liveSessionInst_s* inst, uint32_t msgId, const void* data) {
  const int32_t count = static_cast<int32_t>(inst->group.uniqueRemoteCount);
  liveSessionGroup_s* group = &inst->group;
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t key = static_cast<uint8_t>(inst->group.uniqueRemoteKeys[i]);
    if (!IsSet(GroupMember(group, key))) {
      continue;
    }
    const liveNetworkAddress_s* address = liveSessionGroupGetAddress(group, key);
    if (address != nullptr) {
      liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, msgId, kPropertyAckRequired, data, nullptr, 0, address, 0, 1, 0, 0);
    }
  }
}

}  // namespace

// meLiveSessionGroupCheckUserAddedByAll(group, slot) (name proposed): once every set user of the group has added the
// slot's member, the slot is marked added by all and every user of the group told (message 19).
void meLiveSessionGroupCheckUserAddedByAll(liveSessionGroup_s* group, liveSessionGroupSlot_s* slot) {
  if (slot->addedByAll != 0) {
    return;
  }
  for (uint32_t key = 0; key < kGroupSlots; ++key) {
    if (IsSet(GroupMember(group, key)) && slot->localFlags[key] == 0) {
      return;
    }
  }
  uint8_t message[2];
  const uint8_t userKey = static_cast<uint8_t>(slot->key);
  slot->addedByAll = 1;
  liveSessionInst_s* inst = group->inst;
  message[1] = userKey;
  if (inst == nullptr) {
    return;
  }
  message[0] = static_cast<uint8_t>(inst->key);
  if (!IsConnected(inst)) {
    return;
  }
  SendToGroup(inst, kMsgUserAddedByAll, message);
}
DETIP_NATIVE(sub_82235F30, meLiveSessionGroupCheckUserAddedByAll);

// liveSessionHostMigrateSetMode(migrate, mode): 0 takes the lead (migrating the online session to us first), 2 asks the
// others to accept us, 3 follows the new host (migrating the online session to it), 4 tells a new host it is one; 1
// does nothing. The mode itself is the caller's to store.
void liveSessionHostMigrateSetMode(liveSessionHostMigrate_s* migrate, uint32_t mode) {
  switch (mode) {
    case 0: {
      std::memset(&migrate->info, 0, kInfoSize);
      std::memset(&migrate->overlapped, 0, sizeof(migrate->overlapped));
      const uint32_t onLive = migrate->inst->network == kNetworkLive ? 1u : 0u;
      migrate->onLive = onLive;
      if (onLive != 0) {
        std::memset(&migrate->info, 0, kInfoSize);
        platform::online::SessionMigrateHost(migrate->inst->handle, ui::uiSystemInstGetUserIndex(), &migrate->info, nullptr);
      }
      meEnforceLeadership(migrate);
      break;
    }
    case 2:
      meAskSomeoneElseToBeHost(migrate);
      break;
    case 3: {
      std::memset(&migrate->overlapped, 0, sizeof(migrate->overlapped));
      liveSessionInst_s* inst = migrate->inst;
      const uint32_t onLive = inst->network == kNetworkLive ? 1u : 0u;
      migrate->onLive = onLive;
      if (onLive != 0) {
        platform::online::SessionMigrateHost(inst->handle, ui::uiSystemInstGetUserIndex(), &migrate->info, &migrate->overlapped);
      }
      meSetNewHostTick(migrate);
      break;
    }
    case 4:
      meSetNewHost(migrate);
      break;
    default:
      break;  // 1; the original's jump table has no bound
  }
}
DETIP_NATIVE(sub_82236090, liveSessionHostMigrateSetMode);

// meEnforceLeadership(migrate): on the online service, the new session info taken, our key made the host's, hosting
// set, the callbacks told and the group's players refreshed; then the others are asked to accept us.
void meEnforceLeadership(liveSessionHostMigrate_s* migrate) {
  if (migrate->onLive == 0) {
    return;
  }
  std::memcpy(&migrate->inst->info, &migrate->info, kInfoSize);
  const int32_t defaultUser = liveUserGroupGetWorkspace()->defaultUser;
  const int8_t key = defaultUser == -1 ? static_cast<int8_t>(-1) : static_cast<int8_t>(liveUserGroupGetSessionKey(static_cast<uint32_t>(defaultUser), kSessionKeyCurrent));
  migrate->inst->hostKey = key;
  migrate->inst->hosting = 1;
  meSendHostMigratedMessage(migrate);
  liveSessionGroupRefreshAllAddedPlayers(&migrate->inst->group);
  migrate->mode = 4;
  meAskSomeoneElseToBeHost(migrate);
}
DETIP_NATIVE(sub_822361E0, meEnforceLeadership);

// meAskSomeoneElseToBeHost(migrate): the session info and a 1 sent to every set user of the group (message 48), and
// the mode back to 1.
void meAskSomeoneElseToBeHost(liveSessionHostMigrate_s* migrate) {
  uint8_t data[64] = {};
  std::memcpy(data, &migrate->info, kInfoSize);
  data[kInfoSize] = 1;
  liveSessionInst_s* inst = migrate->inst;
  if (inst != nullptr && IsConnected(inst)) {
    SendToGroup(inst, kMsgAskToBeHost, data);
  }
  migrate->mode = 1;
}
DETIP_NATIVE(sub_822362A8, meAskSomeoneElseToBeHost);

// meSetNewHost(migrate): the first set user of the group other than our default user is told it is the new host
// (message 49).
void meSetNewHost(liveSessionHostMigrate_s* migrate) {
  liveSessionGroup_s* group = &migrate->inst->group;
  const uint32_t sessionKey = migrate->inst->key & 0xFF;
  for (int32_t key = 0; key < static_cast<int32_t>(kGroupSlots); ++key) {
    if (static_cast<int32_t>(static_cast<int8_t>(liveUserGroupGetDefaultUsersSessionKey(sessionKey))) == key || !IsSet(GroupMember(group, static_cast<uint32_t>(key)))) {
      continue;
    }
    const uint8_t message = 1;
    liveSessionInst_s* inst = migrate->inst;
    if (inst != nullptr && IsConnected(inst) && key != -1 && IsSet(GroupMember(&inst->group, static_cast<uint32_t>(key)))) {
      const liveNetworkAddress_s* address = liveSessionGroupGetAddress(&inst->group, static_cast<uint32_t>(key));
      if (address != nullptr) {
        liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgNewHost, kPropertyAckRequired, &message, nullptr, 0, address, 0, 1, 0, 0);
      }
    }
    return;
  }
}
DETIP_NATIVE(sub_822363C8, meSetNewHost);

// meSetNewHostTick(migrate): once the online migration is done, the new session info taken and the new host found by
// its address among the four keys (each try allocates an address, never freed, as in the original); we no longer host,
// the callbacks are told, the mode goes back to 1 and the group's players are refreshed.
void meSetNewHostTick(liveSessionHostMigrate_s* migrate) {
  if (migrate->overlapped.internalLow == kErrorIoPending) {
    return;
  }
  platform::AsyncGetResult(&migrate->overlapped, nullptr, 0);
  std::memcpy(&migrate->inst->info, &migrate->info, kInfoSize);
  for (int32_t key = 0; key < static_cast<int32_t>(kGroupSlots); ++key) {
    Ptr<liveNetworkAddress_s> address;
    liveNetworkAddressInit(&address);
    liveNetworkAddressSetAddressFromXboxAddress(address, 2, 1000, &migrate->info.hostAddress, kSessionKeyCurrent);
    liveSessionInst_s* inst = migrate->inst;
    const liveNetworkAddress_s* host = liveSessionGroupGetAddress(&inst->group, static_cast<uint32_t>(key));
    if (host != nullptr && liveNetworkAddressAreEqual(address, host) != 0) {
      inst->hostKey = static_cast<int8_t>(key);
      break;
    }
  }
  migrate->inst->hosting = 0;
  meSendHostMigratedMessage(migrate);
  migrate->mode = 1;
  liveSessionGroupRefreshAllAddedPlayers(&migrate->inst->group);
}
DETIP_NATIVE(sub_82236500, meSetNewHostTick);

// meSendHostMigratedMessage(migrate): every registered callback that is set and enabled called with its context.
void meSendHostMigratedMessage(liveSessionHostMigrate_s* migrate) {
  ds::dsPageList_s* list = &migrate->callbacks;
  uint8_t* pages = list->memoryContainer.firstUnit.base;
  ds::dsPageListIter_s iterator;
  iterator.unit = &list->memoryContainer.firstUnit;
  if (pages == nullptr || pages >= list->memoryContainer.firstUnit.top) {
    return;
  }
  iterator.data = pages - list->blockSize;
  for (uint8_t* unit = ds::dsPageListGetFirst(list, &iterator); unit != nullptr; unit = ds::dsPageListGetFirst(list, &iterator)) {
    const liveSessionHostMigrateCallback_s* callback = reinterpret_cast<const liveSessionHostMigrateCallback_s*>(unit);
    if (callback->callback && callback->enabled != 0) {
      callback->callback(callback->context);
    }
  }
}
DETIP_NATIVE(sub_82236600, meSendHostMigratedMessage);

// meHandleSetNewHost(user, data, bit, address, migrate): message 48 from the host of our active session (its info
// taken) makes us follow it (mode 5, set mode 3); message 49 for our session makes us the host (mode 2, set mode 0).
// Returns 0.
uint32_t meHandleSetNewHost(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  liveSessionHostMigrate_s* migrate = static_cast<liveSessionHostMigrate_s*>(context);
  uint32_t id = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &id, 0, bit);
  id &= 0xFFFF;
  if (id == kMsgAskToBeHost) {
    uint8_t message[64] = {};
    liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
    liveSessionInst_s* inst = migrate->inst;
    const int32_t state = inst->mode;
    if ((state == kInstStateActive || state == kInstStateActivating) && message[kInfoSize] == inst->key) {
      std::memcpy(&migrate->info, message, kInfoSize);
      migrate->mode = 5;
      liveSessionHostMigrateSetMode(migrate, 3);
    }
  } else if (id == kMsgNewHost) {
    uint8_t message[4] = {};
    liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
    if (message[0] == migrate->inst->key) {
      migrate->mode = 2;
      liveSessionHostMigrateSetMode(migrate, 0);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_822366A8, meHandleSetNewHost);

}  // namespace detip::native::live
