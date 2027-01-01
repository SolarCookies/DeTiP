// live_access, native: the local users' and sessions' fields as the game's modules read them inline, each module under
// the names its pending header declares (some under platform::online, where the live module's types were first
// expected). They are not stage 1 functions, so none is marked. Each is defined over the live module's own layout
// (live_types.h) with exactly the signature the callers use.
//
// Some modules name a live structure by another name: a session (liveSessionInst_s) as a liveSession_s and a session
// user (liveSessionUser_s) as a connection, a player or a peer. Those are opaque views here, the native structure's
// pointers reinterpreted. A session's member group is always liveSessionGroup_s, read through liveSessionInstGetMembers;
// the platform::online names below are the same group behind the platform's opaque types.
//
// Where modules declare one name with different return types, which C++ can not hold in one file, the second spelling
// is in live_access_words.cpp and the third in live_access_views.cpp.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/live/live_support.h"
#include "game/ui/ui_system.h"

namespace detip::native::platform::online {

// The same structures as the platform's online pending headers name them.
struct liveSessionInst_s;
struct liveSessionMember_s;
struct liveSessionUser_s;
struct liveMsgAddress_s;

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveConnection_s;        // a session user
struct liveSessionJoin_s;       // a local user's invite slot
struct liveMsgAddress_s;        // a network address
struct liveSession_s;           // a session

namespace {

constexpr uint32_t kUserConnected = 1;  // liveSessionUser_s.properties bit 0
constexpr uint32_t kNoSession = 100;    // the key of no session

template <typename To, typename From>
To* View(From* from) {
  return reinterpret_cast<To*>(from);
}

template <typename To, typename From>
const To* View(const From* from) {
  return reinterpret_cast<const To*>(from);
}

const liveUserInst_s& User(uint32_t user) {
  return liveUserGroupGetWorkspace()->users[user];
}

liveSessionInst_s* Instance(uint32_t key) {
  return liveSessionGetWorkspace()->instances[key];
}

template <typename Session>
const liveSessionInst_s* Inst(const Session* session) {
  return View<liveSessionInst_s>(session);
}

// The user in a group's slot, null for an empty one.
liveSessionUser_s* SlotUser(const liveSessionGroup_s* group, int32_t slot) {
  return group->slots[slot].member;
}

uint32_t IsConnected(const liveSessionGroup_s* group, int32_t slot) {
  const liveSessionUser_s* const user = SlotUser(group, slot);
  return user != nullptr ? user->properties & kUserConnected : 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The local users (0x82C4AC70): the default user (+4, -1 for none), how many there are (+8), the assess timer (+324) and
// each user (72 bytes from +16).
// ---------------------------------------------------------------------------------------------------------------------

uint32_t liveUserGroupGetFirstUser() {
  return static_cast<uint32_t>(liveUserGroupGetWorkspace()->defaultUser);
}

void liveUserGroupSetFirstUser(uint32_t user) {
  liveUserGroupGetWorkspace()->defaultUser = static_cast<int32_t>(user);
}

int32_t liveUserGroupGetDefault() {
  return liveUserGroupGetWorkspace()->defaultUser;
}

uint32_t liveUserGroupGetLocal() {
  return liveUserGroupGetFirstUser();
}

uint32_t liveUserGroupGetLocalGroup() {
  return liveUserGroupGetFirstUser();
}

int32_t liveUserGroupGetSignedInUser() {
  return liveUserGroupGetDefault();
}

int32_t liveUserGroupGetAnySignedIn() {
  return liveUserGroupGetWorkspace()->numUsers;
}

float liveUserGroupGetTimer() {
  return liveUserGroupGetWorkspace()->timer;
}

float liveUserGroupGetSaveBlockTimer() {
  return liveUserGroupGetTimer();
}

// The user's slot holds one (+0), and whether it is a guest (+4).
int32_t liveUserGroupIsSignedIn(uint32_t user) {
  return User(user).set;
}

uint32_t liveUserIsSignedIn(uint32_t user) {
  return static_cast<uint32_t>(User(user).set);
}

uint32_t liveUserGroupGetMember(uint32_t user) {
  return static_cast<uint32_t>(User(user).set);
}

int32_t liveUserIsInSession(uint32_t user) {
  return User(user).set;
}

uint32_t liveUserGroupGetUserWord4(uint32_t user) {
  return static_cast<uint32_t>(User(user).guest);
}

// The gamertag (+12).
const char16_t* liveUserGroupGetName(uint32_t user) {
  return User(user).tag;
}

const char16_t* liveUserGroupGetUserName(uint32_t user) {
  return User(user).tag;
}

// The XUID (+48).
uint64_t liveUserGroupGetUserXuid(uint32_t user) {
  return User(user).userId;
}

uint64_t liveUserGroupGetUserXuid(int32_t user) {
  return User(static_cast<uint32_t>(user)).userId;
}

// The state, liveUserState_e (+56).
int32_t liveUserGroupGetUserState(uint32_t user) {
  return User(user).state;
}

int32_t liveUserGroupGetSignInState(uint32_t user) {
  return User(user).state;
}

int32_t liveUserGroupGetSigninState(int32_t user) {
  return User(static_cast<uint32_t>(user)).state;
}

// The user's key in the sessions of key 0 (+60) and 1 (+61).
uint8_t liveUserGroupGetSessionKeyByte(uint32_t user) {
  return static_cast<uint8_t>(User(user).sessionKey[0]);
}

// The ui system's user (MeUiSystemInst +44), as the modules that reach it through the live module name it.
uint32_t liveUiSystemGetUser() {
  return ui::uiSystemInstGetUserIndex();
}

uint32_t liveGetLocalUser() {
  return ui::uiSystemInstGetUserIndex();
}

uint32_t liveGetDefaultUser() {
  return ui::uiSystemInstGetUserIndex();
}

// ---------------------------------------------------------------------------------------------------------------------
// The sessions (g_liveSessions, 0x82C4A4D8): their keys (+0), the instance of each key (+20) and the current one (+28).
// ---------------------------------------------------------------------------------------------------------------------

ds::dsList2_s* liveSessionsGetKeys() {
  return &liveSessionGetWorkspace()->keys;
}

ds::dsList2_s* liveSessionsGetKickedList() {
  return liveSessionGetTimedUnits();
}

liveSessionInst_s* liveSessionsGetGroupZero() {
  return Instance(0);
}

liveSessionInst_s* liveSessionsGetGameSession() {
  return Instance(0);
}

// The session of key 0, which every spelling below names.
// The instance slot of a session key (g_liveSessions +20, a word a key), which liveSessionInstCreate fills.
Ptr<liveSessionInst_s>* liveSessionsGetInstanceSlot(uint32_t key) {
  return &liveSessionGetWorkspace()->instances[key];
}

liveSessionInst_s* liveSessionsGetCurrent() {
  return Instance(0);
}

liveSessionInst_s* liveSessionsGetRunning() {
  return Instance(0);
}

// The current session's own key, 100 without one.
uint8_t liveSessionGetCurrentState() {
  const liveSessionInst_s* const session = liveSessionGetWorkspace()->current;
  return static_cast<uint8_t>(session != nullptr ? session->key : kNoSession);
}

// The network of the session of key 1, the competition's: 0 while it has none.
int32_t liveSessionsGetRunningState() {
  const liveSessionInst_s* const session = Instance(1);
  return session != nullptr ? static_cast<int32_t>(session->network) : 0;
}

liveSessionInst_s* liveSessionsGetJoining() {
  return Instance(1);
}

liveSessionInst_s* liveSessionsGetDefault() {
  return liveSessionGetWorkspace()->current;
}

// The session of a key, the current one for kSessionKeyCurrent (101), null for none.
liveSessionInst_s* liveSessionsGetByKey(uint32_t key) {
  return SessionInst(key);
}

liveSessionInst_s* liveSessionsGetInstance(uint32_t key) {
  return liveSessionsGetByKey(key);
}

int32_t liveSessionGetPredictableAnims() {
  const liveSessionInst_s* const session = liveSessionGetWorkspace()->current;
  return session != nullptr ? static_cast<int32_t>(session->group.remoteUserTotal) : 0;
}

uint32_t liveSessionsCurrentWaitsForHost() {
  const liveSessionInst_s* const session = Instance(0);
  return session != nullptr && session->mode != 0 && session->hosting == 0 ? 1u : 0u;
}

bool liveSessionIsOthersRunning() {
  const liveSessionInst_s* const session = Instance(0);
  return session != nullptr && session->mode != 0 && session->isMultiplayerGame != 0 && session->hosting == 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// A session's fields
// ---------------------------------------------------------------------------------------------------------------------

// The network (+0) and the key (+4).
int32_t liveSessionInstGetType(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->network);
}

int32_t liveSessionGetType(const liveSession_s* session) {
  return static_cast<int32_t>(Inst(session)->network);
}

// The network (+0) as the competition's callers read it (1 Xbox Live, 2 system link).
uint32_t liveSessionInstGetKind(const liveSessionInst_s* session) {
  return session->network;
}

// Its multiplayer game word (+0x1EC), which the competition's manager sets for the session it hosts (meCompeteCreate).
void liveSessionInstSetCompetition(liveSessionInst_s* session, uint32_t value) {
  session->isMultiplayerGame = static_cast<int32_t>(value);
}

uint32_t liveSessionInstGetKey(const liveSessionInst_s* session) {
  return session->key;
}

uint32_t liveSessionInstGetLocalUser(const liveSessionInst_s* session) {
  return session->key;
}

// The state (+12), liveSessionInstState_e.
int32_t liveSessionInstGetMode(const liveSessionInst_s* session) {
  return session->mode;
}

int32_t liveSessionInstGetJoined(const liveSessionInst_s* session) {
  return session->mode;
}

int32_t liveSessionGetState(const liveSession_s* session) {
  return Inst(session)->mode;
}

// The public places open (+144).
int32_t liveSessionInstGetPublicPlaces(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->publicSlots);
}

// The private places open (+136), and the group's add count (+452) and remote user total (+456), which the couch join
// reads as the places and the places in use.
int32_t liveSessionInstGetPrivatePlaces(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->privateSlots);
}

uint32_t liveSessionInstGetPlaces(const liveSessionInst_s* session) {
  return session->group.addCount;
}

uint32_t liveSessionInstGetPlacesUsed(const liveSessionInst_s* session) {
  return session->group.remoteUserTotal;
}

// Whether this box hosts it (+484), under every name the modules gave the word.
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session) {
  return session->hosting;
}

