// live_workspace, native: the live module's guest globals as native allocations, each made on first use and cleared as
// the guest's data starts (the addresses at each).

#include "core/native_alloc.h"
#include "game/live/live.h"

namespace detip::native::live {

namespace {

// The message module's statics from 0x83D3C88C on: the data buffers, the outbox, the inbox, the message pack, the post
// office, the store, the default address and the search results.
struct liveMsgsStatics_s {
  ds::dsList2_s dataBuffers;               // 0x83D3C88C
  liveMsgsOutboxInst_s outbox;             // 0x83D3C8EC
  liveMsgsInboxInst_s inbox;               // 0x83D3C930
  net::netPackInst_s pack;                 // 0x83D3C9B8
  liveMsgsPostofficeInst_s postoffice;     // 0x83D3C9C8
  liveMsgsStorageInst_s store;             // 0x83D3CA10
  liveNetworkAddress_s defaultAddress;     // 0x83D3CA28
  liveSearchResults_s searchResults;       // 0x83D3CA3C
  liveMsgsWorkspace_s workspace;           // 0x82C495E8
  uint8_t receiveBuffer[kStorageDataBytes];  // 0x83E9E7C0
};

liveMsgsStatics_s* MsgsStatics() {
  static liveMsgsStatics_s* const statics = New<liveMsgsStatics_s>();
  return statics;
}

// The session module's statics: the sessions, the timed units in front of them, the session users and the voice
// state.
struct liveSessionStatics_s {
  ds::dsList2_s timedUnits;               // 0x82C4A4B8
  liveVoiceWorkspace_s voice;             // 0x82C4A4CC
  liveSessionWorkspace_s sessions;        // 0x82C4A4D8
  liveSessionUsers_s users;               // 0x82C4ABF0
  ds::dsLinkedListNode_s supportRequests;  // 0x82C4AC3C
  meLiveSystemLinkInst_s systemLink;      // 0x82C4AC44
  meLiveUserGroup_s userGroup;            // 0x82C4AC70
};

liveSessionStatics_s* SessionStatics() {
  static liveSessionStatics_s* const statics = New<liveSessionStatics_s>();
  return statics;
}

// The search's statics: the QoS probes' list and the search.
struct liveSearchStatics_s {
  ds::dsLinkedListNode_s qosList;      // 0x82C495F0
  liveSearchLive_s live;               // 0x82C495F8
  liveSearchSystemLink_s systemLink;   // 0x82C49618
  liveSearchInst_s search;             // 0x82C49630
};

liveSearchStatics_s* SearchStatics() {
  static liveSearchStatics_s* const statics = New<liveSearchStatics_s>();
  return statics;
}

}  // namespace

liveMainWorkspace_s* liveMainGetWorkspace() {
  static liveMainWorkspace_s* const workspace = New<liveMainWorkspace_s>();  // 0x83D3C8A0
  return workspace;
}

int32_t* liveMainGetThreadRunning() {
  static int32_t running = 0;  // 0x83D3C888
  return &running;
}

meLiveUserGroup_s* liveUserGroupGetWorkspace() {
  return &SessionStatics()->userGroup;
}

meLiveSystemLinkInst_s* liveSystemLinkGetWorkspace() {
  return &SessionStatics()->systemLink;
}

liveMsgsWorkspace_s* liveMsgsGetWorkspace() {
  return &MsgsStatics()->workspace;
}

net::netPackInst_s* liveMsgsGetPack() {
  return &MsgsStatics()->pack;
}

ds::dsList2_s* liveMsgsGetDataBuffers() {
  return &MsgsStatics()->dataBuffers;
}

liveNetworkAddress_s* liveMsgsGetDefaultAddress() {
  return &MsgsStatics()->defaultAddress;
}

uint8_t* liveMsgsGetReceiveBuffer() {
  return MsgsStatics()->receiveBuffer;
}

liveMsgsStorageInst_s* liveMsgsStorageGetWorkspace() {
  return &MsgsStatics()->store;
}

liveMsgsOutboxInst_s* liveMsgsOutboxGetWorkspace() {
  return &MsgsStatics()->outbox;
}

liveMsgsInboxInst_s* liveMsgsInboxGetWorkspace() {
  return &MsgsStatics()->inbox;
}

liveMsgsPostofficeInst_s* liveMsgsPostofficeGetWorkspace() {
  return &MsgsStatics()->postoffice;
}

liveSessionWorkspace_s* liveSessionGetWorkspace() {
  return &SessionStatics()->sessions;
}

liveSessionUsers_s* liveSessionUsersGetWorkspace() {
  return &SessionStatics()->users;
}

ds::dsList2_s* liveSessionGetTimedUnits() {
  return &SessionStatics()->timedUnits;
}

liveVoiceWorkspace_s* liveVoiceGetWorkspace() {
  return &SessionStatics()->voice;
}

liveVoiceManagerWorkspace_s* liveVoiceManagerGetWorkspace() {
  static liveVoiceManagerWorkspace_s* const workspace = New<liveVoiceManagerWorkspace_s>();  // 0x83D3CA4C
  return workspace;
}

liveSearchInst_s* liveSearchGetWorkspace() {
  return &SearchStatics()->search;
}

liveSearchResults_s* liveSearchGetResults() {
  return &MsgsStatics()->searchResults;
}

liveSearchLive_s* liveSearchGetLive() {
  return &SearchStatics()->live;
}

liveSearchSystemLink_s* liveSearchGetSystemLink() {
  return &SearchStatics()->systemLink;
}

// The invites in flight: the game's live main init constructs the list (liveInviteInit, inlined there).
ds::dsList2_s* liveInviteGetList() {
  static ds::dsList2_s list{};  // 0x82C495D4
  return &list;
}

ds::dsLinkedListNode_s* liveQosGetList() {
  return &SearchStatics()->qosList;
}

// The guest's static initialisers (0x82B16400 and 0x82B16428) fill the words with the modes' create functions: voice
// chat and loopback for local talkers, voice chat for remote ones.
uint32_t* liveVoiceGetProcessingModes() {
  static uint32_t modes[3] = {platform::online::kVoiceModeChat, platform::online::kVoiceModeLoopback, platform::online::kVoiceModeChat};
  return modes;
}

liveObjSyncWorkspace_s* liveObjSyncGetWorkspace() {
  static liveObjSyncWorkspace_s* const workspace = New<liveObjSyncWorkspace_s>();  // 0x82C4A690
  return workspace;
}

ds::dsLinkedListNode_s* liveSupportRequestGetList() {
  return &SessionStatics()->supportRequests;
}

// liveMsgsGetPack() for the modules that name the pack's type after their own (net_pack_access.cpp).
net::netPackInst_s* liveMsgsGetHeaderPackInst() {
  return liveMsgsGetPack();
}

}  // namespace detip::native::live

namespace detip::native::platform::online {

net::netPackInst_s* liveMsgsInstGetHeaderPack() {
  return live::liveMsgsGetPack();
}

}  // namespace detip::native::platform::online

namespace detip::native::net {

// liveMsgsInstGetHeaderPack(): the live messages' header pack (the messages' block at 0x83D3C88C + 300, the guest's
// 0x83D3C9B8), under the name the net sync callers read it by.
netPackInst_s* liveMsgsInstGetHeaderPack() {
  return live::liveMsgsGetPack();
}

}  // namespace detip::native::net
