#pragma once

// live, native: the Xbox Live and system link code (stage 1 game/live), each function marked with its guest symbol
// where it is defined. The console's services it reaches are in live_online_pending.h, the other modules' functions in
// live_pending.h.

#include <cstdint>

#include "game/live/live_types.h"

namespace detip::native::obj {
struct objInst_s;
struct gameIdComplete_s;
}

namespace detip::native::game {
struct gameNotifyData_s;
}

namespace detip::native::live {

// ---------------------------------------------------------------------------------------------------------------------
// The module's workspaces (live_workspace.cpp): native allocations made on first use, standing for the guest globals
// noted at each type.
// ---------------------------------------------------------------------------------------------------------------------

liveMainWorkspace_s* liveMainGetWorkspace();
const liveMainSubProcessesTable_s* liveMainGetSubProcesses();
int32_t* liveMainGetThreadRunning();
meLiveUserGroup_s* liveUserGroupGetWorkspace();
meLiveSystemLinkInst_s* liveSystemLinkGetWorkspace();
liveMsgsWorkspace_s* liveMsgsGetWorkspace();
net::netPackInst_s* liveMsgsGetPack();
ds::dsList2_s* liveMsgsGetDataBuffers();
liveNetworkAddress_s* liveMsgsGetDefaultAddress();
uint8_t* liveMsgsGetReceiveBuffer();
liveMsgsStorageInst_s* liveMsgsStorageGetWorkspace();
liveMsgsOutboxInst_s* liveMsgsOutboxGetWorkspace();
liveMsgsInboxInst_s* liveMsgsInboxGetWorkspace();
liveMsgsPostofficeInst_s* liveMsgsPostofficeGetWorkspace();
liveSessionWorkspace_s* liveSessionGetWorkspace();
liveSessionUsers_s* liveSessionUsersGetWorkspace();
ds::dsList2_s* liveSessionGetTimedUnits();
liveVoiceWorkspace_s* liveVoiceGetWorkspace();
liveVoiceManagerWorkspace_s* liveVoiceManagerGetWorkspace();
liveSearchInst_s* liveSearchGetWorkspace();
// The search (the instance the UI reads, its workspace) and its state (+4: 0 none, 1 searching, 2 complete), which the
// original reads inline.
liveSearchInst_s* liveSearchGetInst();
int32_t liveSearchInstGetState();
// The search's network (+8: 1 Live, 2 system link), the word its parse callbacks get as their owner (+0: the quick
// search sets its procedure, 4; no callback reads it) and the users it searches for (+0xE84: the competition lobby's
// places), as the competition's searches set them inline.
void liveSearchInstSetNetwork(liveSearchInst_s* search, uint32_t network);
void liveSearchInstSetContext(liveSearchInst_s* search, uint32_t context);
void liveSearchInstSetNumUsers(uint32_t users);
// The search's results: the first (null for none), their count, and the one after a result (null after the last).
liveSearchResultsUnit_s* liveSearchResultsGetFirst();
int32_t* liveSearchResultsGetCount();
liveSearchResultsUnit_s* liveSearchResultsUnitGetNext(const liveSearchResultsUnit_s* node);
// The System Link search started (the frontend's search list): no one's search, over System Link, its message saying
// the searcher is in no session.
void liveSearchInstSystemLinkStart();
liveSearchResults_s* liveSearchGetResults();
liveSearchLive_s* liveSearchGetLive();
liveSearchSystemLink_s* liveSearchGetSystemLink();
ds::dsList2_s* liveInviteGetList();  // the invites in flight (0x82C495D4), liveInviteUnit_s blocks
ds::dsLinkedListNode_s* liveQosGetList();
ds::dsLinkedListNode_s* liveSupportRequestGetList();
liveObjSyncWorkspace_s* liveObjSyncGetWorkspace();
uint32_t* liveVoiceGetProcessingModes();  // the voice engine's processing mode words (0x83E9C584): two local, one remote

// The size of the session user the users' list holds (stage 1's 56232).
inline constexpr uint32_t kSessionUserSize = sizeof(liveSessionUser_s);

// live_main.cpp, live_main/live_main_thread.cpp, live_mem.cpp
int32_t liveMainInit(const liveMainParams_s* params);
int32_t liveMainTick(int32_t canTick);
int32_t liveMainTickPostScene(int32_t canTick);
int32_t liveMainExecuteSubProcesses(uint32_t exePoint, const liveMainParams_s* params);
int32_t liveMainInitCoreSystems(const liveMainParams_s* params);
int32_t liveMainReleaseCoreSystems();
int32_t meSetModeLiveMain(uint32_t mode);
void meLiveMainConnectionNotify(const game::gameNotifyData_s* notification);
void liveMainThreadSuperFunctionJobby(void* data);
int32_t liveMainThreadTick();
void liveMainThreadMsgCheckPostbox(void* scene);
void* liveMemAlloc(uint32_t size);
void liveMemFree(void* block);

// live_network/
void liveNetworkAddressInit(Ptr<liveNetworkAddress_s>* addressPtr);
int32_t liveNetworkAddressAreEqual(const liveNetworkAddress_s* a, const liveNetworkAddress_s* b);
int32_t liveNetworkAddressSetAddressFromXboxAddress(liveNetworkAddress_s* address, uint32_t a, uint32_t b, const platform::online::XnAddr_s* xnaddr, uint32_t sessionKey);
int32_t liveNetworkNonceAreEqual(const uint8_t* a, const uint8_t* b);
int32_t liveNetworkSocketInit(liveNetworkSocket_s* socket, uint32_t type, uint32_t a);
int32_t liveNetworkSocketSelect(const liveNetworkSocket_s* socket, int32_t* readable);

// live_qos_inst.cpp
int32_t liveNetworkSocketSendTo(const liveNetworkSocket_s* socket, const liveNetworkAddress_s* address, const uint8_t* data, uint32_t size);
void liveQosInstInit(liveQosInst_s* qos, uint32_t type, uint32_t a, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey);
void liveQosInstRelease(liveQosInst_s* qos);
void meLiveQosSetupForResults(liveQosInst_s* qos);
void meLiveQosSetupForSession(liveQosInst_s* qos, liveSessionInst_s* inst);
void meLiveQosSetupForSingle(liveQosInst_s* qos, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey);
void meLiveQosSetupMemAlloc(liveQosInst_s* qos, uint32_t count);
int32_t liveQosRelease();

// live_systemlink.cpp
int32_t liveSystemLinkInit(const liveMainParams_s* params);
int32_t liveSystemLinkTick();
void meSetModeLiveSystemLink(uint32_t mode);

// live_msgs.cpp, live_msgs/
int32_t liveMsgsInit(const liveMainParams_s* params);
uint32_t liveMsgsCompareSequence(uint32_t last, uint32_t sequence);
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);  // inlined by the original (live_support.h ReleaseDataBuffer)
uint32_t liveMsgsSizeInBits(uint32_t msgId);  // the data bits of a message id, as the original inlines it
liveMsgsStorage_s* liveMsgsInstQueueForAddress(ds::dsLinkedListNode_s* list, const uint8_t* src, uint32_t sizeInBits, uint32_t srcBit, const liveNetworkAddress_s* address, uint32_t a, uint32_t b);
uint32_t liveMsgsInstPack(uint8_t* dst, uint32_t msgId, uint32_t sequence, uint32_t properties, uint32_t from, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t bitOffset);
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);
uint32_t liveMsgsInstGetPredictedSize(uint32_t msgId, uint32_t extraBits);
uint32_t liveMsgsInstAreEqual(const uint8_t* a, uint32_t aOffset, const uint8_t* b);
int32_t liveMsgsStorageInit(const liveMainParams_s* params);
liveMsgsStorage_s* liveMsgsStorageGetFromStorage(uint32_t a);
void liveMsgsStorageReturnToStorage(liveMsgsStorage_s* storage);
liveMsgsStorage_s* liveMsgsStorageAddData(liveMsgsStorage_s* list, uint32_t a, const uint8_t* src, uint32_t sizeInBits, uint32_t srcBit, const liveNetworkAddress_s* address, uint32_t b, uint32_t c);
void liveMsgsStorageSendToGroup(liveMsgsStorage_s* list, liveSessionInst_s* group, uint32_t a, uint32_t b, uint32_t unused, uint32_t d, uint32_t e);
void liveMsgsStorageClearIndividualsBuffer(liveMsgsStorage_s* storage);
void meLiveMsgsStorageCreateMoreStorage(int32_t count);
uint32_t meLiveMsgsStoragePassesSuitabilityTests(liveMsgsStorage_s* storage, uint32_t a, const liveNetworkAddress_s* address, uint32_t sizeInBits, uint32_t properties);
liveMsgsStorage_s* meLiveMsgsStorageGetSuitableStorage(liveMsgsStorage_s* list, uint32_t a, const liveNetworkAddress_s* address, uint32_t sizeInBits, uint32_t properties, uint32_t b);
liveMsgsStorage_s* meLiveMsgsStorageGetFromStorage(uint32_t a);
int32_t liveMsgsPostofficeInit(const liveMainParams_s* params);
int32_t liveMsgsPostofficeRelease();
int32_t liveMsgsPostofficeTickInbox();
int32_t liveMsgsPostofficeTickOutbox();
int32_t liveMessagePostofficeTickThread(float* wait);
int32_t liveMsgsOutboxTick();
uint32_t liveMsgsOutboxSendEx(Ptr<liveMsgsStorage_s>* storagePtr, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveNetworkAddress_s* address, uint32_t a, int32_t lock, int32_t terminate, uint32_t d);
void liveMsgsOutboxResendFromAck(const liveMsgsStorage_s* storage);
void liveMsgsOutboxRequestPing(liveSessionUser_s* owner);
int32_t liveMsgsOutboxCanSendThisFrame();
void meLiveMsgsOutboxTickChannel(uint32_t channel);
liveMsgsStorage_s* meLiveMsgsOutboxGetSuitableStorage(uint32_t channel, uint32_t sizeInBits, const liveNetworkAddress_s* address, liveMsgsStorage_s* storage, uint32_t properties, uint32_t a);
void meLiveMsgsOutboxTerminatePacket(liveMsgsStorage_s* storage, uint32_t from, uint32_t channel, const liveNetworkAddress_s* address, const uint8_t* src, uint32_t srcBits, uint32_t ack, uint32_t newSequence);
float meLiveMsgsOutboxGetIntervalTimer();
uint32_t meLiveMsgsOutboxGetNewSeqNumber(uint32_t msgId, liveSessionUser_s* user, const liveNetworkAddress_s* address);
int32_t liveMsgsInboxTick();
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context);
void liveMsgsInboxUnregisterHandler(uint32_t id);
uint32_t meLiveMsgsInboxHandleGeneralMessage(uint32_t channel, const uint8_t* data, uint32_t bits, uint32_t* totalBits, uint32_t* bit, int32_t* msgBits, const uint8_t** voice, uint32_t* end, uint32_t* rest);
uint32_t liveMsgsInboxProcessReceivedData(uint32_t channel, const uint8_t* data, uint32_t size, const liveNetworkAddress_s* address, uint32_t a);
uint32_t meLiveMsgsInboxProcessPacket(uint32_t channel, const uint8_t* data, uint32_t bits, const liveNetworkAddress_s* address, uint32_t a);
void meLiveMsgsInboxTickChannel(uint32_t channel);
uint32_t meLiveMsgsInboxCanProcess(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t meLiveMsgsInboxCanProcessPacket(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t meLiveMsgsInboxCanProcessPing(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t meLiveMsgsInboxCheckForRecentDuplicates(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t meLiveMsgsInboxCheckForDuplicates(liveSessionUser_s* user, uint32_t id, uint32_t sequence, uint32_t channel);
uint32_t meLiveMsgsInboxCheckForNewerMessage(uint32_t sequence, uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t meLiveMsgsInboxAllowHandlerToProcessMsg(liveSessionUser_s* user, uint32_t channel, uint32_t id, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, const uint8_t** voice, float* retry);
uint32_t meLiveMsgsInboxCanHandleSequenceNumber(liveSessionUser_s* user, uint32_t sequence, uint32_t properties, uint32_t channel, const uint8_t* data, uint32_t bit);
uint32_t meLiveMsgsInboxTickThreadChannel(uint32_t channel);
void meLiveMsgsInboxHandlePingRTT(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void meLiveMsgsInboxHandlePingFollowup(uint32_t bits);
void meLiveMsgsInboxHandleSendReceipt(uint32_t channel, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t meLiveMsgsInboxStoreSequenceInformation(liveSessionUser_s* user, uint32_t bits, uint32_t id, uint32_t sequence, uint32_t properties, uint32_t msgBits, uint32_t channel, const uint8_t* data, uint32_t bit, const uint8_t** voice, const liveNetworkAddress_s* address, uint32_t a, uint32_t b);
void liveMsgsAcksTick();
void liveMsgsAcksProcessRequest(uint32_t channel, liveMsgsStorage_s* storage);
void liveMsgsAcksRemoveAcksForPlayer(const liveNetworkAddress_s* address);
void liveMsgsAcksUpdatePacketsSent(const liveNetworkAddress_s* address, uint32_t sequence);
liveMsgsStorage_s* meLiveMsgsAcksFindReceipt(uint32_t sequence, const liveNetworkAddress_s* address, uint32_t a);
liveMsgsStorage_s* meLiveMsgsAcksRequestSetupNewStorageUnit(liveMsgsStorage_s* storage, liveMsgsStorage_s* previous);

// live_user/
int32_t liveUserGroupInit(const liveMainParams_s* params);
int32_t liveUserGroupRelease();
int32_t liveUserGroupTick();
void meLiveUserGroupAddUser(uint32_t user, const char16_t* name);
void meLiveUserGroupRemoveUser(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
uint32_t liveUserGroupGetDefaultUsersSessionKey(uint32_t sessionKey);
int32_t liveUserGroupIsDefaultUserInSession(uint32_t sessionKey);
int32_t liveUserGroupGetDefaultUsersState();
int32_t liveUserGroupIsDefaultUserSignedInLive();
uint32_t liveUserGroupGetSignedInMask(uint32_t group);
void meLiveUserGroupClear();
int32_t liveUserGroupIsUserSet(uint32_t user);
uint64_t liveUserGroupGetUserId(uint32_t user);
int32_t liveGetLocalUserGroup();
void meLiveUserNewUserCallback(const game::gameNotifyData_s* data);
void meLiveUserAssessUsers();
int32_t liveUserInstUpdateState(liveUserInst_s* user);
void meClearUser(liveUserInst_s* user);
int32_t liveUserPrivilegeCanCommunicate(uint32_t user);
int32_t liveUserPrivilegeCanViewUserCreateContent(uint32_t user);

// live_friends/, live_invite.cpp
void liveFriendsListInit(liveFriendsList_s** out, uint32_t user, uint32_t properties);
void liveFriendsListRelease(liveFriendsList_s* list);
void liveFriendsListSetup(liveFriendsList_s* list, uint32_t user, uint32_t properties);
int32_t liveFriendsListTick(liveFriendsList_s* list);
void meLiveFriendsListSetMode(liveFriendsList_s* list, uint32_t mode);
void meLiveFriendsListAddYourself(liveFriendsList_s* list);
void meLiveFriendsListPrune(liveFriendsList_s* list);
int32_t liveFriendsListAreUsersFriends(uint32_t user, uint64_t xuid);
uint32_t liveFriendsListGetCount(const liveFriendsList_s* list);
liveFriendsList_s* liveFriendsListAllocate();
int32_t liveFriendsListGetState(const liveFriendsList_s* list);
uint64_t liveFriendsListGetXuid(const liveFriendsList_s* list, uint32_t index);
const char* liveFriendsListGetName(const liveFriendsList_s* list, uint32_t index);
uint32_t liveHresultConvertToLocal(uint32_t hr);
uint32_t meLiveInviteUnitTick(liveInviteUnit_s* unit);
void meSetInviteMode(liveInviteUnit_s* unit);

// live_search/
int32_t liveSearchInstInit(const liveMainParams_s* params);
int32_t liveSearchRelease();
int32_t liveSearchTick();
void liveSearchInstEnd();
int32_t liveSearchInstLiveStartQosListen();
int32_t liveSearchInstLiveBegin(liveSearchInst_s* search, uint32_t procedure, uint32_t numProperties, const platform::online::UserProperty_s* properties, uint32_t numContexts, const platform::online::UserContext_s* contexts);
int32_t liveSearchInstLiveSetMode(liveSearchInst_s* search, uint32_t mode);
void meLiveSearchInstLiveCleanup(liveSearchInst_s* search);
int32_t liveSearchInstSystemLinkTickSearch(liveSearchInst_s* search);
int32_t liveSearchInstSystemLinkSetMode(liveSearchInst_s* search, uint32_t mode);
uint32_t meLiveSearchInstSystemLinkMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
void meLiveSearchInstSystemLinkClearList();
void meLiveSearchInstSystemLinkCleanup(liveSearchInst_s* search);
void meLiveSearchInstSystemLinkSendSearchMessage();
void liveSearchResultsRelease();
void liveSearchResultsAddResult(const platform::online::SessionSearchResult_s* result, const void* data, uint32_t dataSize);
platform::online::UserData_s* liveSearchResultGetProperty(const platform::online::SessionSearchResult_s* result, uint32_t id);
void liveSearchResultsTickUnits();
void liveSearchResultsUnitInit(Ptr<liveSearchResultsUnit_s>* unitPtr, uint32_t dataSize);
void liveSearchResultsUnitRelease(liveSearchResultsUnit_s* unit);
void liveSearchResultsUnitSetup(liveSearchResultsUnit_s* unit, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey, const void* data, uint32_t a);

// live_support/
uint32_t liveSupportRequest_meTick(liveSupportRequest_s* request);
void liveSupportRequestReleaseAll();
int32_t liveSupportRequestTick();
void liveSupportRequestRelease(liveSupportRequest_s* request);
void meLiveSupportRequestSetMode(liveSupportRequest_s* request, uint32_t mode);
liveSupportRequest_s* liveSupportRequestCreate(uint32_t a, uint32_t value, uint32_t user, uint32_t b, const void* data, uint32_t size);
void liveSupportStringVerifyInitData(liveSupportStringVerify_s* verify, uint32_t count);
void liveSupportStringVerifyReleaseData(liveSupportStringVerify_s* verify);
uint32_t liveSupportStringVerifyAddString(liveSupportStringVerify_s* verify, const char16_t* text);
uint32_t liveSupportStringVerifyHasFinishedProcessing(liveSupportStringVerify_s* verify, uint32_t* done);
uint32_t meExecuteStringVerify(liveSupportStringVerify_s* verify);

// live_session/live_session_key.cpp
uint32_t liveSessionGroupUserIsActive(uint32_t sessionKey, uint32_t userKey);
liveSessionUser_s* liveSessionGroupGetUser(uint32_t sessionKey, uint32_t userKey);
int32_t liveSessionGroupUserIsSet(uint32_t sessionKey, uint32_t userKey);
uint32_t liveSessionGroupUserIsLocal(uint32_t sessionKey, uint32_t userKey);
uint64_t liveSessionGroupUserGetId(uint32_t sessionKey, uint32_t userKey);
const char16_t* liveSessionGroupUserGetTag(uint32_t sessionKey, uint32_t userKey);
int32_t liveSessionGroupAreAllUsersAddedByAll(uint32_t sessionKey);

// live_session/live_session_user.cpp
void liveSessionUserTickAll();
void liveSessionUserHeardFrom(liveSessionUser_s* user);
uint32_t liveSessionUserIsId(const liveSessionUser_s* user, const uint64_t* id);
uint32_t liveSessionUserHasAddress(const liveSessionUser_s* user, uint32_t sessionKey, const liveNetworkAddress_s* address);
uint32_t liveSessionUserIsInSession(const liveSessionUser_s* user, uint32_t sessionKey);
void liveSessionUserClear();
void liveSessionUserAddSample(liveSessionUserStats_s* stats, float sample);
void liveSessionUserAdd(liveSessionUser_s* user, uint32_t flags, uint32_t sessionKey, const platform::online::XnAddr_s* xboxAddress, uint32_t memberKey);
liveSessionUser_s* liveSessionUserAlloc();
void liveSessionUserRecount();

// live_session/live_session_group.cpp, live_session_group/live_session_group_send.cpp
uint32_t liveSessionUserUpdateQuality(liveSessionUser_s* user);
liveSessionUser_s* liveSessionUserCreate(uint32_t flags, const uint64_t* id, const char16_t* name, uint32_t valueA, const platform::online::XnAddr_s* a, uint32_t key, uint32_t b, uint32_t slot, uint32_t valueB);
uint32_t meLiveSessionGroupClear(liveSessionUser_s* user, uint32_t key);
void liveSessionGroupRefreshAllAddedPlayers(liveSessionGroup_s* group);
uint32_t liveSessionGroupRemoveByKeyOrAddress(liveSessionGroup_s* group, uint32_t key, const liveNetworkAddress_s* address, uint32_t reason);
void liveSessionGroupRemoveAll(liveSessionGroup_s* group, uint32_t reason);
uint32_t liveSessionGroupGetSessionKeyFromAddress(liveSessionGroup_s* group, const liveNetworkAddress_s* address);
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);
platform::online::XnAddr_s* liveSessionGroupGetSessionEntry(liveSessionGroup_s* group, uint32_t key);
int32_t liveSessionGroupFindFreeSlotId(liveSessionGroup_s* group);
liveSessionUser_s* liveSessionEntryFindByKeyAndSlot(const uint64_t* id, uint32_t slot);
liveSessionUser_s* liveSessionEntryFindMember(const liveNetworkAddress_s* member, uint32_t key, liveSessionUser_s* after);
liveSessionUser_s* liveSessionEntryFindMemberInActiveSessions(const liveNetworkAddress_s* member, uint32_t unused, liveSessionUser_s* after);
void meLiveSessionGroupReevaluateRemoteUserTotal(liveSessionGroup_s* group);
uint32_t liveSessionGroupIsMemberHeldBy(liveSessionGroup_s* group, uint32_t member, uint32_t key);
uint32_t liveSessionGroupGetSessionKeyFromId(liveSessionGroup_s* group, uint64_t id);
uint32_t liveSessionGroupGetSessionKeyFromIdAndSlot(liveSessionGroup_s* group, uint64_t id, uint32_t slot);
void meLiveSessionGroupGenerateUniqueAddresses(liveSessionGroup_s* group);
void liveSessionGroupFillMemberInfo(uint32_t key, const liveSessionGroupSlot_s* slot, uint8_t* info);
void liveSessionGroupSendMemberInfo(liveSessionGroup_s* group, const liveSessionGroupSlot_s* slot, uint32_t key);
uint32_t liveSessionGroupAdd(liveSessionGroup_s* group, uint32_t key, uint32_t flags, const uint64_t* xuid, const char16_t* gamertag, uint32_t userIndex, uint32_t slotUser, const platform::online::XnAddr_s* xnaddr, uint32_t wait, uint32_t unused9, uint32_t privateSlot, const liveNetworkAddress_s* unused11, uint32_t nat);
uint32_t liveSessionGroupRemove(liveSessionGroup_s* group, uint32_t key, uint32_t reason);
void liveSessionGroupHandleMemberList(const uint8_t* info, const liveNetworkAddress_s* sender);
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits);
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* inst, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* inst, uint32_t memberKey, const liveNetworkAddress_s* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, uint32_t sendNow);
void meLiveSessionGroupCheckUserAddedByAll(liveSessionGroup_s* group, liveSessionGroupSlot_s* slot);

// live_session/live_session_hostmigrate.cpp
void liveSessionHostMigrateSetMode(liveSessionHostMigrate_s* migrate, uint32_t mode);
void meEnforceLeadership(liveSessionHostMigrate_s* migrate);
void meAskSomeoneElseToBeHost(liveSessionHostMigrate_s* migrate);
void meSetNewHost(liveSessionHostMigrate_s* migrate);
void meSetNewHostTick(liveSessionHostMigrate_s* migrate);
void meSendHostMigratedMessage(liveSessionHostMigrate_s* migrate);
uint32_t meHandleSetNewHost(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* migrate);

// live_session/live_session_inst.cpp, live_session_inst/
uint32_t liveSessionInstIsHostingInst(const liveSessionInst_s* inst);
uint32_t liveSessionInstIsClientInst(const liveSessionInst_s* inst);
liveSessionGroup_s* liveSessionInstGetGroup(uint32_t sessionKey);

// live_access.cpp: a session's member group (+0x0B0, read inline by the guest) and its members.
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionGroupIsConnected(const liveSessionGroup_s* group, int32_t member);
int32_t liveSessionGroupGetPlaying(const liveSessionGroup_s* group);
uint32_t liveSessionGroupGetInvited(const liveSessionGroup_s* group, int32_t member);
liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t member);
liveSessionInst_s* liveSessionGroupGetSession(const liveSessionGroup_s* group);
uint32_t liveSessionInstIsHosting(uint32_t sessionKey);
uint32_t liveSessionInstIsClient(uint32_t sessionKey);
uint32_t liveSessionInstIsUserLocal(uint32_t sessionKey, uint32_t userKey);
liveSessionInst_s* liveSessionsGetCurrentGroup();  // native only: the current session (g_liveSessionCurrent, read inline), null for none
int32_t liveSessionInstGetState(const liveSessionInst_s* session);  // native only: a session's state (+0x0C, read inline)
int32_t liveSessionInstInit(const liveMainParams_s* params);
int32_t liveSessionInstRelease();
int32_t liveSessionInstTick();
int32_t liveSessionInstPostTick();
uint32_t liveSessionInstJoinFromSearch(uint32_t network, uint32_t sessionKey, uint32_t result, uint32_t b, uint32_t c, uint32_t d, uint32_t e, void* startArg);
uint32_t liveSessionInstJoinFromInvite(uint32_t network, uint32_t sessionKey, uint32_t userIndex, uint32_t b, uint32_t c, uint32_t d, uint32_t e, void* startArg);
int32_t liveSessionInstLeaveSession(uint32_t sessionKey);
uint32_t liveSessionInstCountPresenceSessions();
liveSessionInst_s* liveSessionInstGetMatchmakingSession();
uint32_t liveSessionInstCanBeJoined(liveSessionInst_s* inst);
void liveSessionInstSwapPublicForPrivate(uint32_t sessionKey);
uint32_t liveSessionInstCanStartSession(uint32_t userIndex, uint32_t network);
int32_t liveSessionInstIsActive(uint32_t sessionKey);
uint32_t liveSessionInstIsInLobby(uint32_t sessionKey);
int32_t liveSessionInstIsActiveOrInLobbyByKey(uint32_t sessionKey);
uint32_t liveSessionInstIsInactive(uint32_t sessionKey);
int32_t liveSessionInstIsMultiplayerGame(uint32_t sessionKey);
int32_t liveSessionGetNatType();
void meLiveSessionInviteAccepted(const game::gameNotifyData_s* notification);
void liveSessionInstUpdateCurrent(uint32_t restartSearch);
uint32_t liveSessionGetCurrentKey();
int32_t liveSessionInstIsActiveOrInLobby();
void liveSessionInstBothSetModeBothShutdownDeleting(liveSessionInst_s* inst);
int32_t liveSessionInstLiveTick(liveSessionInst_s* inst);
int32_t liveSessionInstLiveSetMode(liveSessionInst_s* inst, uint32_t mode);
uint32_t meLiveSessionInstLiveCleanup(liveSessionInst_s* inst);
uint32_t meLiveSessionInstLiveProcessOverlap(platform::AsyncResult_s* overlapped, uint32_t* result);
int32_t meLiveSessionInstLiveStartSession(liveSessionInst_s* inst, uint32_t a, const uint32_t* params);
uint32_t liveSessionInstNetworkMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveSessionInstSessionMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveSessionInstHandleRemoveMembers(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void liveSessionInstHandleMemberFlags(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void liveSessionInstHandleMemberReady(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void liveSessionInstSendMemberReady();
void liveSessionInstSendMemberFlagA(uint32_t memberKey, uint32_t sessionKey, uint32_t on);
void liveSessionInstHandleMemberFlagA(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void liveSessionInstSendMemberFlagB(uint32_t memberKey, uint32_t sessionKey, uint32_t on);
void liveSessionInstHandleMemberFlagB(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void liveSessionInstHandlePingReply(const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
void liveSessionInstHandleQualityUpdate(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
uint32_t liveSessionInstHandleAnnounce(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address);
int32_t liveSessionInstSystemLinkTick(liveSessionInst_s* inst);
int32_t liveSessionInstSystemLinkSetMode(liveSessionInst_s* inst, uint32_t mode);
uint32_t liveSessionInstSystemLinkMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
void liveSessionInstCreate(Ptr<liveSessionInst_s>* slot, uint32_t key, uint32_t network);
int32_t liveSessionInstDelete(liveSessionInst_s* inst);
int32_t liveSessionInstTickInst(liveSessionInst_s* inst, uint32_t current);

// live_session/live_session_objsync.cpp
int32_t liveSessionObjSyncInit(const liveMainParams_s* params);
void liveSessionObjSyncPostTick();
void meLiveSessionObjSyncSetMode(uint32_t mode);
void meLiveSessionObjSyncClearStorage();
int32_t liveSessionObjSyncRequestSync(obj::objInst_s* inst, uint32_t how);
liveSessionUser_s* liveSessionObjSyncFindEntry(const uint64_t* xuid);
void liveSessionObjSyncAddId(const obj::gameIdComplete_s* id);
void meLiveSessionObjSyncClearStorageBuffer(liveObjSyncBuffer_s* buffer);
uint32_t meLiveSessionObjSyncNetSyncPackCreate(obj::objInst_s* inst, liveMsgsStorage_s* target);
uint32_t meLiveSessionObjSyncNetSyncPackDestroy(obj::objInst_s* inst, liveMsgsStorage_s* target);
uint32_t meLiveSessionObjSyncNetSyncPackUpdate(obj::objInst_s* inst, liveMsgsStorage_s* target);
uint32_t meLiveSessionObjSyncNetSyncPackId(obj::objInst_s* inst, liveMsgsStorage_s* target);
void meLiveSessionObjSyncResetBuffer(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request);
int32_t liveSessionObjSyncBufferRemoveObject(obj::objInst_s* object, liveObjSyncBuffer_s* buffer);
uint32_t meLiveSessionObjSyncRequestSyncInternal(obj::objInst_s* inst, liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request);
uint32_t liveSessionObjSyncUnpackUsingStaticBufferForExtraData(const uint8_t* buffer, uint32_t unused, uint8_t* extraBits, uint32_t* values);
int32_t liveSessionObjSyncIdListHas(const ds::dsList2_s* list, const obj::gameIdComplete_s* id);
void liveSessionObjSyncIdListAdd(ds::dsList2_s* list, const obj::gameIdComplete_s* id);
uint8_t* liveSessionObjSyncPackGetStorage(liveMsgsStorage_s* target, uint32_t size, uint32_t* offset);
uint32_t meLiveSessionObjSyncPackSync(obj::objInst_s* inst, liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request);
uint32_t meLiveSessionObjSyncCanSyncBaseTypes(obj::objInst_s* inst, uint32_t type);
uint32_t meLiveSessionObjSyncMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
void meLiveSessionObjSyncPostTickBuffer(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request, uint32_t target, const char* name);
void liveSessionObjSyncTickRequestList(ds::dsList2_s* list, uint32_t userKey);
void liveSessionObjSyncTickAnswerList(ds::dsList2_s* list, uint32_t memberKey);
uint32_t meLiveSessionObjSyncMessageHandlerData(uint32_t userKey, uint32_t msgId, const uint8_t* data, uint32_t flag, uint32_t count, uint32_t* offset);

// live_voice.cpp, live_voice/, the local talkers (stage 1 has them in live_user/live_user_privilege.cpp)
void liveVoiceRefreshRemoteTalkers();
void liveVoiceAddRemoteTalker(liveVoiceRemoteTalker_s* talker, liveSessionUser_s* user);
void liveVoiceRefreshRemoteTalkersAgain(const game::gameNotifyData_s* data);
void liveVoiceHandleVoiceMessage(platform::online::VoiceEngine_s* engine, const uint8_t* data, uint32_t bit, const uint8_t** voice);
int32_t liveVoiceInit(const liveMainParams_s* params);
int32_t meLiveVoiceShutdown();
uint32_t meLiveVoiceMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveVoiceManagerInit(const liveMainParams_s* params);
void liveVoiceSendVoiceData();
int32_t liveVoiceManagerUserCanTalk(uint32_t mode, uint32_t user);
void liveVoiceManagerSetSetting(const game::gameNotifyData_s* setting);
uint32_t liveVoiceManagerSetTalkerState(liveVoiceRemoteTalker_s* talker, platform::online::VoiceEngine_s* voice, uint32_t state);
uint32_t liveVoiceRemoteTalkerRemove(liveVoiceRemoteTalker_s* talker, platform::online::VoiceEngine_s* voice);
int32_t liveVoiceManagerTick();
uint32_t liveVoiceLocalTalkerAdd(liveVoiceLocalTalker_s* talker, liveSessionUser_s* member, uint32_t userIndex);
void liveVoiceRemoteTalkerRefreshMute(liveVoiceRemoteTalker_s* talker, uint32_t userIndex, platform::online::VoiceEngine_s* voice);
void liveVoiceRemoteTalkerSendMute(liveVoiceRemoteTalker_s* talker, uint32_t userIndex, uint32_t muted);
uint32_t liveVoiceLocalTalkerTick(liveVoiceLocalTalker_s* talker, uint32_t dataReadyFlags, platform::online::VoiceEngine_s* voice);
uint32_t liveVoiceLocalTalkerSetMode(liveVoiceLocalTalker_s* talker, platform::online::VoiceEngine_s* voice, uint32_t mode);
uint32_t liveVoiceLocalTalkerRemove(liveVoiceLocalTalker_s* talker, platform::online::VoiceEngine_s* voice);
uint32_t liveVoiceLocalTalkerPackVoiceData(uint32_t sessionKey, liveVoiceLocalTalker_s* talker, uint8_t* sizes, Ptr<uint8_t>* cursor, uint32_t* bits, uint8_t* packed);

}  // namespace detip::native::live

namespace detip::native::net {

// The live messages' header pack (live_workspace.cpp), the name the net sync callers use for liveMsgsGetPack.
netPackInst_s* liveMsgsInstGetHeaderPack();

}  // namespace detip::native::net