int32_t liveSessionInstGetHosting(const liveSessionInst_s* session) {
  return session->hosting;
}

// Its start requested word (+0x1E8), which the session's tick acts on; the competition border sets it when the host
// starts the show (CompetitionBorder__GameMessageHandler, 0x825E9410). The guest writes through the current session
// without a check; natively no current session is left alone.
void liveSessionInstSetStartRequested(liveSessionInst_s* session, int32_t requested) {
  if (session != nullptr) {
    session->startRequested = requested;
  }
}

// Its XSession handle (+0x50), which the leaderboards read as the session's user: none (0) until the session is made
// on Live, and the handle their writes flush.
uint32_t liveSessionInstGetUser(const liveSessionInst_s* session) {
  return session->handle;
}

int32_t liveSessionInstGetEnding(const liveSessionInst_s* session) {
  return session->hosting;
}

int32_t liveSessionInstGetResultsReady(const liveSessionInst_s* session) {
  return session->hosting;
}

uint32_t liveSessionInstGetWord484(const liveSessionInst_s* session) {
  return static_cast<uint32_t>(session->hosting);
}

int32_t liveSessionGetShopLocal(const liveSessionInst_s* session) {
  return session->hosting;
}

// Whether it is a multiplayer game (+492).
int32_t liveSessionInstGetIsMultiplayerGame(const liveSessionInst_s* session) {
  return session->isMultiplayerGame;
}

