// obj_id, native: an object's id across boxes, and the session group functions the linker placed in this file
// (liveSessionInstRefreshFlags, liveSessionInstLeaveAll, liveSessionInstRemoveBox, liveSessionInstMigrateHost,
// liveSessionInstBegin, liveSessionMembersAllowLevel, liveSessionInstResetInboxHandler), over the native live module.

#include <cstring>

#include "game/live/live.h"
#include "game/obj/obj.h"
#include "game/obj/obj_id.h"
#include "game/obj/obj_id_pending.h"
#include "core/native.h"

namespace detip::native::obj {

// objIdCopyComplete(inst, complete): copies inst's complete id (6 bytes) to complete.
void objIdCopyComplete(const objInst_s* inst, gameIdComplete_s* complete) {
  const gameIdComplete_s* source = &inst->_id.complete;
  if (complete == source) {
    return;
  }
  std::memcpy(complete, source, sizeof(gameIdComplete_s));
}
DETIP_NATIVE(sub_82250120, objIdCopyComplete);

// objIdIsLocal(key, save): -1 when box key of save's session is a signed in local user; otherwise key itself is
// returned unchanged (a key below 0, this box's own, comes back as it is).
uint32_t objIdIsLocal(uint32_t key, uint32_t save) {
  const int32_t box = static_cast<int8_t>(key);
  if (!(box > -1)) {
    return key;
  }
  const uint32_t slot = save & 0xFF;
  live::liveSessionWorkspace_s* const sessions = live::liveSessionGetWorkspace();
  const live::liveSessionInst_s* const session = slot == live::kSessionKeyCurrent ? sessions->current.get() : sessions->instances[slot].get();
  if (session == nullptr) {
    return key;
  }
  const live::liveSessionUser_s* const user = session->group.slots[box].member;
  if (user == nullptr) {
    return key;
  }
  const uint32_t flags = user->properties;
  if ((flags & live::kUserInUse) == 0 || (flags & live::kUserLocal) == 0) {
    return key;
  }
  return 0xFFFFFFFF;
}
DETIP_NATIVE(sub_822395B8, objIdIsLocal);

}  // namespace detip::native::obj

