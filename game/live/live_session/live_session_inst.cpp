// live_session_inst, native: the session instances, one per session key (two at most), on the online service or system
// link (stage 1 game/live/live_session/live_session_inst.cpp): their start up, joining, leaving, and the state queries
// the game asks by key. The source map also files an anim function here (animMixerLinkStreamStats).

#include <cstring>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_scene_support.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kInviteNotifyMask = 0x02000002u;
constexpr uint32_t kModeJoin = 46;
constexpr uint32_t kMsgLeftSession = 134;
constexpr uint32_t kReasonShutdown = 0x8014060Du;
constexpr float kQualityStart = 15.0f;  // 0x82109684

// The results of liveSessionInstCanStartSession.
constexpr uint32_t kErrorNoUser = 0x8014060Eu;
constexpr uint32_t kErrorNotSignedOn = 0x80140601u;
constexpr uint32_t kErrorNoUsers = 0x80140602u;
constexpr uint32_t kErrorUserNotLive = 0x80140603u;

// The instance slot of a key (its low byte; natively within the two slots).
Ptr<liveSessionInst_s>* InstanceSlot(uint32_t key) {
  return &liveSessionGetWorkspace()->instances[(key & 0xFF) % kSessionKeys];
}

int32_t State(const liveSessionInst_s* inst) {
  return inst->mode;
}

uint32_t InstanceKey(const liveSessionInst_s* inst) {
  return inst->key & 0xFF;
}

// The notify's callback and the instances' handlers, as the notify module and the inbox call them.
void InviteAccepted(const game::gameNotifyData_s* data) {
  meLiveSessionInviteAccepted(data);
}

}  // namespace

// liveSessionInstIsHostingInst(inst) (name proposed): whether inst hosts its session; 1 without an instance or a mode.
uint32_t liveSessionInstIsHostingInst(const liveSessionInst_s* inst) {
  if (inst == nullptr || State(inst) == 0) {
    return 1;
  }
  return static_cast<uint32_t>(inst->hosting);
}
DETIP_NATIVE(sub_821C20B8, liveSessionInstIsHostingInst);

// liveSessionInstIsClientInst(inst) (name proposed): whether inst is in a multiplayer session it does not host.
uint32_t liveSessionInstIsClientInst(const liveSessionInst_s* inst) {
  if (State(inst) == 0 || inst->isMultiplayerGame == 0) {
    return 0;
  }
  return inst->hosting == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_821C20E0, liveSessionInstIsClientInst);

// liveSessionInstGetGroup(sessionKey) (name proposed): the session group of the key's instance, null without one.
liveSessionGroup_s* liveSessionInstGetGroup(uint32_t sessionKey) {
  return GroupOf(SessionInst(sessionKey));
}
DETIP_NATIVE(sub_821C2110, liveSessionInstGetGroup);

// liveSessionInstIsHosting(sessionKey): as liveSessionInstIsHostingInst for the key's instance.
uint32_t liveSessionInstIsHosting(uint32_t sessionKey) {
  const liveSessionInst_s* inst = SessionInst(sessionKey);
  if (inst == nullptr || State(inst) == 0) {
    return 1;
  }
  return static_cast<uint32_t>(inst->hosting);
}
DETIP_NATIVE(sub_821C2158, liveSessionInstIsHosting);

// liveSessionInstIsClient(sessionKey): as liveSessionInstIsClientInst for the key's instance (0 without one).
uint32_t liveSessionInstIsClient(uint32_t sessionKey) {
  const liveSessionInst_s* inst = SessionInst(sessionKey);
  if (inst == nullptr || State(inst) == 0 || inst->isMultiplayerGame == 0) {
    return 0;
  }
  return inst->hosting == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_821C21A8, liveSessionInstIsClient);

// liveSessionsGetCurrentGroup() (native only, unmarked): the current session, the word at 0x82C4A4F4 that retail reads
// inline (in _sceneControlObjInstConstruct and the net sync tests), null while there is none, as offline.
liveSessionInst_s* liveSessionsGetCurrentGroup() {
  return liveSessionGetWorkspace()->current;
}

// liveSessionInstGetState(session) (native only, unmarked): the session's state, the word at +0x0C retail reads inline
// (liveSessionInstState_e; 2 hosting, 3 joined, 4 playing).
int32_t liveSessionInstGetState(const liveSessionInst_s* session) {
  return State(session);
}