int32_t liveSessionInstGetMultiplayer(const liveSessionInst_s* session) {
  return session->isMultiplayerGame;
}

int32_t liveSessionInstGetPlaying(const liveSessionInst_s* session) {
  return session->isMultiplayerGame;
}

uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session) {
  return static_cast<uint32_t>(session->isMultiplayerGame);
}

void liveSessionInstSetWord492(liveSessionInst_s* session, uint32_t value) {
  session->isMultiplayerGame = static_cast<int32_t>(value);
}

// Whether it is open for joining (+496) and the seconds to its next update (+504).
int32_t* liveSessionInstGetOpenForJoining(liveSessionInst_s* session) {
  return &session->openForJoining;
}

int32_t* liveSessionInstGetSyncState(liveSessionInst_s* session) {
  return &session->openForJoining;
}

float* liveSessionInstGetUpdateTimer(liveSessionInst_s* session) {
  return &session->updateTimer;
}

float* liveSessionInstGetSyncTimer(liveSessionInst_s* session) {
  return &session->updateTimer;
}

// The host's key (+508).
int32_t liveSessionInstGetHostMember(const liveSessionInst_s* session) {
  return session->hostKey;
}

uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session) {
  return static_cast<uint8_t>(session->hostKey);
}

uint32_t liveSessionGetLocalUserKey(const liveSession_s* session) {
  return static_cast<uint32_t>(static_cast<int32_t>(Inst(session)->hostKey));
}

