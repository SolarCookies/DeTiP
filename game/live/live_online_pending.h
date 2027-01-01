#pragma once

// live, native: the online services the live, game_live, leaderboard, presence and achievement modules reach, in place
// of Xbox Live, XNet, XOnline, the Winsock layer and XHV (docs/native_convert_brief.md: platform::online). Declared
// only, until platform offers them; platform/platform_online.h has the first few (sign in, the XUID, the name)
// and the rest goes there as the layer grows. Each keeps the shape of the console call it stands for, so the native
// functions stay line for line with stage 1:
//
// * Results are the console's: 0 on success, 997 (ERROR_IO_PENDING) while an asynchronous call runs in the background,
//   122 (ERROR_INSUFFICIENT_BUFFER) when a call answers a buffer size, else a Win32 error or an HRESULT.
// * An asynchronous call takes a platform::AsyncResult_s (the console's XOVERLAPPED, as fs_pending.h has it), polled
//   with platform::AsyncGetResult; internalLow is 997 while it runs.
// * A Handle is a number the layer hands out for an enumerator, a session or a socket (fs_pending.h's
//   platform::Handle); 0 or kInvalidHandle is none, as the game tests it.
// * Addresses, keys and session ids keep the console's byte layouts (XNADDR 36 bytes, XNKID and XNKEY), since the
//   game copies them into its messages and compares them as bytes.
//
// The local only layer reports offline: nobody signed in to Live, no session made, found or joined, every write
// dropped.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/fs/fs_pending.h"
#include "platform/platform_online_types.h"
#include "platform/platform_win32.h"

namespace detip::native::xnet {

// XNetRandom(buffer, size) (sub_82938670): size random bytes. (As in app_pending.h.)
void XNetRandom(uint8_t* buffer, uint32_t size);

}  // namespace detip::native::xnet