// liveSessionInstIsUserLocal(sessionKey, userKey) (name proposed): whether the user of that key in the session is
// local. 0 for key -2; 1 for key -1, outside a multiplayer game or without the instance; 0 when the key has no user.
uint32_t liveSessionInstIsUserLocal(uint32_t sessionKey, uint32_t userKey) {
  const int32_t key = static_cast<int8_t>(userKey);
  if (key == -2) {
    return 0;
  }
  if (key == -1) {
    return 1;
  }
  if (liveSessionInstIsMultiplayerGame(kSessionKeyCurrent) == 0) {
    return 1;
  }
  liveSessionInst_s* inst = SessionInst(sessionKey);
  if (inst == nullptr) {
    return 1;
  }
  if (GroupMember(&inst->group, userKey) == nullptr) {
    return 0;
  }
  liveSessionGroup_s* group = liveSessionInstGetGroup(sessionKey);
  return GroupMember(group, userKey)->properties & kUserLocal;
}
DETIP_NATIVE(sub_821C2210, liveSessionInstIsUserLocal);

// liveSessionInstInit(params): the session workspace set up from the params (the key list, the callbacks, the invite
// slots and their notify, the connection quality), the object sync started, and the instances' message handlers
// registered. Returns 0.
int32_t liveSessionInstInit(const liveMainParams_s* params) {
  liveSessionWorkspace_s* sessions = liveSessionGetWorkspace();
  ds::dsList2ConstructX(&sessions->keys, sizeof(uint32_t), 2, 0);
  sessions->instances[0] = nullptr;
  sessions->instances[1] = nullptr;
  sessions->current = nullptr;
  sessions->startFn = params->setPropertiesAndContexts;
  sessions->joinabilityFn = params->getJoinability;
  sessions->joinDataFn = params->packForSystemLink;
  sessions->canBeJoinedFn = params->canSetup;
  sessions->memberAddedFn = params->memberLeft;
  sessions->memberRemovedFn = params->removePlayer;
  for (liveSessionInvite_s& invite : sessions->invites) {
    invite.accepted = 0;
  }
  sessions->inviteAcceptedFn = params->propertiesStart;
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&sessions->inviteNotify), 1, kInviteNotifyMask, InviteAccepted, nullptr);
  liveSessionUsersGetWorkspace()->sentinel.prevPtr = nullptr;
  liveSessionUsersGetWorkspace()->sentinel.nextPtr = nullptr;
  liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  users->timer = kQualityStart;
  users->qualityLowest = 1.0f;
  users->quality208 = 1.0f;
  users->qualitySet1 = 1.0f;
  users->qualitySet0 = 1.0f;
  users->qualitySet2 = 1.0f;
  users->machineCount = 0;
  users->userCount = 0;
  for (uint32_t i = 0; i < kLocalUsers; ++i) {
    users->machines[i] = nullptr;
    users->users[i] = nullptr;
  }
  liveSessionObjSyncInit(params);
  ds::dsList2ConstructX(liveSessionGetTimedUnits(), sizeof(liveSessionTimedUnit_s), 10, 0);
  sessions->networkHandler = liveMsgsInboxRegisterHandler(liveSessionInstNetworkMessageHandler, 11, 26, 0, nullptr);
  sessions->sessionHandler = liveMsgsInboxRegisterHandler(liveSessionInstSessionMessageHandler, 1, 10, 0, nullptr);
  return 0;
}
DETIP_NATIVE(sub_82239638, liveSessionInstInit);