// The connection lost (+664), which the live controller reads as cursors let in.
int32_t liveSessionInstGetCursorsAllowed(const liveSessionInst_s* session) {
  return session->lostConnection;
}

uint32_t* liveSessionInstGetEnding(liveSessionInst_s* session) {
  return reinterpret_cast<uint32_t*>(&session->lostConnection);
}

// The host's address (+116).
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session) {
  return View<liveMsgAddress_s>(&session->hostAddress);
}

const liveNetworkAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session) {
  return &session->hostAddress;
}

// The host migration's callbacks (+612).
ds::dsPageList_s* liveSessionInstGetRequests(liveSessionInst_s* session) {
  return &session->hostMigration.callbacks;
}

// ---------------------------------------------------------------------------------------------------------------------
// A session's members: its group (+176), how many it has (+452 and +456 of the session) and its remote boxes' keys (how
// many +460, each a byte from +468)
// ---------------------------------------------------------------------------------------------------------------------

int32_t liveSessionInstGetWord1C4(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->group.addCount);
}

int32_t liveSessionInstGetWord1C8(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->group.remoteUserTotal);
}

int32_t liveSessionInstGetTimed(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->group.remoteUserTotal);
}

uint32_t liveSessionInstGetReady(const liveSessionInst_s* session) {
  return session->group.remoteUserTotal;
}

int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session) {
  return static_cast<int32_t>(session->group.uniqueRemoteCount);
}

int32_t liveSessionGetMemberCount(const liveSession_s* session) {
  return static_cast<int32_t>(Inst(session)->group.uniqueRemoteCount);
}

uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index) {
  return static_cast<uint8_t>(session->group.uniqueRemoteKeys[index]);
}

uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, uint32_t index) {
  return static_cast<uint8_t>(session->group.uniqueRemoteKeys[index]);
}

uint8_t liveSessionInstGetMemberOfSlot(const liveSessionInst_s* session, int32_t slot) {
  return static_cast<uint8_t>(session->group.uniqueRemoteKeys[slot]);
}