namespace detip::native::live {

namespace {

constexpr uint32_t kMsgLeave = 0x8014060Au;  // the leave message a box sends to the others
constexpr float kFlagsRefreshTime = 60.0f;   // 0x821611C0

// The session status text (0x83DBDC98) the session code writes for a debug display; nothing reads it.
constexpr size_t kStatusTextSize = 1024;
char g_sessionStatusText[kStatusTextSize];

// The live modes a session is up in.
bool InSession(const liveSessionInst_s* inst) {
  const int32_t mode = inst->mode;
  return mode == 2 || mode == 4 || mode == 3;
}

// A member slot's user (null for none), as the original indexes it by a signed byte.
liveSessionUser_s* MemberUser(const liveSessionInst_s* inst, int32_t slot) {
  return inst->group.slots[slot].member;
}

bool MemberInUse(const liveSessionUser_s* user) {
  return (user->properties & kUserInUse) != 0;
}

// The leave message: the local user, four slot bytes and the message id (unaligned at +5).
struct LeaveMessage {
  uint8_t bytes[16];
};

void PutLeaveMessage(LeaveMessage* msg, uint32_t user) {
  msg->bytes[0] = static_cast<uint8_t>(user);
  for (uint32_t i = 0; i < 4; ++i) {
    msg->bytes[5 + i] = static_cast<uint8_t>(kMsgLeave >> (24 - 8 * i));
  }
}

// The leave message sent to every box of the session, ten times over while the session is up.
void BroadcastLeave(liveSessionInst_s* inst, const LeaveMessage* msg) {
  for (int round = 0; round < 10; ++round) {
    if (!InSession(inst)) {
      continue;
    }
    const int32_t boxes = static_cast<int32_t>(inst->group.uniqueRemoteCount);
    for (int32_t i = 0; i < boxes; ++i) {
      meLiveSessionGroupSendToSingleBox(inst, static_cast<uint8_t>(inst->group.uniqueRemoteKeys[i]), nullptr, 1, 16, 0, msg, nullptr, 0, 1);
    }
  }
}

}  // namespace

// liveSessionInstRefreshFlags(inst) (name proposed): the flags timer restarted (60 s) and, while the session is up, its
// flags taken from the game's callback (0x700 added unless it hosts with +492 set); the slot flags cleared unless bit 1
// is set. A Live session in mode 0 or hosting pushes them with XSessionModify, the filled and open slots together while
// hosting.
void liveSessionInstRefreshFlags(liveSessionInst_s* inst) {
  inst->updateTimer = kFlagsRefreshTime;
  if (!InSession(inst)) {
    return;
  }
  uint32_t flags = liveSessionGetWorkspace()->joinabilityFn();
  const int32_t isHost = inst->openForJoining;
  if (isHost == 0 || inst->isMultiplayerGame == 0) {
    flags |= 0x700;
  }
  const uint32_t current = inst->flags;
  if ((current & 2) == 0) {
    inst->flags = current & 0xFFFFF0FFu;
  }
  inst->createdFlags = flags;
  if (inst->network != 1) {
    return;
  }
  if (inst->mode != 0 && inst->hosting == 0) {
    return;
  }
  uint32_t publicSlots = inst->publicFilled;
  uint32_t privateSlots = inst->privateFilled;
  if (isHost != 0) {
    publicSlots = inst->publicFilled + inst->publicSlots;
    privateSlots = inst->privateFilled + inst->privateSlots;
  }
  if (platform::online::SessionModify(inst->handle, inst->flags | flags, publicSlots, privateSlots, nullptr) != 0) {
    platform::AsyncGetExtendedError(nullptr);
  }
}
DETIP_NATIVE(sub_82238E68, liveSessionInstRefreshFlags);

// liveSessionInstLeaveAll(inst) (name proposed): when the local member is in use, the leave message (each slot whose
// member is in use and ready, else 0xFF) sent to every box ten times over; the game state set to 5 (left). Always 0.
uint32_t liveSessionInstLeaveAll(liveSessionInst_s* inst) {
  const int32_t slot = inst->hostKey;
  // Retail quirk: the member is read before the slot is tested (slot -1 reads the word before the slots); natively the
  // slot is tested first.
  const liveSessionUser_s* const local = slot > -1 ? MemberUser(inst, slot) : nullptr;
  if (local != nullptr && MemberInUse(local)) {
    LeaveMessage msg{};
    inst->openForJoining = 0;
    inst->updateTimer = 0.0f;
    PutLeaveMessage(&msg, inst->key);
    for (uint32_t i = 0; i < 4; ++i) {
      msg.bytes[1 + i] = 0xFF;
      const liveSessionUser_s* const user = MemberUser(inst, static_cast<int8_t>(i));
      if (user != nullptr && MemberInUse(user) && (MemberUser(inst, static_cast<int8_t>(i))->properties & 2) != 0) {
        msg.bytes[1 + i] = static_cast<uint8_t>(i);
      }
    }
    BroadcastLeave(inst, &msg);
  }
  inst->nextMode = 5;
  return 0;
}
DETIP_NATIVE(sub_82239120, liveSessionInstLeaveAll);

// liveSessionInstRemoveBox(inst, box) (name proposed): a box in use leaves the session: when the local member is in
// use, the leave message naming the box is sent to every box ten times over. With exactly one member left the session
// ends (game state 5, timer stopped), else the box is removed from the group. Nothing is done in modes 5 to 7.
void liveSessionInstRemoveBox(liveSessionInst_s* inst, uint32_t key) {
  const int32_t mode = inst->mode;
  if (mode == 5 || mode == 7 || mode == 6) {
    return;
  }
  const int32_t box = static_cast<int8_t>(key);
  const liveSessionUser_s* const user = MemberUser(inst, box);
  if (user == nullptr || !MemberInUse(user)) {
    return;
  }
  const int32_t slot = inst->hostKey;
  const bool lastOne = inst->group.addCount - inst->group.remoteUserTotal == 1;
  const liveSessionUser_s* const local = slot > -1 ? MemberUser(inst, slot) : nullptr;
  if (local != nullptr && MemberInUse(local)) {
    LeaveMessage msg{};
    PutLeaveMessage(&msg, inst->key);
    for (uint32_t i = 0; i < 4; ++i) {
      msg.bytes[1 + i] = 0xFF;
    }
    msg.bytes[1] = static_cast<uint8_t>(key);
    BroadcastLeave(inst, &msg);
  }
  if (lastOne) {
    inst->openForJoining = 0;
    inst->nextMode = 5;
    inst->updateTimer = 0.0f;
    return;
  }
  liveSessionGroupRemove(&inst->group, key, kMsgLeave);
}
DETIP_NATIVE(sub_82238F80, liveSessionInstRemoveBox);

// liveSessionInstMigrateHost(inst) (name proposed): when another member slot than the local one is in use, the host
// migration started for it: mode 2 when that slot is the user group's session key, else mode 3. Whether one was found.
uint32_t liveSessionInstMigrateHost(liveSessionInst_s* inst) {
  int32_t found = -1;
  const int32_t localSlot = inst->hostKey;
  for (int32_t i = 0; i < 4 && found == -1; ++i) {
    const liveSessionUser_s* const user = MemberUser(inst, i);
    if (user != nullptr && MemberInUse(user) && i != localSlot) {
      found = i;
    }
  }
  if (found <= -1) {
    return 0;
  }
  uint32_t key = static_cast<uint32_t>(liveUserGroupGetWorkspace()->defaultUser);
  if (static_cast<int32_t>(key) != -1) {
    key = liveUserGroupGetSessionKey(key, inst->key & 0xFF);
  }
  liveSessionHostMigrate_s* const migrate = &inst->hostMigration;
  const bool isKey = found == static_cast<int8_t>(key);
  migrate->mode = isKey ? 2 : 3;
  liveSessionHostMigrateSetMode(migrate, isKey ? 0u : 1u);
  return 1;
}
DETIP_NATIVE(sub_82239288, liveSessionInstMigrateHost);

// liveSessionInstBegin(inst, isHost, flags, unused, publicSlots, privateSlots, startArg) (name proposed): the status
// text set to "Beginning session", the inbox handler reset, the host flag, slots and flags taken. A host goes on by its
// network (none: game state 2, Live: the live session started, system link: game state 1); a joining system link
// session registers the session's key first, a Live one starts it. Always 0.
uint32_t liveSessionInstBegin(liveSessionInst_s* inst, uint32_t isHost, uint32_t flags, [[maybe_unused]] uint32_t unused, uint32_t publicSlots, uint32_t privateSlots, void* startArg) {
  inst->hosting = static_cast<int32_t>(isHost);
  char* const status = g_sessionStatusText;
  const char* const text = "Beginning session";
  size_t length = 0;
  while (length < kStatusTextSize - 1 && text[length] != 0) {
    status[length] = text[length];
    ++length;
  }
  status[length] = 0;
  liveSessionInstResetInboxHandler(inst);
  const int32_t host = inst->hosting;
  if (host == 0) {
    inst->isMultiplayerGame = 1;
  }
  const uint32_t current = inst->flags;
  inst->publicSlots = publicSlots;
  inst->privateSlots = privateSlots;
  inst->publicFilled = 0;
  inst->flags = current | flags;
  inst->privateFilled = 0;
  const uint32_t kind = inst->network;
  if (host != 0) {
    if (kind < 1) {
      inst->nextMode = 2;
    } else if (kind == 1) {
      meLiveSessionInstLiveStartSession(inst, 0, static_cast<const uint32_t*>(startArg));
    } else if (kind < 3) {
      inst->nextMode = 1;
    }
    return 0;
  }
  if (kind == 1) {
    meLiveSessionInstLiveStartSession(inst, 0, static_cast<const uint32_t*>(startArg));
  } else if (kind == 2) {
    inst->privateSlots = 0;
    inst->privateFilled = 0;
    inst->publicSlots = 0;
    inst->publicFilled = 0;
    platform::online::RegisterKey(&inst->info.sessionId, &inst->info.keyExchangeKey);
    inst->created = 1;
    inst->nextMode = 2;
  }
  return 0;
}
DETIP_NATIVE(sub_82239490, liveSessionInstBegin);

// liveSessionMembersAllowLevel(inst, level) (name proposed): whether every member in use allows the level: level 0
// always, level 1 for members below 2, level 2 for members below 1, higher levels never.
int32_t liveSessionMembersAllowLevel(const liveSessionInst_s* inst, uint32_t level) {
  int32_t allowed = 1;
  for (uint32_t i = 0; i < 4 && allowed != 0; ++i) {
    const liveSessionUser_s* const member = MemberUser(inst, static_cast<int8_t>(i & 0xFF));
    if (member == nullptr || (member->properties & 1) == 0) {
      continue;
    }
    const uint32_t memberLevel = member->valueB;
    if (level < 1) {
      allowed = 1;
    } else if (level == 1) {
      allowed = memberLevel < 2 ? 1 : 0;
    } else if (level >= 3) {
      allowed = 0;
    } else {
      allowed = memberLevel < 1 ? 1 : 0;
    }
  }
  return allowed;
}
DETIP_NATIVE(sub_82239380, liveSessionMembersAllowLevel);

// liveSessionInstResetInboxHandler(inst) (name proposed): the instance's inbox handler unregistered, and registered again
// (messages 11 to 26) while it is a system link session.
void liveSessionInstResetInboxHandler(liveSessionInst_s* inst) {
  liveMsgsInboxUnregisterHandler(inst->unknown_1E0);
  const int32_t state = static_cast<int32_t>(inst->network);
  inst->unknown_1E0 = 0;
  if (state != 2) {
    return;
  }
  inst->unknown_1E0 = liveMsgsInboxRegisterHandler(liveSessionInstSystemLinkMessageHandler, 11, 26, 0, nullptr);
}
DETIP_NATIVE(sub_82239428, liveSessionInstResetInboxHandler);

}  // namespace detip::native::live