// liveSessionInstRelease(): the key list freed, the handlers unregistered, the object sync stopped and cleared, and
// both instances shut down (their groups emptied, the online side cleaned up, their memory freed). Returns 0.
int32_t liveSessionInstRelease() {
  liveSessionWorkspace_s* sessions = liveSessionGetWorkspace();
  ds::dsList2Destruct(&sessions->keys);
  liveMsgsInboxUnregisterHandler(sessions->networkHandler);
  sessions->networkHandler = 0;
  liveMsgsInboxUnregisterHandler(sessions->sessionHandler);
  sessions->sessionHandler = 0;
  meLiveSessionObjSyncSetMode(0);
  meLiveSessionObjSyncSetMode(0);
  meLiveSessionObjSyncClearStorage();
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    liveSessionInst_s* inst = sessions->instances[key];
    if (inst == nullptr) {
      continue;
    }
    liveSessionGroupRemoveAll(&inst->group, kReasonShutdown);
    meLiveSessionInstLiveCleanup(inst);
    ds::dsMemoryContainer_s* container = &inst->hostMigration.callbacks.memoryContainer;
    ds::dsMemoryContainerFreeAll(container, 1);
    uint8_t* block = container->firstUnit.base;
    container->lastUnit = &container->firstUnit;
    if (block != nullptr) {
      gl::glMemFree(block);
    }
    container->firstUnit.base = nullptr;
    container->firstUnit.top = nullptr;
    container->firstUnit.sizeAllocated = 0;
    liveMemFree(inst);
    sessions->instances[key] = nullptr;
  }
  return 0;
}
DETIP_NATIVE(sub_822397C8, liveSessionInstRelease);

// liveSessionInstTick(): the session users ticked, then each instance (told whether it is the current one), then the
// timed units. Returns 0.
int32_t liveSessionInstTick() {
  liveSessionWorkspace_s* sessions = liveSessionGetWorkspace();
  const liveSessionInst_s* current = sessions->current;
  const uint32_t currentKey = current == nullptr ? kSessionKeyNone : InstanceKey(current);
  liveSessionUserTickAll();
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    liveSessionInst_s* inst = sessions->instances[key];
    if (inst != nullptr) {
      liveSessionInstTickInst(inst, key == currentKey ? 1u : 0u);
    }
  }
  liveSearchResultsTickUnits();
  return 0;
}
DETIP_NATIVE(sub_822398A8, liveSessionInstTick);

// liveSessionInstPostTick(): the object sync's post tick. Returns 0.
int32_t liveSessionInstPostTick() {
  liveSessionObjSyncPostTick();
  return 0;
}
DETIP_NATIVE(sub_82239928, liveSessionInstPostTick);

// liveSessionInstJoinFromSearch(network, sessionKey, result, b, c, d, e, startArg): an instance for the key set up to join
// the search result of that index (its session info copied), its key pushed as the current one, then set to join.
uint32_t liveSessionInstJoinFromSearch(uint32_t network, uint32_t sessionKey, uint32_t result, uint32_t b, uint32_t c, uint32_t d, uint32_t e, void* startArg) {
  const uint32_t key = sessionKey & 0xFF;
  Ptr<liveSessionInst_s>* slot = InstanceSlot(sessionKey);
  liveSessionInstCreate(slot, key, network);
  *static_cast<uint32_t*>(ds::dsList2Insert(&liveSessionGetWorkspace()->keys)) = key;
  liveSessionInstUpdateCurrent(0);
  ds::dsLinkedListNode_s* node = liveSearchGetResults()->sentinel.nextPtr;
  for (uint32_t i = 0; node != nullptr && i != result; ++i) {
    node = node->nextPtr;
  }
  liveSessionInst_s* inst = *slot;
  // Retail quirk: with fewer results the info is copied from a result at address 0.
  if (node != nullptr) {
    std::memcpy(&inst->info, &OwnerOf<liveSearchResultsUnit_s>(node)->info, sizeof(inst->info));
  }
  return liveSessionInstBegin(inst, 0, kModeJoin, 0, 4, 0, startArg);
}
DETIP_NATIVE(sub_82239950, liveSessionInstJoinFromSearch);

// liveSessionInstJoinFromInvite(network, sessionKey, userIndex, b, c, d, e, startArg): as liveSessionInstJoinFromSearch, with
// the session info of the invite the user accepted (the invite then no longer pending).
uint32_t liveSessionInstJoinFromInvite(uint32_t network, uint32_t sessionKey, uint32_t userIndex, uint32_t b, uint32_t c, uint32_t d, uint32_t e, void* startArg) {
  const uint32_t key = sessionKey & 0xFF;
  Ptr<liveSessionInst_s>* slot = InstanceSlot(sessionKey);
  liveSessionInstCreate(slot, key, network);
  *static_cast<uint32_t*>(ds::dsList2Insert(&liveSessionGetWorkspace()->keys)) = key;
  liveSessionInstUpdateCurrent(0);
  liveSessionInvite_s& invite = liveSessionGetWorkspace()->invites[userIndex];
  liveSessionInst_s* inst = *slot;
  invite.accepted = 0;
  std::memcpy(&inst->info, invite.info + 20, sizeof(inst->info));
  return liveSessionInstBegin(inst, 0, kModeJoin, 0, 4, 0, startArg);
}
DETIP_NATIVE(sub_82239A30, liveSessionInstJoinFromInvite);