uint8_t liveSessionGetMemberSlot(const liveSession_s* session, uint32_t index) {
  return static_cast<uint8_t>(Inst(session)->group.uniqueRemoteKeys[index]);
}

uint32_t liveSessionInstGetFirstMemberKey(const liveSessionInst_s* session) {
  return static_cast<uint8_t>(session->group.uniqueRemoteKeys[0]);
}

// Whether a message address is set (liveNetworkAddress_s.addressSet, +0x10), read inline.
uint32_t liveMsgAddressIsSet(const liveMsgAddress_s* address) {
  return static_cast<uint32_t>(View<liveNetworkAddress_s>(address)->addressSet);
}

// A local user's invite slot of the session workspace (92 bytes from +0x30 of g_liveSessions), which the garden fills as
// it takes a competition's join: the opaque view the garden's pending header lays out.
liveSessionJoin_s* liveSessionsGetJoin(uint32_t user) {
  return View<liveSessionJoin_s>(&liveSessionGetWorkspace()->invites[user]);
}

// The session's member group (+0x0B0), which the guest reads inline. The one accessor every module uses for it.
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session) {
  return &session->group;
}

liveSessionGroup_s* liveSessionGetMembers(liveSession_s* session) {
  return liveSessionInstGetMembers(View<liveSessionInst_s>(session));
}

int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member) {
  return static_cast<int32_t>(IsConnected(&session->group, member));
}

int32_t liveSessionGroupIsConnected(const liveSessionGroup_s* group, int32_t member) {
  return static_cast<int32_t>(IsConnected(group, member));
}

int32_t liveSessionGroupGetPlaying(const liveSessionGroup_s* group) {
  return static_cast<int32_t>(group->addCount);
}

uint32_t liveSessionGroupGetInvited(const liveSessionGroup_s* group, int32_t member) {
  return group->slots[member].join;
}

liveSessionInst_s* liveSessionGroupGetSession(const liveSessionGroup_s* group) {
  return group->inst;
}

liveSessionUser_s* liveSessionInstGetMemberUser(liveSessionInst_s* session, int32_t index) {
  return SlotUser(&session->group, index);
}

uint64_t liveSessionInstGetMemberXuid(liveSessionInst_s* session, int32_t member) {
  return SlotUser(&session->group, member)->id;
}

liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t index) {
  return SlotUser(group, index);
}

// A member's key in the competition session (its member key of session key 1, +0xDB29), which the lobby's random seeds
// are kept by (supportPinataCompetitionGetRandomNumberSeeds).
uint32_t liveSessionUserGetSeedKey(liveSessionUser_s* user) {
  return static_cast<uint8_t>(user->memberKeys[1]);
}

const liveConnection_s* liveSessionGroupGetConnection(liveSessionGroup_s* members, int8_t member) {
  return View<liveConnection_s>(SlotUser(members, member));
}

// ---------------------------------------------------------------------------------------------------------------------
// A session user's fields, the same for a connection
// ---------------------------------------------------------------------------------------------------------------------

uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user) {
  return &user->properties;
}

uint32_t liveConnectionGetFlags(const liveConnection_s* connection) {
  return View<liveSessionUser_s>(connection)->properties;
}

uint64_t liveSessionUserGetXuid(const liveSessionUser_s* user) {
  return user->id;
}

uint32_t liveSessionUserGetGuest(const liveSessionUser_s* user) {
  return user->slot;
}

uint32_t liveSessionUserGetSetUp(const liveSessionUser_s* user) {
  return user->slot;
}

const char16_t* liveSessionUserGetName(const liveSessionUser_s* user) {
  return user->name;
}

const char16_t* liveConnectionGetGamerTag(const liveConnection_s* connection) {
  return View<liveSessionUser_s>(connection)->name;
}

// A connection's user index (+0x3C), which the competition hud compares with the ui's user.
uint32_t liveConnectionGetUser(const liveConnection_s* connection) {
  return View<liveSessionUser_s>(connection)->valueA;
}

