#pragma once

// live, native: the structures of the Xbox Live and system link code (stage 1 game/live/live_types.h and the offsets
// its files name): the local users, the friends list, the main workspace and its sub processes, the message storages,
// outbox, inbox and post office, the session users, groups and instances, the host migration, the search, the QoS
// probes and voice. Guest addresses are Ptr, guest function pointers Fn; under DETIP_NATIVE_POINTER_BITS == 32 each
// struct keeps the guest's layout, which the asserts check.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/live/live_string_verify_types.h"
#include "game/fs/fs_pending.h"
#include "game/live/live_online_pending.h"
#include "game/live/live_session_keys.h"
#include "game/net/net_types.h"
#include "game/thread/thread_types.h"

namespace detip::native::obj {
struct objInst_s;
}

namespace detip::native::live {

struct liveSessionInst_s;
struct liveSessionGroup_s;
struct liveSessionUser_s;

// The session keys (kSessionKeyNone, kSessionKeyCurrent, kSessionKeys) are in game/live/live_session_keys.h.

// liveUserState_e
inline constexpr int32_t kUserStateInactive = 0;
inline constexpr int32_t kUserStateActiveLocally = 1;
inline constexpr int32_t kUserStateActiveLive = 2;

inline constexpr uint32_t kErrorIoPending = 997;

// ---------------------------------------------------------------------------------------------------------------------
// Addresses
// ---------------------------------------------------------------------------------------------------------------------

// liveNetworkAddress_s: a socket address and whether it is set (20 bytes).
struct liveNetworkAddress_s {
  platform::online::SockAddr_s address;  // +0x00
  int32_t addressSet;                    // +0x10
};

// liveNetworkSocket_s: a socket, its type (0 UDP, 1 TCP, 2 VDP) and state.
struct liveNetworkSocket_s {
  platform::online::Socket socket;  // +0x00
  uint32_t type;                    // +0x04
  uint32_t state;                   // +0x08
};

// ---------------------------------------------------------------------------------------------------------------------
// Users and friends
// ---------------------------------------------------------------------------------------------------------------------

// liveUserInst_s: one local user of the user group (0x48 bytes).
struct liveUserInst_s {
  int32_t set;                      // +0x00 the slot holds a user
  int32_t guest;                    // +0x04 added by the game with a tag of its own rather than a signed in profile
  int32_t userIndex;                // +0x08 the controller, -1 for none
  char16_t tag[16];                 // +0x0C the gamertag
  uint8_t unknown_2C[4];            // +0x2C
  uint64_t userId;                  // +0x30 the XUID
  int32_t state;                    // +0x38 liveUserState_e
  int8_t sessionKey[kSessionKeys];  // +0x3C the user's key in each session instance, -1 for none
  uint8_t unknown_3E[2];            // +0x3E
  Ptr<liveSessionUser_s> member;    // +0x40 the session user it was added as
  uint8_t unknown_44[4];            // +0x44
};

// meLiveUserGroup_s: the local users (the guest's at 0x82C4AC70).
inline constexpr uint32_t kLocalUsers = 4;
struct meLiveUserGroup_s {
  Ptr<void> notifySignOn;            // +0x000 gameNotifyInst_s, set up by gameNotifyCallbackInit
  int32_t defaultUser;               // +0x004 -1 for none
  int32_t numUsers;                  // +0x008
  uint8_t unknown_0C[4];             // +0x00C
  liveUserInst_s users[kLocalUsers];  // +0x010
  int32_t set[kLocalUsers];          // +0x130 the user index is in use
  int32_t firstTickBodge;            // +0x140 the first tick has assessed the users
  float timer;                       // +0x144 seconds to the next assessment
};

// XONLINE_FRIEND: one friend (0xC4 bytes). The console packs it and the list to 4 bytes.
#pragma pack(push, 4)
struct liveFriend_s {
  uint64_t xuid;              // +0x00
  char gamertag[16];          // +0x08
  uint32_t friendState;       // +0x18 the top two bits mark a request not yet accepted
  uint8_t unknown_1C[0xA8];   // +0x1C
};

// liveFriendsListMode_e and liveFriendsListProperties_e
inline constexpr uint32_t kFriendsListModeNull = 0;
inline constexpr uint32_t kFriendsListModeProcessing = 1;
inline constexpr uint32_t kFriendsListModeComplete = 2;
inline constexpr uint32_t kFriendsListIncludeMyself = 1;
inline constexpr uint32_t kFriendsListCheckAbilityToPlayOnline = 2;
inline constexpr uint32_t kFriendsListCheckAbilityToCommunicate = 4;
inline constexpr uint32_t kFriendsListCheckAbilityToViewUserCreateContent = 8;
inline constexpr uint32_t kFriendsListOnlyKeepAcceptedFriends = 0x10;
inline constexpr uint32_t kFriendsListCheckDigitalObjects = 0x20;
inline constexpr uint32_t kFriendsListNoList = 0x40;  // retail only: complete at once, with no enumeration

// liveFriendsListInst_s: a friends list being read (0x4D8C bytes on the guest).
inline constexpr uint32_t kFriendsMax = 101;
struct liveFriendsListInst_s {
  uint32_t userIndex;                   // +0x00
  uint32_t numOfFriends;                // +0x04
  uint32_t mode;                        // +0x08 liveFriendsListMode_e
  uint32_t properties;                  // +0x0C liveFriendsListProperties_e
  uint32_t lastResult;                  // +0x10
  platform::Handle handle;              // +0x14 the enumerator
  platform::AsyncResult_s overlapped;   // +0x18
  uint32_t friendsSize;                 // +0x34 the buffer size the enumerator asks for
  liveFriend_s friends[kFriendsMax];    // +0x38 the user first, with IncludeMyself
};
#pragma pack(pop)
using liveFriendsList_s = liveFriendsListInst_s;

// liveInviteMode_e and liveInviteUnit_s: one invite in flight.
inline constexpr uint32_t kInviteModeNone = 0;
inline constexpr uint32_t kInviteModeSendInvite = 1;
inline constexpr uint32_t kInviteModeSentInvite = 2;
struct liveInviteUnit_s {
  uint32_t mode;                        // +0x00 liveInviteMode_e
  uint8_t unknown_04[4];                // +0x04
  uint64_t xuid;                        // +0x08 the friend invited
  Ptr<char16_t> message;                // +0x10 the invite's text, from glMemAlloc
  platform::AsyncResult_s overlapped;   // +0x14
};

// ---------------------------------------------------------------------------------------------------------------------
// The main workspace and its sub processes
// ---------------------------------------------------------------------------------------------------------------------

// The callbacks the game hands the live module in liveMainParams_s.
using liveMsgSizeFromDataFunc = uint32_t (*)(const uint8_t* data, uint32_t bit);
using liveMsgSizeFunc = uint32_t (*)(uint32_t msgId);
using liveSessionPropertiesFunc = void (*)(uint32_t a);
using liveSessionJoinabilityFunc = uint32_t (*)();
using liveSessionPackFunc = void (*)(uint8_t* buffer, uint32_t* bits);
using liveSessionCanBeJoinedFunc = uint32_t (*)(liveSessionInst_s* inst);
using liveSessionMemberAddedFunc = void (*)(liveSessionInst_s* inst, liveSessionGroup_s* group, uint32_t key, const char16_t* gamertag, uint32_t slotUser);
using liveSessionMemberRemovedFunc = void (*)(liveSessionInst_s* inst, uint32_t key, uint32_t reason);
using liveSessionInviteAcceptedFunc = void (*)(uint32_t userIndex);
using liveSearchParseFunc = void (*)(void* owner, const void* data, void* parsed);

// liveMainParams_s: what the game's gameLiveMainInit hands liveMainInit (0x48 bytes on the guest).
struct liveMainParams_s {
  uint32_t maxNumOfPlayers;                              // +0x00
  uint32_t maxNumOfMessages;                             // +0x04
  uint32_t logonNumber;                                  // +0x08 the main workspace's network
  Fn<liveMsgSizeFromDataFunc> getSizeFromData;           // +0x0C
  Fn<liveMsgSizeFunc> getSize;                           // +0x10
  Fn<liveSessionPropertiesFunc> setPropertiesAndContexts;  // +0x14 the session start callback
  Fn<liveSessionJoinabilityFunc> getJoinability;         // +0x18
  Fn<liveSessionPackFunc> packForSystemLink;             // +0x1C the system link search reply's data
  Fn<liveSessionCanBeJoinedFunc> canSetup;               // +0x20
  Fn<liveSessionMemberAddedFunc> memberLeft;             // +0x24 called on every member added (its guest name)
  Fn<liveSessionMemberRemovedFunc> removePlayer;         // +0x28
  Fn<liveSessionInviteAcceptedFunc> propertiesStart;     // +0x2C called with the user who accepted an invite
  uint32_t parseDataSize;                                // +0x30
  Fn<liveSearchParseFunc> parseSystemLinkData;           // +0x34
  Fn<liveSearchParseFunc> parseLiveData;                 // +0x38
  uint32_t voiceMaxLocalPlayers;                         // +0x3C
  uint32_t voiceMaxRemotePlayers;                        // +0x40
  uint32_t voiceMaxRemoteTalkers;                        // +0x44
};

// liveMainState_e
inline constexpr uint32_t kMainStateUnInitialised = 0;
inline constexpr uint32_t kMainStateReady = 1;
inline constexpr uint32_t kMainStateSignedOn = 2;

inline constexpr uint32_t kLiveMainSubProcesses = 13;

// liveMainWorkspace_s (the guest's at 0x83D3C8A0).
struct liveMainWorkspace_s {
  uint32_t state;                                // +0x00 liveMainState_e
  Ptr<void> connectionNotify;                    // +0x04 gameNotifyInst_s
  uint32_t network;                              // +0x08
  float logonTimer;                              // +0x0C the connection notify asks the scenes to sign in once it runs out
  int32_t initialised[kLiveMainSubProcesses];    // +0x10 by sub process
  uint32_t counter;                              // +0x44
  int32_t tickEnabled;                           // +0x48 what the caller of the tick passed, 1 between ticks
};

// liveMainSubProcessesTable_s: a sub process's functions (the guest's 13 at 0x820EBA48, constant data built natively).
using liveMainInitFunc = int32_t (*)(const liveMainParams_s* params);
using liveMainFunc = int32_t (*)();
using liveMainThreadFunc = int32_t (*)(float* wait);
struct liveMainSubProcessesTable_s {
  liveMainInitFunc initFn;
  liveMainFunc releaseFn;
  liveMainFunc logonFn;
  liveMainFunc logoffFn;
  liveMainFunc tickFn;
  liveMainFunc tickPostSceneFn;
  liveMainThreadFunc tickThreadFn;  // sets how long the thread may wait before ticking it again
  liveMainFunc drawFn;
};

// meLiveSystemLinkInst_s: the system link state (the guest's g_netLinkState at 0x82C4AC44).
struct meLiveSystemLinkInst_s {
  uint32_t mode;          // +0x00 0 never set, 1 no link, 2 linked
  uint8_t nonce[8];       // +0x04 liveNetworkNonce_s, drawn when the first mode is set
  uint32_t unknown_0C;    // +0x0C
};

// ---------------------------------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------------------------------

// liveMsgsStorageProperties_e and liveMsgsStorageAddProperties_e
inline constexpr uint32_t kStorageTerminated = 1;
inline constexpr uint32_t kStorageAddedVoice = 2;
inline constexpr uint32_t kStorageInStore = 4;
inline constexpr uint32_t kStorageTakenOut = 8;
inline constexpr uint32_t kStorageCanAddExtraStorage = 1;
inline constexpr uint32_t kStorageMustUseSameAddress = 2;
inline constexpr uint32_t kStorageMustUseThisStorage = 4;

// liveMsgsChannel_e
inline constexpr uint32_t kChannelBroadcast = 0;
inline constexpr uint32_t kChannelVoiceAndData = 1;
inline constexpr uint32_t kChannels = 2;

inline constexpr uint32_t kStorageDataBytes = 1264;
inline constexpr uint32_t kStorageDataBits = kStorageDataBytes * 8;

// liveMsgsStorage_s: one packet's worth of message data on its way out or in (0x530 bytes on the guest). It sits in
// one list through link; chain is the sentinel of the storages an ack request resends with it.
struct liveMsgsStorage_s {
  ds::dsLinkedListNode_s link;          // +0x000
  ds::dsLinkedListNode_s chain;         // +0x008
  uint8_t data[kStorageDataBytes];      // +0x010
  liveNetworkAddress_s address;         // +0x500
  uint32_t properties;                  // +0x514 liveMsgsStorageProperties_e
  int64_t sentAtCpuTime;                // +0x518
  float retryTimer;                     // +0x520
  uint16_t sequence;                    // +0x524
  uint16_t dataSizeInBits;              // +0x526
  uint8_t sentAttempts;                 // +0x528
  uint8_t maxTimeouts;                  // +0x529
  uint16_t retries;                     // +0x52A the times a delayed message was handed on again
  uint8_t unknown_52C[4];               // +0x52C
};

// liveMsgsStorageInst_s: the store of free storages (the guest's at 0x83D3CA10), guarded by a spin lock.
struct liveMsgsStorageInst_s {
  ds::dsLinkedListNode_s sentinel;  // +0x00 next is the first free storage
  int32_t totalLocal;               // +0x08 the free storages
  int32_t totalCreated;             // +0x0C
  int32_t initialised;              // +0x10
  thread::threadSpinLock_s lock;    // +0x14 the thread holding it, -1 free
};

// liveMsgsOutboxInst_s: the outbox (the guest's at 0x83D3C8EC), packed to 4 bytes as on the guest.
#pragma pack(push, 4)
struct liveMsgsOutboxInst_s {
  float timer;                                // +0x00 to the next frame that sends
  int32_t sendingThisFrame;                   // +0x04
  int32_t turboMode;                          // +0x08 the shortest interval, always
  int32_t pingRequested;                      // +0x0C the next tick pings every remote user
  ds::dsLinkedListNode_s channels[kChannels];  // +0x10 by liveMsgsChannel_e: the storages' sentinel
  uint8_t unknown_20[0x14];                   // +0x20
  thread::threadSpinLock_s lock;              // +0x34
  Ptr<liveMsgsStorage_s> pingStorage;         // +0x38 the storage messages sent at once are packed into
  int64_t frequency;                          // +0x3C the performance counter's frequency
};
#pragma pack(pop)

// liveMsgsInboxHandler_s: a registered message handler (28 bytes on the guest): handler(user, data, bit, address,
// context) for the ids min to max.
using liveMsgsInboxHandlerFunc = uint32_t (*)(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
struct liveMsgsInboxHandler_s {
  uint8_t unknown_00[8];                   // +0x00
  Fn<liveMsgsInboxHandlerFunc> handler;    // +0x08
  uint32_t id;                             // +0x0C
  uint16_t min;                            // +0x10
  uint16_t max;                            // +0x12
  int32_t iAmWhiteNoise;                   // +0x14
  Ptr<void> context;                       // +0x18
};

// liveMsgsInboxChannel_s: a channel's received and delayed storages' sentinels.
struct liveMsgsInboxChannel_s {
  ds::dsLinkedListNode_s received;
  ds::dsLinkedListNode_s delayed;
};

// liveMsgsInboxInst_s: the inbox, with the ack requests' list in front (the guest's at 0x83D3C930, up to the message
// pack at 0x83D3C9B8). stage 1's live_msgs_postoffice.cpp names this block the outbox's ping state.
struct liveMsgsInboxInst_s {
  ds::dsLinkedListNode_s acks;                     // +0x00 the ack requests waiting for their receipt
  uint32_t handleWhiteNoise;                       // +0x08 a bit per session key: white noise handlers run
  uint32_t nextHandlerId;                          // +0x0C
  ds::dsList2_s handlers;                          // +0x10 liveMsgsInboxHandler_s
  liveMsgsInboxChannel_s channels[kChannels];      // +0x24
  int32_t pingFollowupDue;                         // +0x44
  uint32_t unknown_48[4][4];                       // +0x48 four slots the post office clears
};

// liveMsgsPostofficeChannel_s: a channel's socket and the address it is bound to (0x20 bytes on the guest).
struct liveMsgsPostofficeChannel_s {
  liveNetworkSocket_s socket;       // +0x00
  liveNetworkAddress_s address;     // +0x0C
};

// liveMsgsPostofficeInst_s: the post office (the guest's at 0x83D3C9C8), guarded by a spin lock.
struct liveMsgsPostofficeInst_s {
  int32_t initialised;                                  // +0x00
  liveMsgsPostofficeChannel_s channels[kChannels];      // +0x04
  thread::threadSpinLock_s lock;                        // +0x44
};

// liveMsgsWorkspace_s: the message module's size callbacks (the guest's at 0x82C495E8).
struct liveMsgsWorkspace_s {
  Fn<liveMsgSizeFromDataFunc> getSizeInBitsFn;      // +0x00
  Fn<liveMsgSizeFunc> getSizeInBitsFromIdFn;        // +0x04
};

// A data buffer messages are unpacked into: 1264 bytes and a use count (the guest's dsList2_s of 1268 byte units at
// 0x83D3C88C).
struct liveMsgsDataBuffer_s {
  uint8_t data[kStorageDataBytes];
  uint32_t uses;
};

// ---------------------------------------------------------------------------------------------------------------------
// Voice
// ---------------------------------------------------------------------------------------------------------------------

// liveVoiceLocalTalker_s: a local talker (152 bytes on the guest, at +212 of its session user).
inline constexpr uint32_t kVoiceDataCapacity = 100;
struct liveVoiceLocalTalker_s {
  ds::dsLinkedListNode_s link;        // +0x00
  Ptr<liveSessionUser_s> member;      // +0x08
  uint32_t registered;                // +0x0C
  uint32_t mode;                      // +0x10 the processing mode, -1 none
  uint32_t userIndex;                 // +0x14
  uint32_t flag;                      // +0x18
  uint32_t headset;                   // +0x1C sent as member flag A
  uint32_t setting;                   // +0x20 sent as member flag B
  float timerA;                       // +0x24 keep alive
  float timerB;                       // +0x28 send by
  uint32_t voiceData;                 // +0x2C data waiting
  uint32_t voiceSize;                 // +0x30
  uint8_t voiceBytes[kVoiceDataCapacity];  // +0x34
};

// liveVoiceRemoteTalker_s: a remote talker (64 bytes on the guest, at +364 of its session user).
struct liveVoiceRemoteMute_s {
  uint32_t unknown_00;
  uint32_t muted;
};
struct liveVoiceRemoteTalker_s {
  ds::dsLinkedListNode_s link;          // +0x00
  Ptr<liveSessionUser_s> member;        // +0x08
  uint32_t flags;                       // +0x0C bit 0 registered
  uint32_t mode;                        // +0x10 the processing mode, -1 none
  uint32_t talking;                     // +0x14
  uint32_t flagA;                       // +0x18 member flag A (the session user's +388)
  uint32_t flagB;                       // +0x1C member flag B (+392)
  uint32_t mutedBy[kLocalUsers][2];     // +0x20 by local user: whether it mutes this talker, then the talker muting it
};

// liveVoiceManagerWorkspace_s: the voice manager (the guest's at 0x83D3CA4C, its "voice manager" at +12), and the
// voice header's pack after it (0x83D3CAA0).
struct liveVoiceManagerWorkspace_s {
  Ptr<void> settingNotify;                       // +0x00
  uint32_t setting;                              // +0x04
  uint32_t settingSent;                          // +0x08
  int32_t running;                               // +0x0C
  Ptr<platform::online::VoiceEngine_s> engine;   // +0x10
  Ptr<void> workerThread;                        // +0x14
  uint32_t maxLocalPlayers;                      // +0x18
  uint32_t localTalkerCount;                     // +0x1C
  ds::dsLinkedListNode_s localTalkers;           // +0x20 the sentinel, next the first local talker
  uint32_t headsets;                             // +0x28 a bit per user index whose talker has a headset
  uint32_t maxRemotePlayers;                     // +0x2C
  uint32_t remoteTalkerCount;                    // +0x30
  ds::dsLinkedListNode_s remoteTalkers;          // +0x34 the sentinel, next the first remote talker
  Ptr<void> remoteNotify[3];                     // +0x3C
  int32_t refreshRemote;                         // +0x48
  uint32_t packPlayers;                          // +0x4C the params' player count
  uint32_t packSize;                             // +0x50
  net::netPackInst_s pack;                       // +0x54 the voice header's pack
};

// liveVoiceWorkspace_s: the voice module's state (the guest's at 0x82C4A4CC): active, the sessions counted in (the
// voice manager runs while there is one) and the remote muting handler's id.
struct liveVoiceWorkspace_s {
  int32_t active;
  uint32_t sessions;
  uint32_t handler;
};

// ---------------------------------------------------------------------------------------------------------------------
// Session users
// ---------------------------------------------------------------------------------------------------------------------

// liveSessionUserProperties_e
inline constexpr uint32_t kUserInUse = 0x1;
inline constexpr uint32_t kUserLocal = 0x2;
inline constexpr uint32_t kUserHasXboxAddress = 0x80;
inline constexpr uint32_t kUserSlot = 0x100;
inline constexpr uint32_t kUserTalker = 0x200;
inline constexpr uint32_t kUserUnreachable = 0x400;

// liveSessionUserStats_s: eight samples of a quality, the ring's index and the mean without the extremes.
inline constexpr uint32_t kUserSamples = 8;
struct liveSessionUserStats_s {
  float samples[kUserSamples];  // +0x00
  uint32_t index;               // +0x20
  float mean;                   // +0x24
};

// liveSessionUserPacketRecord_s: the bits of the packets in flight by sequence number (140 bytes on the guest: 1024
// bits, 128 bytes, the bytes after the header).
struct liveSessionUserPacketRecord_s {
  uint32_t bits;
  uint32_t size;
  Ptr<uint8_t> bytes;
  uint8_t storage[128];
};

// liveSessionUserSequenceRecord_s: the last 50 sequence numbers of a message id, the next slot and the count.
inline constexpr uint32_t kSequenceRecords = 50;
struct liveSessionUserSequenceRecord_s {
  uint16_t numbers[kSequenceRecords];  // +0x00
  uint32_t next;                       // +0x64
  uint32_t count;                      // +0x68
};

// The message ids a session user keeps sequence numbers for.
inline constexpr uint32_t kUserMsgIds = 488;

// liveSessionUser_s: a machine's user in the sessions, local or remote, also the group member (56232 bytes on the
// guest). Linked in the users' list; per session key its member key, address and XNADDR.
struct liveSessionUser_s {
  ds::dsLinkedListNode_s link;                                  // +0x0000
  uint32_t refCount;                                            // +0x0008
  uint32_t properties;                                          // +0x000C liveSessionUserProperties_e
  uint64_t id;                                                  // +0x0010 the XUID
  uint32_t slot;                                                // +0x0018 the slot of a slot user, 0 for none
  char16_t name[16];                                            // +0x001C
  uint32_t valueA;                                              // +0x003C the user index, -1 for none
  uint32_t valueB;                                              // +0x0040 the NAT type
  float timerA;                                                 // +0x0044 the retry timer
  float timerB;                                                 // +0x0048 to the next quality sample
  float quality;                                                // +0x004C
  liveSessionUserStats_s stats[3];                              // +0x0050 ping, quality, packets
  int64_t pingTime;                                             // +0x00C8 when the last ping went
  float remoteQuality;                                          // +0x00D0
  liveVoiceLocalTalker_s localTalker;                           // +0x00D4
  liveVoiceRemoteTalker_s remoteTalker;                         // +0x016C
  Ptr<liveSessionUserPacketRecord_s> packets;                   // +0x01AC the packets in flight
  int32_t packetsWrapped;                                       // +0x01B0
  uint32_t packetsLast;                                         // +0x01B4 the last sequence number sent
  uint32_t packetsInFlight;                                     // +0x01B8
  uint16_t sequences[kUserMsgIds][2];                           // +0x01BC the outbox's sequence number by message id
  uint16_t lastSequence[kUserMsgIds];                           // +0x095C the inbox's by message id
  liveSessionUserSequenceRecord_s records[kUserMsgIds];         // +0x0D2C
  uint32_t unknown_DB0C;                                        // +0xDB0C
  int32_t pingReceived;                                         // +0xDB10
  uint32_t unknown_DB14;                                        // +0xDB14
  int64_t pingReceivedTime;                                     // +0xDB18
  uint32_t inSession[kSessionKeys];                             // +0xDB20 a voice flag per session key
  int8_t memberKeys[kSessionKeys];                              // +0xDB28
  uint8_t unknown_DB2A[2];                                      // +0xDB2A
  liveNetworkAddress_s addresses[kSessionKeys];                 // +0xDB2C
  platform::online::XnAddr_s xboxAddresses[kSessionKeys];       // +0xDB54
  uint32_t unknown_DB9C;                                        // +0xDB9C
  uint32_t ticked;                                              // +0xDBA0 ticked this quality pass
  uint32_t unknown_DBA4;                                        // +0xDBA4
};

// liveSessionUsers_s: the session users' list and counts (the guest's at 0x82C4ABF0), and the session's connection
// quality: its first is the list's sentinel (next the first user), the local user, two rates the outbox sends by, the
// count of machines and of users, the four machines (one user each) and the four users.
struct liveSessionUsers_s {
  ds::dsLinkedListNode_s sentinel;            // +0x00
  Ptr<liveSessionUser_s> local;               // +0x08
  float qualityLowest;                        // +0x0C the lowest of the three sets' (the outbox sends by it)
  float quality208;                           // +0x10 the lowest remote quality a host keeps
  float qualitySet1;                          // +0x14
  float qualitySet0;                          // +0x18
  float qualitySet2;                          // +0x1C
  float timer;                                // +0x20 to the next quality pass
  uint32_t machineCount;                      // +0x24
  uint32_t userCount;                         // +0x28
  Ptr<liveSessionUser_s> machines[kLocalUsers];  // +0x2C
  Ptr<liveSessionUser_s> users[kLocalUsers];     // +0x3C
};

// ---------------------------------------------------------------------------------------------------------------------
// Session groups and instances
// ---------------------------------------------------------------------------------------------------------------------

// liveSessionGroupSlot_s: a member key's slot (68 bytes on the guest).
inline constexpr uint32_t kGroupSlots = 4;
struct liveSessionGroupSlot_s {
  Ptr<liveSessionUser_s> member;            // +0x00
  int8_t key;                               // +0x04
  uint8_t unknown_05[3];                    // +0x05
  uint32_t privateSlot;                     // +0x08 joined into a private slot
  uint32_t join;                            // +0x0C how its join went: 1 local, 2 remote, waited on
  platform::AsyncResult_s overlapped;       // +0x10 the join's
  uint32_t addedByAll;                      // +0x2C
  uint32_t ownAdded;                        // +0x30
  uint32_t localFlags[kGroupSlots];         // +0x34 by member key: added by that member (the member flags tables)
};

// liveSessionGroup_s: the members of a session instance (304 bytes on the guest, at +0xB0 of it).
struct liveSessionGroup_s {
  Ptr<liveSessionInst_s> inst;                    // +0x000
  liveSessionGroupSlot_s slots[kGroupSlots];      // +0x004
  uint32_t addCount;                              // +0x114
  uint32_t remoteUserTotal;                       // +0x118
  uint32_t uniqueRemoteCount;                     // +0x11C the member keys of the unique remote boxes
  uint32_t uniqueCount;                           // +0x120
  int8_t uniqueRemoteKeys[kGroupSlots];           // +0x124
  int8_t uniqueKeys[kGroupSlots];                 // +0x128
  int32_t leftSent;                               // +0x12C the member left scene message went out
};

// liveSessionHostMigrate_s: the host migration (at +0x200 of a session instance).
using liveSessionHostMigratedFunc = void (*)(void* context);
struct liveSessionHostMigrateCallback_s {
  Fn<liveSessionHostMigratedFunc> callback;
  Ptr<void> context;
  int32_t enabled;
};
struct liveSessionHostMigrate_s {
  uint32_t mode;                              // +0x00
  Ptr<liveSessionInst_s> inst;                // +0x04
  platform::online::SessionInfo_s info;       // +0x08
  platform::AsyncResult_s overlapped;         // +0x44
  uint32_t handler;                           // +0x60 the inbox handler of messages 47 to 50
  ds::dsPageList_s callbacks;                 // +0x64 liveSessionHostMigrateCallback_s
  uint32_t onLive;                            // +0x94
};

// liveSessionInstState_e (its mode): 0 none, 1 creating, 2 lobby, 3 activating, 4 active, 5 ending, 6 ended, 7 deleting.
inline constexpr int32_t kInstStateInactive = 0;
inline constexpr int32_t kInstStateCreating = 1;
inline constexpr int32_t kInstStateLobby = 2;
inline constexpr int32_t kInstStateActivating = 3;
inline constexpr int32_t kInstStateActive = 4;

// The networks of an instance and a search: 0 none, 1 Xbox Live, 2 system link (a search's none is 3).
inline constexpr uint32_t kNetworkNone = 0;
inline constexpr uint32_t kNetworkLive = 1;
inline constexpr uint32_t kNetworkSystemLink = 2;

// liveSessionInst_s: a session instance (672 bytes on the guest, from liveSessionInstCreate).
struct liveSessionInst_s {
  uint32_t network;                           // +0x000
  uint32_t key;                               // +0x004 its own session key (low byte)
  uint32_t userIndex;                         // +0x008 the controller that started the session
  int32_t mode;                               // +0x00C liveSessionInstState_e
  int32_t nextMode;                           // +0x010 the mode the tick asks for next
  platform::online::SessionInfo_s info;       // +0x014
  platform::Handle handle;                    // +0x050 the XSession handle
  platform::AsyncResult_s overlapped;         // +0x054 the XSession calls'
  uint32_t created;                           // +0x070
  liveNetworkAddress_s hostAddress;           // +0x074
  uint32_t privateSlots;                      // +0x088 open
  uint32_t privateFilled;                     // +0x08C
  uint32_t publicSlots;                       // +0x090 open
  uint32_t publicFilled;                      // +0x094
  uint32_t slotAllocationDirty;               // +0x098
  uint32_t unknown_9C;                        // +0x09C
  uint32_t flags;                             // +0x0A0 the XSession flags
  uint32_t createdFlags;                      // +0x0A4 the joinability flags it was created with
  uint64_t nonce;                             // +0x0A8
  liveSessionGroup_s group;                   // +0x0B0
  uint32_t unknown_1E0;                       // +0x1E0
  int32_t hosting;                            // +0x1E4
  int32_t startRequested;                     // +0x1E8
  int32_t isMultiplayerGame;                  // +0x1EC
  int32_t openForJoining;                     // +0x1F0
  float unknown_1F4;                          // +0x1F4
  float updateTimer;                          // +0x1F8
  int8_t hostKey;                             // +0x1FC
  uint8_t unknown_1FD[3];                     // +0x1FD
  liveSessionHostMigrate_s hostMigration;     // +0x200
  int32_t lostConnection;                     // +0x298
  uint32_t unknown_29C;                       // +0x29C
};

// The four invite slots of the session workspace (92 bytes on the guest): accepted, then the XINVITE_INFO (88 bytes,
// the session's info at +20 of the slot).
struct liveSessionInvite_s {
  uint32_t accepted;
  uint8_t info[88];
};

// liveSessionQuality_s: what liveSessionInstInit resets in the session users' workspace.
// liveSessionWorkspace_s: the sessions (the guest's g_liveSessions at 0x82C4A4D8): the keys in use (the current one
// last), the instances by key and the current one, the game's session callbacks, the invite slots and their notify,
// the instances' inbox handlers and two more callbacks.
struct liveSessionWorkspace_s {
  ds::dsList2_s keys;                                       // +0x000 uint32_t keys
  Ptr<liveSessionInst_s> instances[kSessionKeys];           // +0x014
  Ptr<liveSessionInst_s> current;                           // +0x01C
  Fn<liveSessionPropertiesFunc> startFn;                    // +0x020
  Fn<liveSessionJoinabilityFunc> joinabilityFn;             // +0x024
  Fn<liveSessionPackFunc> joinDataFn;                       // +0x028
  Fn<liveSessionCanBeJoinedFunc> canBeJoinedFn;             // +0x02C
  liveSessionInvite_s invites[kLocalUsers];                 // +0x030
  Fn<liveSessionInviteAcceptedFunc> inviteAcceptedFn;       // +0x1A0
  Ptr<void> inviteNotify;                                   // +0x1A4
  uint32_t networkHandler;                                  // +0x1A8
  uint32_t sessionHandler;                                  // +0x1AC
  Fn<liveSessionMemberAddedFunc> memberAddedFn;             // +0x1B0
  Fn<liveSessionMemberRemovedFunc> memberRemovedFn;         // +0x1B4
};

// A 16 byte unit of the list in front of the session workspace (the guest's dsList2_s at 0x82C4A4B8), a timer at +8.
struct liveSessionTimedUnit_s {
  uint8_t unknown_00[8];
  float timer;
  uint8_t unknown_0C[4];
};

// ---------------------------------------------------------------------------------------------------------------------
// Search and QoS
// ---------------------------------------------------------------------------------------------------------------------

// liveQosInst_s: a quality of service probe of up to 50 boxes (at least 0xE2C bytes on the guest).
inline constexpr uint32_t kQosSlots = 50;
struct liveQosInst_s {
  ds::dsLinkedListNode_s link;                              // +0x000
  uint32_t running;                                         // +0x008
  uint32_t type;                                            // +0x00C liveQosType_e
  uint32_t count;                                           // +0x010
  uint32_t flags;                                           // +0x014
  Ptr<platform::online::Qos_s> qos;                         // +0x018
  Ptr<platform::online::XnAddr_s> addressPtrs[kQosSlots];   // +0x01C
  Ptr<platform::online::XnKid_s> idPtrs[kQosSlots];         // +0x0E4
  Ptr<platform::online::XnKey_s> keyPtrs[kQosSlots];        // +0x1AC
  platform::online::XnAddr_s addresses[kQosSlots];          // +0x274
  platform::online::XnKid_s ids[kQosSlots];                 // +0x97C
  platform::online::XnKey_s keys[kQosSlots];                // +0xB0C
};

// liveSearchResultsUnit_s: one search result (76 bytes on the guest): the list links, the parsed data and its size,
// and the session's info. The parsed data is the game's (game_live_search_result.h reads it).
struct liveSearchResultsUnit_s {
  ds::dsLinkedListNode_s link;                // +0x00
  Ptr<uint8_t> data;                          // +0x08
  uint32_t dataSize;                          // +0x0C
  platform::online::SessionInfo_s info;       // +0x10
};

// liveSearchResults_s: the results' list and count (the guest's at 0x83D3CA3C).
struct liveSearchResults_s {
  ds::dsLinkedListNode_s sentinel;
  int32_t count;
};

// liveSearchInst_s: the search (the guest's at 0x82C49630).
struct liveSearchInst_s {
  Ptr<void> owner;                           // +0x000 what the parse callbacks get
  uint32_t state;                            // +0x004 0 none, 1 searching, 2 complete
  uint32_t network;                          // +0x008 1 Live, 2 system link, 3 none
  Fn<liveSearchParseFunc> parseSystemLinkData;  // +0x00C
  Fn<liveSearchParseFunc> parseLiveData;     // +0x010
  uint32_t parseDataSize;                    // +0x014
  liveQosInst_s qos;                         // +0x018
  char name[64];                             // +0xE44 the game's name
  uint32_t numUsers;                         // +0xE84 the users searching
};

// liveSearchLive_s: the Live search's overlapped and results buffer (the guest's at 0x82C495F8 and 0x82C49614).
struct liveSearchLive_s {
  platform::AsyncResult_s overlapped;
  Ptr<platform::online::SessionSearchResults_s> results;
};

// liveSearchSystemLink_s: the system link search (the guest's at 0x82C49618): its timeout and resend timers, the reply
// handler's id, the replies, and the two words its search message carries (whether the searcher is in a session and
// its join code).
struct liveSearchSystemLink_s {
  float timeout;
  float resend;
  uint32_t handler;
  Ptr<ds::dsList2_s> replies;
  uint32_t inSession;
  uint32_t joinCode;
};

// liveSearchReply_s: a system link search reply kept (96 bytes on the guest): the reply message (the host's XNADDR,
// the session's XNKID and XNKEY, the data's bits and the searcher's nonce), a copy of its data and the sender.
inline constexpr uint32_t kSearchReplyBytes = 72;
struct liveSearchReply_s {
  uint8_t reply[kSearchReplyBytes];
  Ptr<uint8_t> data;
  liveNetworkAddress_s address;
};

// ---------------------------------------------------------------------------------------------------------------------
// Support: string checks and user list requests
// ---------------------------------------------------------------------------------------------------------------------

// liveSupportString_s and liveSupportStringVerify_s: live_string_verify_types.h.

// A user list request (10872 bytes on the guest): linked in the requests' list, what it asks, the caller's value, its
// state, the user, a copy of the caller's data (the results the queries fill), the last result, the overlapped, the
// query's out words, a title, the query's key and its size, and 20 names copied out of the results.
inline constexpr uint32_t kSupportRequestNames = 20;
inline constexpr uint32_t kSupportRequestNameChars = 255;
struct liveSupportRequest_s {
  ds::dsLinkedListNode_s link;                    // +0x000
  uint32_t ask;                                   // +0x008 2 when made
  uint32_t value;                                 // +0x00C the caller's
  uint32_t listType;                              // +0x010 3 when started
  int32_t state;                                  // +0x014
  uint32_t user;                                  // +0x018
  Ptr<platform::online::UserListResults_s> results;  // +0x01C
  uint32_t size;                                  // +0x020
  uint32_t result;                                // +0x024
  platform::AsyncResult_s overlapped;             // +0x028
  uint32_t pumpOut;                               // +0x044
  uint32_t queryOut[5];                           // +0x048
  char16_t title[32];                             // +0x05C
  char16_t queryKey[256];                         // +0x09C
  uint32_t queryKeySize;                          // +0x29C
  char16_t names[kSupportRequestNames][kSupportRequestNameChars];  // +0x2A0
};

// ---------------------------------------------------------------------------------------------------------------------
// Object sync
// ---------------------------------------------------------------------------------------------------------------------

struct liveObjSyncBuffer_s;
struct liveObjSyncRequest_s;

// A sync request's pack callback (inst, storage) and post tick (buffer, request, target, name), and the workspace's
// hook the dirty flag request's post tick passes on to.
using liveObjSyncPackFunc = uint32_t (*)(obj::objInst_s* inst, liveMsgsStorage_s* storage);
using liveObjSyncPostTickFunc = uint32_t (*)(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request, uint32_t target, const char* name);

// liveObjSyncRequest_s: how a kind of sync is sent (20 bytes on the guest, six constant ones at 0x820EB8A8): to every
// member or the host, packed at once or held, the pack callback, the post tick, the message id and its properties.
struct liveObjSyncRequest_s {
  uint32_t toAll;                             // +0x00
  uint32_t packNow;                           // +0x04
  Fn<liveObjSyncPackFunc> pack;               // +0x08
  Fn<liveObjSyncPostTickFunc> postTick;       // +0x0C
  uint16_t msgId;                             // +0x10
  uint8_t properties;                         // +0x12
  uint8_t unknown_13;                         // +0x13
};

// liveObjSyncBuffer_s: a sync buffer (80 bytes on the guest): the storages packed into (a list after it as sentinel),
// the objects waiting, and the ring of the last ten sizes packed with its index, count and mean.
inline constexpr uint32_t kObjSyncSizes = 10;
struct liveObjSyncBuffer_s {
  ds::dsLinkedListNode_s storages;   // +0x00
  ds::dsList2_s objects;             // +0x08 objInst_s pointers
  uint32_t average;                  // +0x1C
  uint32_t index;                    // +0x20
  uint32_t count;                    // +0x24
  uint32_t sizes[kObjSyncSizes];     // +0x28
};

// An extra buffer with its request (88 bytes on the guest).
struct liveObjSyncExtra_s {
  uint32_t unknown_00;
  Ptr<const liveObjSyncRequest_s> request;
  liveObjSyncBuffer_s buffer;
};

// liveObjSyncWorkspace_s: the object sync (the guest's at 0x82C4A690): its state (1 while it syncs), the dirty flag
// request's hook, the six fixed buffers, the id lists asked for and answered (gameIdComplete_s, one each per user key),
// the inbox handler, the header pack of its messages (the user key and the record count) and the eight extra buffers.
inline constexpr uint32_t kObjSyncFixedBuffers = 6;
inline constexpr uint32_t kObjSyncExtraBuffers = 8;
inline constexpr uint32_t kObjSyncIdLists = 4;
struct liveObjSyncWorkspace_s {
  uint32_t state;                                          // +0x000
  Fn<liveObjSyncPostTickFunc> hook;                        // +0x004
  liveObjSyncBuffer_s buffers[kObjSyncFixedBuffers];       // +0x008
  ds::dsList2_s requestLists[kObjSyncIdLists];             // +0x1E8
  ds::dsList2_s answerLists[kObjSyncIdLists];              // +0x238
  uint32_t handler;                                        // +0x288
  net::netPackInst_s pack;                                 // +0x28C
  liveObjSyncExtra_s extra[kObjSyncExtraBuffers];          // +0x29C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(liveObjSyncRequest_s) == 20 && sizeof(liveObjSyncBuffer_s) == 80 && sizeof(liveObjSyncExtra_s) == 88);
static_assert(offsetof(liveObjSyncWorkspace_s, requestLists) == 488 && offsetof(liveObjSyncWorkspace_s, handler) == 648 && offsetof(liveObjSyncWorkspace_s, pack) == 652);
static_assert(offsetof(liveObjSyncWorkspace_s, extra) == 668 && sizeof(liveObjSyncWorkspace_s) == 1372);
static_assert(sizeof(liveSupportString_s) == 6 && sizeof(liveSupportStringVerify_s) == 60);
static_assert(offsetof(liveSupportRequest_s, title) == 0x5C && offsetof(liveSupportRequest_s, queryKeySize) == 0x29C && sizeof(liveSupportRequest_s) == 10872);
static_assert(sizeof(liveSearchReply_s) == 96);
static_assert(sizeof(liveNetworkAddress_s) == 0x14 && sizeof(liveNetworkSocket_s) == 12);
static_assert(offsetof(liveUserInst_s, userId) == 0x30 && sizeof(liveUserInst_s) == 0x48);
static_assert(offsetof(meLiveUserGroup_s, set) == 0x130 && sizeof(meLiveUserGroup_s) == 0x148);
static_assert(sizeof(liveFriend_s) == 0xC4 && offsetof(liveFriendsListInst_s, friends) == 0x38 && sizeof(liveFriendsListInst_s) == 0x4D8C);
static_assert(offsetof(liveInviteUnit_s, overlapped) == 0x14);
static_assert(sizeof(liveMainParams_s) == 0x48 && offsetof(liveMainWorkspace_s, tickEnabled) == 0x48);
static_assert(sizeof(meLiveSystemLinkInst_s) == 0x10);
static_assert(offsetof(liveMsgsStorage_s, address) == 0x500 && offsetof(liveMsgsStorage_s, dataSizeInBits) == 0x526 && sizeof(liveMsgsStorage_s) == 0x530);
static_assert(sizeof(liveMsgsStorageInst_s) == 0x18);
static_assert(offsetof(liveMsgsOutboxInst_s, lock) == 0x34 && offsetof(liveMsgsOutboxInst_s, frequency) == 0x3C);
static_assert(sizeof(liveMsgsInboxHandler_s) == 28 && offsetof(liveMsgsInboxInst_s, channels) == 0x24 && offsetof(liveMsgsInboxInst_s, pingFollowupDue) == 0x44);
static_assert(sizeof(liveMsgsPostofficeChannel_s) == 0x20 && sizeof(liveMsgsPostofficeInst_s) == 0x48);
static_assert(sizeof(liveMsgsDataBuffer_s) == 1268);
static_assert(sizeof(liveVoiceLocalTalker_s) == 152 && sizeof(liveVoiceRemoteTalker_s) == 64);
static_assert(offsetof(liveVoiceManagerWorkspace_s, refreshRemote) == 72 && offsetof(liveVoiceManagerWorkspace_s, pack) == 0x54);
static_assert(offsetof(liveSessionUser_s, localTalker) == 212 && offsetof(liveSessionUser_s, remoteTalker) == 364 && offsetof(liveSessionUser_s, packets) == 428);
static_assert(offsetof(liveSessionUser_s, lastSequence) == 2396 && offsetof(liveSessionUser_s, records) == 3372 && offsetof(liveSessionUser_s, pingReceived) == 56080);
static_assert(offsetof(liveSessionUser_s, inSession) == 56096 && offsetof(liveSessionUser_s, memberKeys) == 56104 && offsetof(liveSessionUser_s, addresses) == 56108);
static_assert(offsetof(liveSessionUser_s, xboxAddresses) == 56148 && sizeof(liveSessionUser_s) == 56232);
static_assert(offsetof(liveSessionUsers_s, machineCount) == 36 && sizeof(liveSessionUsers_s) == 0x4C);
static_assert(sizeof(liveSessionGroupSlot_s) == 68 && sizeof(liveSessionGroup_s) == 304);
static_assert(sizeof(liveSessionHostMigrate_s) == 0x98);
static_assert(offsetof(liveSessionInst_s, group) == 0xB0 && offsetof(liveSessionInst_s, hosting) == 0x1E4 && offsetof(liveSessionInst_s, hostMigration) == 0x200);
static_assert(offsetof(liveSessionInst_s, lostConnection) == 0x298 && sizeof(liveSessionInst_s) == 672);
static_assert(offsetof(liveSessionWorkspace_s, invites) == 0x30 && offsetof(liveSessionWorkspace_s, inviteAcceptedFn) == 0x1A0 && offsetof(liveSessionWorkspace_s, memberRemovedFn) == 0x1B4);
static_assert(offsetof(liveQosInst_s, addresses) == 0x274 && offsetof(liveQosInst_s, keys) == 0xB0C);
static_assert(sizeof(liveSearchResultsUnit_s) == 76);
static_assert(offsetof(liveSearchInst_s, name) == 0xE44 && offsetof(liveSearchInst_s, numUsers) == 0xE84);
#endif

}  // namespace detip::native::live