namespace detip::native::platform::online {

// ---------------------------------------------------------------------------------------------------------------------
// Addresses and keys, as the console lays them out
// ---------------------------------------------------------------------------------------------------------------------

// XNKID: a session's id; XNKEY: its key exchange key.
struct XnKid_s {
  uint8_t bytes[8];
};

struct XnKey_s {
  uint8_t bytes[16];
};

// XSESSION_INFO: a session's id, its host's address and its key (60 bytes).
struct SessionInfo_s {
  XnKid_s sessionId;
  XnAddr_s hostAddress;
  XnKey_s keyExchangeKey;
};

// XUSER_DATA: a value of a property or a stat, its type (1 a 32 bit value, 2 a 64 bit one, 3 a double, 7 a float) and
// the value.
struct UserData_s {
  uint8_t type;
  uint8_t unknown_01[7];
  union {
    int32_t nData;
    int64_t i64Data;
    double dblData;
    float fData;
    struct {
      uint32_t size;
      Ptr<const char16_t> data;
    } string;  // a unicode string's size in bytes and its characters
  };
};

// XUSER_PROPERTY and XUSER_CONTEXT: a property's id and value, a context's id and value.
struct UserProperty_s {
  uint32_t propertyId;
  uint8_t unknown_04[4];
  UserData_s value;
};

struct UserContext_s {
  uint32_t contextId;
  uint32_t value;
};

// XSESSION_SEARCHRESULT: a session a search found: its info, its open and filled slots, its properties and contexts.
struct SessionSearchResult_s {
  SessionInfo_s info;
  uint32_t openPublicSlots;
  uint32_t openPrivateSlots;
  uint32_t filledPublicSlots;
  uint32_t filledPrivateSlots;
  uint32_t propertyCount;
  uint32_t contextCount;
  Ptr<UserProperty_s> properties;
  Ptr<UserContext_s> contexts;
};

// XSESSION_SEARCHRESULT_HEADER: the results of a search, their count and the results.
struct SessionSearchResults_s {
  uint32_t resultCount;
  Ptr<SessionSearchResult_s> results;
};

// XNQOS: the answers of a quality of service probe, their count, those still pending and an entry each (bFlags bit 0 set
// once the entry is complete).
struct QosInfo_s {
  uint8_t flags;
  uint8_t reserved;
  uint16_t probesSent;
  uint16_t probesReceived;
  uint16_t dataSize;
  Ptr<uint8_t> data;
  uint32_t rttMinInMsecs;
  uint32_t rttMedInMsecs;
  uint32_t upBitsPerSec;
  uint32_t downBitsPerSec;
};

struct Qos_s {
  uint32_t count;
  uint32_t pending;
  QosInfo_s info[1];
};

// A socket address, the console's sockaddr_in in host order: the family (2), the port, the IPv4 address's four bytes
// as they go on the wire, and eight bytes of padding.
struct SockAddr_s {
  uint16_t family;
  uint16_t port;
  uint8_t address[4];
  uint8_t zero[8];
};

// ---------------------------------------------------------------------------------------------------------------------
// The network stack (XNet, Winsock, XOnline)
// ---------------------------------------------------------------------------------------------------------------------

// XNetStartup (with the socket buffer sizes in KB), WSAStartup(0x202), XOnlineStartup and their cleanups.
int32_t NetStartup(uint32_t receiveBufferK, uint32_t sendBufferK);
int32_t NetCleanup();
int32_t WinsockStartup(uint32_t version);
int32_t WinsockCleanup();
int32_t OnlineStartup();
int32_t OnlineCleanup();

// XNetGetEthernetLinkStatus: nonzero while a cable is in.
uint32_t GetEthernetLinkStatus();

// XNetGetTitleXnAddr(address) (sub_829387B0): this box's XNADDR; 0 while it is still being found, 0x8001 for none.
// (As in cursor_cookiecutter_pending.h.)
uint32_t GetTitleXnAddr(XnAddr_s* address);

// XNetXnAddrToInAddr(xnaddr, xnkid, inaddr) and XNetInAddrToXnAddr(inaddr, xnaddr, xnkid): a box's XNADDR in a
// session to the address its packets come from, and back.
int32_t XnAddrToInAddr(const XnAddr_s* xnaddr, const XnKid_s* xnkid, uint8_t* inaddr);
int32_t InAddrToXnAddr(const uint8_t* inaddr, XnAddr_s* xnaddr, XnKid_s* xnkid);

// XNetCreateKey(xnkid, xnkey), XNetRegisterKey(xnkid, xnkey) and XNetUnregisterKey(xnkid): a system link session's
// key made and known to the stack.
int32_t CreateKey(XnKid_s* xnkid, XnKey_s* xnkey);
int32_t RegisterKey(const XnKid_s* xnkid, const XnKey_s* xnkey);
int32_t UnregisterKey(const XnKid_s* xnkid);

// XNetQosLookup(count, xnaddrs, xnkids, xnkeys, flags, qos) of the boxes, XNetQosRelease(qos), and XNetQosListen(xnkid,
// data, size, bitsPerSec, flags) answering probes of a session with data.
int32_t QosLookup(uint32_t count, const Ptr<XnAddr_s>* xnaddrs, const Ptr<XnKid_s>* xnkids, const Ptr<XnKey_s>* xnkeys, uint32_t flags, Ptr<Qos_s>* qos);
int32_t QosRelease(Qos_s* qos);
int32_t QosListen(const XnKid_s* xnkid, const void* data, uint32_t size, uint32_t bitsPerSec, uint32_t flags);

// XOnlineGetNatType(): 1 open, 2 moderate, 3 strict.
int32_t GetNatType();

// Sockets (the console's Winsock): made, non blocking (ioctlsocket FIONBIO), an option set, bound, closed, polled for
// data (select on one socket with no wait: 1 when readable, 0, or -1 for an error), sent to and received from (the
// bytes, or -1), and the last error (WSAGetLastError).
using Socket = uint32_t;
Socket SocketCreate(uint32_t family, uint32_t type, uint32_t protocol);
int32_t SocketSetNonBlocking(Socket socket, uint32_t on);
int32_t SocketSetOption(Socket socket, uint32_t level, uint32_t option, const void* value, uint32_t size);
int32_t SocketBind(Socket socket, const SockAddr_s* address);
int32_t SocketClose(Socket socket);
int32_t SocketSelectReadable(Socket socket);
int32_t SocketSendTo(Socket socket, const void* data, uint32_t size, uint32_t flags, const SockAddr_s* to);
int32_t SocketReceiveFrom(Socket socket, void* buffer, uint32_t size, uint32_t flags, SockAddr_s* from);
int32_t SocketGetLastError();

// ---------------------------------------------------------------------------------------------------------------------
// Users
// ---------------------------------------------------------------------------------------------------------------------

// XUserGetXUID(user, xuid) (the console's): the XUID of the profile signed in at a controller; 0 when there is one.
uint32_t UserGetXuid(uint32_t user, uint64_t* xuid);

// XUserGetSigninState(user) (the console's): 0 nobody, 1 signed in locally, 2 signed in to Live.
uint32_t UserGetSigninState(uint32_t user);

// XUserGetName(user, name, size) (the console's): the profile's gamertag (ANSI) into name; 0 when there is one.
uint32_t UserGetName(uint32_t user, char* name, uint32_t size);

// XUserCheckPrivilege(user, privilege, result) (the console's): whether the profile has a privilege (252 multiplayer,
// 251 communications, 250 friends communication, 249 user created content, 248 user content of friends) into result.
uint32_t UserCheckPrivilege(uint32_t user, uint32_t privilege, int32_t* result);

// XUserAreUsersFriends(user, xuids, count, result, async) (j_XamUserAreUsersFriends, the console's): whether the
// players are the profile's friends.
uint32_t UserAreUsersFriends(uint32_t user, const uint64_t* xuids, uint32_t count, int32_t* result, AsyncResult_s* async);

// XUserMuteListQuery(user, xuid, muted) (the console's): whether the profile muted a player.
uint32_t UserMuteListQuery(uint32_t user, uint64_t xuid, int32_t* muted);

// ---------------------------------------------------------------------------------------------------------------------
// Achievements, gamer pictures, contexts and properties
// ---------------------------------------------------------------------------------------------------------------------

// XUSER_ACHIEVEMENT: the achievement a write awards and the controller it is for.
struct UserAchievement_s {
  uint32_t userIndex;
  uint32_t achievementId;
};

// XUserWriteAchievements(count, achievements, async) (the console's): achievements awarded.
uint32_t UserWriteAchievements(uint32_t count, const UserAchievement_s* achievements, AsyncResult_s* async);

// The XAM thunk sub_82AFC888 (stage 1 calls it XUI) on the ui system's user: (user, 52, 0, 0) after the achievement
// with a cutscene, (user, 51, 0, 0) in the credits. By its arguments most likely XUserAwardGamerPicture(user,
// pictureId, reserved, async) with no async; entity_scenecontrol_pinata_show_pending.h declares the same thunk as
// ShowAchievementUi.
uint32_t UserAwardGamerPicture(uint32_t user, uint32_t pictureId, uint32_t reserved, AsyncResult_s* async);
uint32_t ShowAchievementUi(uint32_t user, uint32_t pictureId, uint32_t reserved, uint32_t async);

// XUserSetContextEx(user, context, value, async) and XUserSetPropertyEx(user, property, size, value, async) (the
// console's): rich presence's context and property values; XUserSetContext(user, context, value) and
// XUserSetProperty(user, property, size, value) without async. XUserGetContext(user, context) reads one back.
uint32_t UserSetContextEx(uint32_t user, uint32_t context, uint32_t value, AsyncResult_s* async);
uint32_t UserSetPropertyEx(uint32_t user, uint32_t property, uint32_t size, const void* value, AsyncResult_s* async);
void UserSetContext(uint32_t user, uint32_t context, uint32_t value);
void UserSetProperty(uint32_t user, uint32_t property, uint32_t size, const void* value);
uint32_t UserGetContext(uint32_t user, uint32_t* context);

// ---------------------------------------------------------------------------------------------------------------------
// Statistics (leaderboards)
// ---------------------------------------------------------------------------------------------------------------------

// XUserReadStats(titleId, xuidCount, xuids, specCount, specs, bufferSize, results, async) (the console's): the views
// of specs read for the players; with no results buffer it answers 122 and the size the results need.
// XUserCreateStatsEnumeratorByXuid, ByRank and ByRating(titleId, pivot, rows, specCount, specs, bufferSize, handle):
// an enumerator of the rows around a player, from a rank or from a rating, and the buffer size each step needs.
// XEnumerate(handle, buffer, bufferSize, itemCount, async): the enumerator's next step into buffer.
uint32_t UserReadStats(uint32_t titleId, uint32_t xuidCount, const uint64_t* xuids, uint32_t specCount, const void* specs, uint32_t* bufferSize, void* results, AsyncResult_s* async);
uint32_t UserCreateStatsEnumeratorByXuid(uint32_t titleId, uint64_t xuid, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle);
uint32_t UserCreateStatsEnumeratorByRank(uint32_t titleId, uint32_t rank, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle);
uint32_t UserCreateStatsEnumeratorByRating(uint32_t titleId, uint64_t rating, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle);
uint32_t Enumerate(Handle handle, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async);

// XSessionWriteStats(session, xuid, viewCount, views, async) and XSessionFlushStats(session, async) (the console's):
// a player's views of properties written to the session's leaderboards, and the session's writes flushed.
uint32_t SessionWriteStats(Handle session, uint64_t xuid, uint32_t viewCount, const void* views, AsyncResult_s* async);
uint32_t SessionFlushStats(Handle session, AsyncResult_s* async);

// ---------------------------------------------------------------------------------------------------------------------
// Sessions
// ---------------------------------------------------------------------------------------------------------------------

// XSessionCreate(flags, user, maxPublicSlots, maxPrivateSlots, nonce, info, async, handle) and the session's calls:
// XSessionStart(handle, flags, async), XSessionEnd, XSessionDelete, XSessionJoinLocal(handle, count, userIndices,
// privateSlots, async), XSessionJoinRemote(handle, count, xuids, privateSlots, async), XSessionLeaveLocal(handle, count,
// userIndices, async), XSessionLeaveRemote(handle, count, xuids, async), XSessionMigrateHost(handle, user, info,
// async) and XSessionSearch(procedure, user, maxResults, users, propertyCount, contextCount, properties, contexts,
// resultsSize, results, async), which answers the buffer size the results need when given none.
uint32_t SessionCreate(uint32_t flags, uint32_t user, uint32_t maxPublicSlots, uint32_t maxPrivateSlots, uint64_t* nonce, SessionInfo_s* info, AsyncResult_s* async, Handle* handle);
uint32_t SessionStart(Handle session, uint32_t flags, AsyncResult_s* async);
uint32_t SessionEnd(Handle session, AsyncResult_s* async);
uint32_t SessionDelete(Handle session, AsyncResult_s* async);
uint32_t SessionJoinLocal(Handle session, uint32_t count, const uint32_t* userIndices, const uint32_t* privateSlots, AsyncResult_s* async);
uint32_t SessionJoinRemote(Handle session, uint32_t count, const uint64_t* xuids, const uint32_t* privateSlots, AsyncResult_s* async);
uint32_t SessionLeaveLocal(Handle session, uint32_t count, const uint32_t* userIndices, AsyncResult_s* async);
uint32_t SessionLeaveRemote(Handle session, uint32_t count, const uint64_t* xuids, AsyncResult_s* async);
uint32_t SessionMigrateHost(Handle session, uint32_t user, SessionInfo_s* info, AsyncResult_s* async);
uint32_t SessionSearch(uint32_t procedure, uint32_t user, uint32_t maxResults, uint32_t users, uint32_t propertyCount, uint32_t contextCount, const UserProperty_s* properties, const UserContext_s* contexts, uint32_t* resultsSize, SessionSearchResults_s* results, AsyncResult_s* async);

// XInviteSend(user, count, xuids, message, async) and XInviteGetAcceptedInfo(user, info): an invite to the players,
// and the invite a user accepted (XINVITE_INFO, 88 bytes, the session's info at +16 of it).
uint32_t InviteSend(uint32_t user, uint32_t count, const uint64_t* xuids, const char16_t* message, AsyncResult_s* async);
uint32_t InviteGetAcceptedInfo(uint32_t user, void* info);

// XFriendsCreateEnumerator(user, start, count, bufferSize, handle): an enumerator of the user's friends (XONLINE_FRIEND
// records, read with Enumerate).
uint32_t FriendsCreateEnumerator(uint32_t user, uint32_t start, uint32_t count, uint32_t* bufferSize, Handle* handle);

// ---------------------------------------------------------------------------------------------------------------------
// Strings and user lists
// ---------------------------------------------------------------------------------------------------------------------

// XStringVerify(flags, locale, count, strings, responseSize, response, async): strings checked by the service; the
// response holds a result per string. The response is the buffer liveSupportStringVerify allocates at the console's
// size (6 bytes and a word per string): natively the string count at +0 (16 bits) and the result words from
// kStringVerifyReplyResults, 0 for a string the service took. (The console's held the address of those words at +2,
// which a native address does not fit.)
inline constexpr uint32_t kStringVerifyReplyResults = 4;
uint32_t StringVerify(uint32_t flags, const char* locale, uint32_t count, const void* strings, uint32_t responseSize, void* response, AsyncResult_s* async);

// The results of a user list query: their count and entries (65 bytes each on the console, a name pointer at +57).
#pragma pack(push, 1)
struct UserListEntry_s {
  uint8_t unknown_00[57];
  Ptr<char16_t> name;
  uint8_t unknown_3D[4];
};
#pragma pack(pop)

struct UserListResults_s {
  uint32_t unknown_00;
  uint32_t count;
  Ptr<UserListEntry_s> entries;
};

// XOnlineUserListStart(user, type, a, b, title, key, keySize) and the three queries a request makes
// (XOnlineUserListQuery1(user, key, a, count, size, results, async), XOnlineUserListQuery2(user, key, size, results,
// async), XOnlineUserListQuery3(user, key, size, results, count, out, async)), and the message pump a pending query
// is driven with (sub_8293A870, an XMsgInProcessCall of message 0x58032: (async, out, 0, 0)).
uint32_t UserListStart(uint32_t user, uint32_t type, uint32_t a, uint32_t b, const char16_t* title, char16_t* key, uint32_t* keySize);
uint32_t UserListQuery1(uint32_t user, const char16_t* key, uint32_t a, uint32_t count, uint32_t size, UserListResults_s* results, AsyncResult_s* async);
uint32_t UserListQuery2(uint32_t user, const char16_t* key, uint32_t size, UserListResults_s* results, AsyncResult_s* async);
uint32_t UserListQuery3(uint32_t user, const char16_t* key, uint32_t size, UserListResults_s* results, uint32_t count, uint32_t* out, AsyncResult_s* async);
uint32_t UserListPump(AsyncResult_s* async, uint32_t* out, uint32_t a, uint32_t b);

// ---------------------------------------------------------------------------------------------------------------------
// Voice (XHV) and the audio it needs
// ---------------------------------------------------------------------------------------------------------------------

// The voice engine (the console's IXHV2Engine), made with the local and remote talker counts and the processing modes,
// and its calls (by the console's vtable slots). The processing modes are XHV_PROCESSING_MODE words: the console's are
// pointers to the modes' create functions (VoiceChatCreateWrapper, LoopbackCreateWrapper); natively they are ids.
inline constexpr uint32_t kVoiceModeChat = 1;
inline constexpr uint32_t kVoiceModeLoopback = 2;
struct VoiceEngine_s;
int32_t AudioInitialize();
int32_t VoiceEngineCreate(uint32_t maxLocalTalkers, uint32_t maxRemoteTalkers, const uint32_t* localModes, uint32_t localModeCount, const uint32_t* remoteModes, uint32_t remoteModeCount, VoiceEngine_s** engine);
void VoiceEngineStartLocalProcessingModes(VoiceEngine_s* engine, uint32_t user, const uint32_t* modes, uint32_t count);
void VoiceEngineStopLocalProcessingModes(VoiceEngine_s* engine, uint32_t user, const uint32_t* modes, uint32_t count);
void VoiceEngineStartRemoteProcessingModes(VoiceEngine_s* engine, uint64_t xuid, const uint32_t* modes, uint32_t count);
void VoiceEngineStopRemoteProcessingModes(VoiceEngine_s* engine, uint64_t xuid, const uint32_t* modes, uint32_t count);
void VoiceEngineRegisterLocalTalker(VoiceEngine_s* engine, uint32_t user);
void VoiceEngineUnregisterLocalTalker(VoiceEngine_s* engine, uint32_t user);
uint32_t VoiceEngineRegisterRemoteTalker(VoiceEngine_s* engine, uint64_t xuid);
void VoiceEngineUnregisterRemoteTalker(VoiceEngine_s* engine, uint64_t xuid);
uint32_t VoiceEngineIsHeadsetPresent(VoiceEngine_s* engine, uint32_t user);
uint32_t VoiceEngineIsRemoteTalking(VoiceEngine_s* engine, uint64_t xuid);
uint32_t VoiceEngineGetDataReadyFlags(VoiceEngine_s* engine);
int32_t VoiceEngineGetLocalChatData(VoiceEngine_s* engine, uint32_t user, uint8_t* data, uint32_t* size, uint32_t* packets);
void VoiceEngineSetPlaybackPriority(VoiceEngine_s* engine, uint64_t xuid, uint32_t user, uint32_t priority);
uint32_t VoiceEngineSubmitIncomingChatData(VoiceEngine_s* engine, uint64_t xuid, const uint8_t* data, uint32_t* size);

}  // namespace detip::native::platform::online