// The words the huds read inline from a connection's talkers. The co-op hud reads them as voice: the own player's
// headset (+240), muted (+244) and talking volume (+248) from its local talker, a remote player's talking (+384),
// headset (+388) and muted (+392) and whether a local user muted it (+396, two words a user) from its remote talker. The
// competition hud reads the same words as its race state (racing, finished, speed) and show state (flags +376, may
// judge, active, done, and per local user judged and reviewed) (CompetitionHud__OnTick, 0x825E9C48). Voice is always
// muted natively (live_online_voice.cpp), so the voice words stay 0.
namespace {

const liveVoiceLocalTalker_s& Local(const liveConnection_s* connection) {
  return View<liveSessionUser_s>(connection)->localTalker;
}

const liveVoiceRemoteTalker_s& Remote(const liveConnection_s* connection) {
  return View<liveSessionUser_s>(connection)->remoteTalker;
}

// A local user's pair of words (+396 on), 0 for no local user (the guest reads past the pairs for user -1).
uint32_t RemoteUserWord(const liveConnection_s* connection, uint32_t user, uint32_t word) {
  return user < kLocalUsers && word < 2 ? Remote(connection).mutedBy[user][word] : 0u;
}

}  // namespace

uint32_t liveConnectionGetOwnHeadset(const liveConnection_s* connection) {
  return Local(connection).headset;
}

int32_t liveConnectionGetOwnMuted(const liveConnection_s* connection) {
  return static_cast<int32_t>(Local(connection).setting);
}

float liveConnectionGetOwnVolume(const liveConnection_s* connection) {
  return Local(connection).timerA;
}

uint32_t liveConnectionGetTalking(const liveConnection_s* connection) {
  return Remote(connection).talking;
}

uint32_t liveConnectionGetHeadset(const liveConnection_s* connection) {
  return Remote(connection).flagA;
}

int32_t liveConnectionGetMuted(const liveConnection_s* connection) {
  return static_cast<int32_t>(Remote(connection).flagB);
}

uint32_t liveConnectionGetMutedBy(const liveConnection_s* connection, uint32_t user, uint32_t word) {
  return RemoteUserWord(connection, user, word);
}

uint32_t liveConnectionGetRacing(const liveConnection_s* connection) {
  return Local(connection).headset;
}

int32_t liveConnectionGetRaceFinished(const liveConnection_s* connection) {
  return static_cast<int32_t>(Local(connection).setting);
}

float liveConnectionGetRaceSpeed(const liveConnection_s* connection) {
  return Local(connection).timerA;
}

uint32_t liveConnectionGetShowFlags(const liveConnection_s* connection) {
  return Remote(connection).flags;
}

uint32_t liveConnectionGetShowMayJudge(const liveConnection_s* connection) {
  return Remote(connection).talking;
}

uint32_t liveConnectionGetShowActive(const liveConnection_s* connection) {
  return Remote(connection).flagA;
}

int32_t liveConnectionGetShowDone(const liveConnection_s* connection) {
  return static_cast<int32_t>(Remote(connection).flagB);
}

uint32_t liveConnectionGetShowJudged(const liveConnection_s* connection, uint32_t user) {
  return RemoteUserWord(connection, user, 0);
}

uint32_t liveConnectionGetShowReviewed(const liveConnection_s* connection, uint32_t user) {
  return RemoteUserWord(connection, user, 1);
}

uint32_t liveSessionUserGetPad(const liveSessionUser_s* user) {
  return user->valueA;
}

uint32_t liveSessionUserGetOwner(const liveSessionUser_s* user) {
  return user->valueA;
}

uint32_t* liveSessionUserGetInSession(liveSessionUser_s* user, uint32_t key) {
  return &user->inSession[key];
}

uint32_t* liveSessionUserGetConfirmed(liveSessionUser_s* user) {
  return &user->inSession[1];
}

int8_t liveSessionUserGetBoxKey(const liveSessionUser_s* user) {
  return user->memberKeys[0];
}