// liveSessionInstLeaveSession(sessionKey) (name proposed, from the beta): the scene and the ui told the instance is
// left (objMsg 134, with the instance), the instance deleted and its key taken off the key list, and the current
// instance updated. Returns 0.
int32_t liveSessionInstLeaveSession(uint32_t sessionKey) {
  liveSessionInstMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgLeftSession);
  Ptr<liveSessionInst_s>* slot = InstanceSlot(sessionKey);
  const uint32_t key = sessionKey & 0xFF;
  msg.inst = *slot;
  SendToActiveScene(&msg);
  liveSessionInstDelete(*slot);
  *slot = nullptr;
  ds::dsList2_s* keys = &liveSessionGetWorkspace()->keys;
  uint8_t* top = keys->top;
  uint8_t* end = top;
  uint16_t blockSize = keys->blockSize;
  for (uint8_t* entry = keys->base; entry < end; entry += sizeof(uint32_t)) {
    if (*reinterpret_cast<uint32_t*>(entry) != key) {
      continue;
    }
    uint8_t* last = top - blockSize;
    if (entry < last) {
      std::memmove(entry, entry + blockSize, static_cast<size_t>(last - entry));
      blockSize = keys->blockSize;
      top = keys->top;
    }
    const uint16_t listSize = keys->listSize;
    entry -= sizeof(uint32_t);
    top -= blockSize;
    keys->top = top;
    end -= sizeof(uint32_t);
    keys->listSize = static_cast<uint16_t>(listSize + 0xFFFF);
  }
  liveSessionInstUpdateCurrent(1);
  return 0;
}
DETIP_NATIVE(sub_82239AF8, liveSessionInstLeaveSession);

// liveSessionInstCountPresenceSessions() (name proposed): how many instances use presence (session flag 2).
uint32_t liveSessionInstCountPresenceSessions() {
  uint32_t count = 0;
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    const liveSessionInst_s* inst = liveSessionGetWorkspace()->instances[key];
    if (inst != nullptr && ((inst->createdFlags | inst->flags) & 2)) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_82239C68, liveSessionInstCountPresenceSessions);