uint8_t liveUserGetSessionKey(const void* user) {
  return static_cast<uint8_t>(static_cast<const liveSessionUser_s*>(user)->memberKeys[0]);
}

uint8_t liveSessionUserGetMemberKey(const liveSessionUser_s* user) {
  return static_cast<uint8_t>(user->memberKeys[1]);
}

uint8_t liveMsgsPeerGetKey(const void* peer) {
  return liveSessionUserGetMemberKey(static_cast<const liveSessionUser_s*>(peer));
}

liveMsgAddress_s* liveSessionUserGetJoinAddress(liveSessionUser_s* user) {
  return View<liveMsgAddress_s>(&user->addresses[1]);
}

// ---------------------------------------------------------------------------------------------------------------------
// The live module itself
// ---------------------------------------------------------------------------------------------------------------------

// The state (0x83D3C8A0, liveMainState_e), 2 while signed in to Live.
int32_t liveGetState() {
  return static_cast<int32_t>(liveMainGetWorkspace()->state);
}

int32_t liveNetGetStringVerifyMode() {
  return liveGetState();
}

// Its network (+8), which the title screen reads as the pad whose sign in it runs.
uint32_t liveMainWorkspaceGetPad() {
  return liveMainGetWorkspace()->network;
}

// The inbox's white noise word (0x83D3C938, +8 of the inbox): a bit per session key whose white noise handlers run, the only time the
// asset loads from other boxes start.
uint32_t liveMsgsInboxGetHandleWhiteNoise() {
  return liveMsgsInboxGetWorkspace()->handleWhiteNoise;
}

// The same word for writing: the competition's manager sets bit 1 for the competition session (key 1) it hosts, and the
// loading border clears the low two bits.
uint32_t* liveMsgsInboxGetSessionFlags() {
  return &liveMsgsInboxGetWorkspace()->handleWhiteNoise;
}

// The system link's mode (0x82C4AC44), 2 while the network is linked. The gossip reads it as the box's sign in state.
int32_t liveSystemLinkGetMode() {
  return static_cast<int32_t>(liveSystemLinkGetWorkspace()->mode);
}

int32_t liveGetSignInState() {
  return liveSystemLinkGetMode();
}

// The live main workspace's state (0x83D3C8A0), 2 while signed in to Live and connected, as the gossip reads it.
int32_t liveGetConnectionState() {
  return liveGetState();
}

// The share of the network in use and the interval scale, the lowest two of the users' qualities.
float liveGetNetworkLoad() {
  return liveSessionUsersGetWorkspace()->qualityLowest;
}

float liveGetIntervalScale() {
  return liveSessionUsersGetWorkspace()->qualityLowest;
}

}  // namespace detip::native::live

namespace detip::native::platform::online {

namespace {

live::liveSessionInst_s* Own(liveSessionInst_s* session) {
  return reinterpret_cast<live::liveSessionInst_s*>(session);
}

const live::liveSessionInst_s* Own(const liveSessionInst_s* session) {
  return reinterpret_cast<const live::liveSessionInst_s*>(session);
}

live::liveSessionUser_s* Own(liveSessionUser_s* user) {
  return reinterpret_cast<live::liveSessionUser_s*>(user);
}

const live::liveSessionGroup_s* Own(const liveSessionMember_s* members) {
  return reinterpret_cast<const live::liveSessionGroup_s*>(members);
}

liveSessionInst_s* Online(live::liveSessionInst_s* session) {
  return reinterpret_cast<liveSessionInst_s*>(session);
}

}  // namespace

// The same accessors under the platform's names.
int32_t liveNetGetStarted() {
  return live::liveMainGetWorkspace()->tickEnabled;
}

// The outbox's sending this frame (0x83D3C8F0, +4 of the outbox), which the avatars' net sync reads as a force to run
// the join tick whatever the session.
int32_t liveNetGetForceJoinTick() {
  return live::liveMsgsOutboxGetWorkspace()->sendingThisFrame;
}

int32_t liveUserGroupGetDefault() {
  return live::liveUserGroupGetDefault();
}

uint32_t liveUserGroupGetMember(uint32_t user) {
  return live::liveUserGroupGetMember(user);
}

uint64_t liveUserGroupGetUserXuid(uint32_t user) {
  return live::liveUserGroupGetUserXuid(user);
}

const char16_t* liveUserGroupGetGamertag(uint32_t user) {
  return live::liveUserGroupGetName(user);
}

liveSessionInst_s* liveSessionsGetByKey(uint32_t key) {
  return Online(live::liveSessionsGetByKey(key));
}

liveSessionInst_s* liveSessionsGetCurrentGroup() {
  return Online(live::liveSessionsGetDefault());
}

uint32_t liveSessionInstGetKey(const liveSessionInst_s* session) {
  return live::liveSessionInstGetKey(Own(session));
}

int32_t liveSessionInstGetState(const liveSessionInst_s* session) {
  return live::liveSessionInstGetMode(Own(session));
}

int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session) {
  return live::liveSessionInstGetIsHost(Own(session));
}

uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session) {
  return live::liveSessionInstGetWord492(Own(session));
}

uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session) {
  return live::liveSessionInstGetOwnMember(Own(session));
}

int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session) {
  return live::liveSessionInstGetMemberCount(Own(session));
}

uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index) {
  return live::liveSessionInstGetMemberKey(Own(session), index);
}

uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index) {
  return live::liveSessionInstGetMemberKey(Own(session), index);
}

liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session) {
  return reinterpret_cast<liveSessionMember_s*>(&Own(session)->group);
}

liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session) {
  return reinterpret_cast<liveMsgAddress_s*>(&Own(session)->hostAddress);
}

const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session) {
  return reinterpret_cast<const liveMsgAddress_s*>(&Own(session)->hostAddress);
}

liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member) {
  return reinterpret_cast<liveMsgAddress_s*>(live::liveSessionGroupGetAddress(const_cast<live::liveSessionGroup_s*>(Own(members)), static_cast<uint32_t>(member)));
}

// Sending: the header word is 0 from every caller, no header.
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, [[maybe_unused]] uint32_t header, const void* data, uint32_t bits, uint32_t sendNow) {
  return live::liveSessionGroupSendMessage(Own(session), sendToType, memberKey, a, msgId, properties, nullptr, static_cast<const uint8_t*>(data), bits, sendNow);
}

void liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, [[maybe_unused]] uint32_t header, const void* data, uint32_t bits) {
  live::liveSessionSendMessage(sessionKey, sendToType, memberKey, a, msgId, properties, nullptr, static_cast<const uint8_t*>(data), bits);
}

liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member) {
  return reinterpret_cast<liveSessionUser_s*>(Own(members)->slots[member].member.get());
}

int32_t liveSessionMembersGetPlaying(const liveSessionMember_s* members) {
  return static_cast<int32_t>(Own(members)->addCount);
}

liveSessionInst_s* liveSessionMembersGetSession(const liveSessionMember_s* members) {
  return Online(Own(members)->inst);
}

uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user) {
  return live::liveSessionUserGetFlags(Own(user));
}

uint32_t* liveSessionUserGetInSession(liveSessionUser_s* user, uint32_t key) {
  return live::liveSessionUserGetInSession(Own(user), key);
}

int8_t liveSessionUserGetBoxKey(const liveSessionUser_s* user) {
  return live::liveSessionUserGetBoxKey(reinterpret_cast<const live::liveSessionUser_s*>(user));
}

// The network link's state (g_netLinkState, 0x82C4AC44: the system link's mode), 2 while the network is linked, as
// the competition's options read it.
uint32_t GetNetLinkState() {
  return static_cast<uint32_t>(live::liveSystemLinkGetMode());
}

}  // namespace detip::native::platform::online