// liveSessionInstGetMatchmakingSession() (name proposed): the first instance that uses matchmaking (session flag 8),
// or null.
liveSessionInst_s* liveSessionInstGetMatchmakingSession() {
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    liveSessionInst_s* inst = liveSessionGetWorkspace()->instances[key];
    if (inst != nullptr && ((inst->createdFlags | inst->flags) & 8)) {
      return liveSessionGetWorkspace()->instances[key];
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82239CC8, liveSessionInstGetMatchmakingSession);

// liveSessionInstCanBeJoined(inst): whether others may join: a multiplayer game open for joining, its connection not
// lost, its group not full, and the game's canBeJoinedFn (when there is one) agreeing.
uint32_t liveSessionInstCanBeJoined(liveSessionInst_s* inst) {
  if (inst == nullptr || inst->isMultiplayerGame == 0 || inst->lostConnection != 0 || inst->openForJoining == 0 || inst->group.addCount == 4) {
    return 0;
  }
  const liveSessionCanBeJoinedFunc canBeJoined = liveSessionGetWorkspace()->canBeJoinedFn;
  if (canBeJoined == nullptr) {
    return 1;
  }
  return canBeJoined(inst);
}
DETIP_NATIVE(sub_82239D90, liveSessionInstCanBeJoined);

// liveSessionInstSwapPublicForPrivate(sessionKey): one private slot more and one public slot less, the slot
// allocation marked dirty and the update timer restarted.
void liveSessionInstSwapPublicForPrivate(uint32_t sessionKey) {
  liveSessionInst_s* inst = SessionInst(sessionKey);
  const uint32_t publicSlots = inst->publicSlots;
  const uint32_t privateSlots = inst->privateSlots;
  inst->slotAllocationDirty = 1;
  inst->publicSlots = publicSlots - 1;
  inst->privateSlots = privateSlots + 1;
  inst->updateTimer = 0.0f;
}
DETIP_NATIVE(sub_82239DF8, liveSessionInstSwapPublicForPrivate);

// liveSessionInstCanStartSession(userIndex, network) (name proposed, from the beta): 0 when the user may start a
// session on the network: the online service needs users, the module signed on and the user signed in to it; system
// link needs users. Otherwise the reason.
uint32_t liveSessionInstCanStartSession(uint32_t userIndex, uint32_t network) {
  if (static_cast<int32_t>(userIndex) == -1) {
    return kErrorNoUser;
  }
  const meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  if (network == kNetworkLive) {
    if (group->numUsers == 0) {
      return kErrorNoUsers;
    }
    if (liveMainGetWorkspace()->state != kMainStateSignedOn) {
      return kErrorNotSignedOn;
    }
    const liveUserInst_s& user = group->users[userIndex];
    if (user.set == 0 || user.state != kUserStateActiveLive) {
      return kErrorUserNotLive;
    }
    return 0;
  }
  if (network == kNetworkSystemLink && group->numUsers == 0) {
    return kErrorNoUsers;
  }
  return 0;
}
DETIP_NATIVE(sub_82239E58, liveSessionInstCanStartSession);

// liveSessionInstIsActive(sessionKey): whether the key's instance is active or activating.
int32_t liveSessionInstIsActive(uint32_t sessionKey) {
  const liveSessionInst_s* inst = SessionInst(sessionKey);
  if (inst == nullptr) {
    return 0;
  }
  const int32_t state = State(inst);
  return state == kInstStateActive || state == kInstStateActivating ? 1 : 0;
}
DETIP_NATIVE(sub_82239F10, liveSessionInstIsActive);

// liveSessionInstIsInLobby(sessionKey): whether the key's instance is in the lobby.
uint32_t liveSessionInstIsInLobby(uint32_t sessionKey) {
  if (SessionInst(sessionKey) == nullptr) {
    return 0;
  }
  return State(SessionInst(sessionKey)) == kInstStateLobby ? 1u : 0u;
}
DETIP_NATIVE(sub_82239F70, liveSessionInstIsInLobby);

// liveSessionInstIsActiveOrInLobbyByKey(sessionKey) (name proposed): whether the key's instance is in the lobby,
// activating or active.
int32_t liveSessionInstIsActiveOrInLobbyByKey(uint32_t sessionKey) {
  const liveSessionInst_s* inst = SessionInst(sessionKey);
  if (inst == nullptr) {
    return 0;
  }
  return IsConnected(inst) ? 1 : 0;
}
DETIP_NATIVE(sub_82239FF0, liveSessionInstIsActiveOrInLobbyByKey);

// liveSessionInstIsInactive(sessionKey): whether there is no instance for the key or it is inactive.
uint32_t liveSessionInstIsInactive(uint32_t sessionKey) {
  if (SessionInst(sessionKey) == nullptr) {
    return 1;
  }
  return State(SessionInst(sessionKey)) == kInstStateInactive ? 1u : 0u;
}
DETIP_NATIVE(sub_8223A058, liveSessionInstIsInactive);

// liveSessionInstIsMultiplayerGame(sessionKey): whether the key's instance is a multiplayer game.
int32_t liveSessionInstIsMultiplayerGame(uint32_t sessionKey) {
  if (SessionInst(sessionKey) == nullptr) {
    return 0;
  }
  return SessionInst(sessionKey)->isMultiplayerGame;
}
DETIP_NATIVE(sub_8223A0D0, liveSessionInstIsMultiplayerGame);

// liveSessionGetNatType() (name proposed): the service's NAT type as 0 open, 1 moderate, 2 strict.
int32_t liveSessionGetNatType() {
  const int32_t nat = platform::online::GetNatType();
  if (nat == 1) {
    return 0;
  }
  if (nat == 2) {
    return 1;
  }
  return 2;
}
DETIP_NATIVE(sub_8223A430, liveSessionGetNatType);

// meLiveSessionInviteAccepted(notification): the user's invite slot marked accepted and filled with the invite's
// info, then the game's inviteAcceptedFn called with the user.
void meLiveSessionInviteAccepted(const game::gameNotifyData_s* notification) {
  const uint32_t userIndex = notification->data;
  liveSessionInvite_s& invite = liveSessionGetWorkspace()->invites[userIndex];
  invite.accepted = 1;
  platform::online::InviteGetAcceptedInfo(userIndex, invite.info);
  liveSessionGetWorkspace()->inviteAcceptedFn(userIndex);
}
DETIP_NATIVE(sub_8223A490, meLiveSessionInviteAccepted);

// liveSessionInstUpdateCurrent(restartSearch) (name proposed): the current instance becomes the one of the last key
// in use (none without keys), the object sync follows, and the QoS listen is restarted in a lobby or active session
// when asked.
void liveSessionInstUpdateCurrent(uint32_t restartSearch) {
  liveSessionWorkspace_s* sessions = liveSessionGetWorkspace();
  ds::dsList2_s* keys = &sessions->keys;
  liveSessionInst_s* current = nullptr;
  uint32_t any = 0;
  if (keys->top != keys->base) {
    any = 1;
    const uint32_t key = *reinterpret_cast<const uint32_t*>(keys->top - keys->blockSize);
    current = SessionInst(key);
  }
  sessions->current = current;
  meLiveSessionObjSyncSetMode(any);
  liveSessionInst_s* inst = sessions->current;
  if (inst == nullptr) {
    return;
  }
  if (IsConnected(inst) && restartSearch != 0) {
    liveSearchInstLiveStartQosListen();
  }
}
DETIP_NATIVE(sub_8223A4F8, liveSessionInstUpdateCurrent);

// liveSessionGetCurrentKey() (name proposed): the current session's key (its low byte), 100 when there is none.
uint32_t liveSessionGetCurrentKey() {
  return CurrentKey();
}
DETIP_NATIVE(sub_82239C40, liveSessionGetCurrentKey);

// liveSessionInstIsActiveOrInLobby(): whether any session instance of a key in use is in state 2, 3 or 4.
int32_t liveSessionInstIsActiveOrInLobby() {
  const ds::dsList2_s* keys = &liveSessionGetWorkspace()->keys;
  for (const uint8_t* entry = keys->base; entry < keys->top; entry += sizeof(uint32_t)) {
    const liveSessionInst_s* inst = SessionInst(*reinterpret_cast<const uint32_t*>(entry));
    if (inst == nullptr) {
      continue;
    }
    const int32_t state = inst->mode;
    if (state == 2 || state == 4 || state == 3) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82239D28, liveSessionInstIsActiveOrInLobby);

}  // namespace detip::native::live

namespace detip::native::anim {

// animMixerLinkStreamStats(mixer, table) (name proposed; the source map files it under live_session_inst, it is anim
// code): each stream with a name gets the table entry whose animation aid matches its name's (the stats aid of the
// name copied), left as it was when none matches.
void animMixerLinkStreamStats(animMixer_s* mixer, animTable_s* table) {
  constexpr uint32_t kNameSize = 128;
  const int32_t count = mixer->numStreams;
  for (int32_t i = 0; i < count; ++i) {
    animMixerStreamUnit_s* stream = &mixer->streamUnits[i];
    const char* streamName = "";
    if (stream->anCtrl) {
      streamName = animMixerGetStreamAnimationName(stream);
      if (streamName == nullptr) {
        continue;
      }
    }
    if (streamName[0] == 0) {
      continue;
    }
    char name[kNameSize] = {};
    uint8_t aid[8] = {};
    libcmt::strncpy_s(name, kNameSize, streamName, kNameSize - 1);
    asset::statsCommonGetStatsAidFromTag(name, aid);
    const int32_t entries = table->numEntries;
    const animTableEntry_s* first = table->entries;
    for (int32_t j = 0; j < entries; ++j) {
      const animTableEntry_s* entry = &first[j];
      if (std::memcmp(entry->animName, aid, sizeof(aid)) == 0) {
        if (entry != nullptr) {
          mixer->streamUnits[i].dataPtr = entry;
        }
        break;
      }
    }
  }
}
DETIP_NATIVE(sub_821C1FC8, animMixerLinkStreamStats);

}  // namespace detip::native::anim
