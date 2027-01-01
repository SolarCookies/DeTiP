#pragma once

// Online services, in place of Xbox Live: sign in, friends, sessions, achievements, presence, leaderboards and the
// marketplace. By default everything is local only. Every player is signed in locally and never online, there are no
// sessions to find or join, and what would be sent to a service is dropped. The game takes the same paths it took on a
// console that was offline.
//
// With a Live service chosen (SetLiveService, the setting online.live) the first player is signed in to Xbox Live
// instead, and their friends come from RexLiveless (platform_guide.h): the game then takes its Live paths, such as the
// friends list a crate is sent from (docs/native_guide.md). Signed in to a RexLiveless server, the crates go to real
// friends through it (game/live/live_xts_local.cpp) and the achievements are reported to it. There are no sessions yet.
//
// The server knows the native program as its own game, kOnlineTitleId, apart from the recompilation's Viva Pinata:
// Trouble in Paradise (platform_files.h kTitleId, which the saves and the game's own checks keep): neither finds,
// joins or sends crates to the other's players.
//
// Offline, the player is the local profile: the offline XUID rexglue's profile has (kLocalXuid) and the name "User".
// Signed in to Live, the game sees the RexLiveless account's XUID and gamertag instead, as the recompilation does
// through RexLiveless, so every player in a session has their own. The saves stay under the offline XUID
// (GetOfflineXuid), as a console keeps a profile's content, so signing in never moves them.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "platform/platform_win32.h"

namespace detip::native::platform::online {

// The offline profile of the one local player: its XUID (rexglue's offline profile's, the folder its saves are under)
// and its name.
inline constexpr uint64_t kLocalXuid = 0xB13EBABEBABEBABEull;
inline constexpr const char* kLocalGamertag = "User";

// The title id the online service knows the native program (DeTiP) by, everywhere it keys a game: presence, sessions,
// invites, crates, achievements and leaderboards. "DE71" is no publisher's code, so no real title has it. The server's
// own constant is DETIP_TITLE_ID, in the RexLiveless server's title_variants.ts.
inline constexpr uint32_t kOnlineTitleId = 0xDE71085F;
// The title's SPA (its stats schema, the XEX's title resource), as the install keeps it under the content folder.
inline constexpr std::string_view kSpaFile = "live/spa.xdbf";
// Its name on the service, the player's presence while they play.
inline constexpr std::string_view kOnlineTitleName = "Viva Pi\u00f1ata: Trouble in Paradise (DeTiP)";

// One profile setting read for a user (XUserReadProfileSettings of one setting): where its value came from (0 when the
// profile has none) and its integer value.
struct ProfileSetting_s {
  uint32_t source;
  int32_t value;
};

// ReadProfileSetting(user, settingId, setting) (stands for XUserReadProfileSettings, sub_82938538): 0 when read.
uint32_t ReadProfileSetting(uint32_t user, uint32_t settingId, ProfileSetting_s* setting);

enum class SignInState : uint8_t {
  kNotSignedIn,      // no profile in this slot
  kSignedInLocally,  // a profile, offline
  kSignedInOnline,   // a profile signed in to Xbox Live: the first slot's, with a Live service
};

// What stands in for Xbox Live. kNone: nobody is signed in to Live (the default, as before). kMock: the first player is,
// with RexLiveless's mock backend's canned friends; nothing leaves the PC. kServer: the first player is, to a
// RexLiveless server, with their real friends.
enum class LiveService : uint8_t {
  kNone,
  kMock,
  kServer,
};

// Set once at the start, before the game asks who is signed in (the settings online.live and online.server,
// game/settings). server: kServer's "http(s)://host:port", empty for the RexLiveless server.
void SetLiveService(LiveService service, std::string server = {});

// Gives the network this device's own identity. Once, after the platform's start and before anything else here: two
// devices that look the same on the network drop each other's messages, and a host name does not tell them apart (every
// Steam Deck is "steamdeck", most phones "localhost"). The identity is a random one, kept in the player's folder. On
// Windows, which gives each PC a name of its own, the name stays the identity, so a PC keeps the XUID it always had.
void PrepareNetwork();

// System Link without a Live account (the setting online.system_link): the player's XUID on System Link this run, 0
// when it is off. Set once at the start with the Live service. While it is set the network is up (a cable in) and a
// player not signed in to Live is this XUID to the game, so two offline players in one System Link game are two
// players; their saves stay under the offline XUID.
void SetSystemLinkXuid(uint64_t xuid);
uint64_t GetSystemLinkXuid();
// A System Link XUID for this copy of the program: the offline XUID's high 16 bits (its type bits, which the game
// checks) over the low 48 bits of this copy's network address (made from the device's identity, PrepareNetwork, and
// the port slot each copy on one device takes). Stable across runs on one device and slot.
uint64_t MakeSystemLinkXuid();
LiveService GetLiveService();
const std::string& GetLiveServer();

// The first slot has the local player, signed in to Live when there is a Live service and they did not back out of its
// sign in; the others have nobody. A player still signing in counts as signed in, so the state the game sees does not
// change once the account is known.
SignInState GetSignInState(uint32_t user);
// The XUID of the player in a slot, 0 for none: the Live account's once it is signed in, else the System Link XUID
// when System Link is on, else the offline profile's.
uint64_t GetXuid(uint32_t user);
// The offline profile's XUID of the player in a slot, 0 for none: what their saves are kept under.
uint64_t GetOfflineXuid(uint32_t user);
// The player's name, empty for none: the Live account's gamertag once it is signed in, else the offline profile's.
std::string GetGamertag(uint32_t user);

// Whether there is a connection to the online service. Always false.
bool IsOnline();
// Whether the player may play online, use voice, see user content: a player signed in to Live may.
bool CanPlayOnline(uint32_t user);

// XFriendsCreateEnumerator(user, start, count, bufferSize, handle) and XEnumerate of its handle: the friends of a
// player signed in to Live, as the console's XONLINE_FRIEND records (FriendRecord_s), from the Live service
// (platform_guide.h ReadFriends). An enumeration step is pending (ERROR_IO_PENDING in the async state) until the service
// has the list; it then ends with the records written and their count, from the frame that brought them. The step after
// the last answers ERROR_FUNCTION_FAILED with the extended error ERROR_NO_MORE_FILES, as the console does. Closing the
// handle (HandleClose) while a step is pending drops it: nothing is written after.
#pragma pack(push, 4)
struct FriendRecord_s {
  uint64_t xuid;
  char gamertag[16];
  uint32_t state;              // kFriendOnline and the rest
  uint64_t sessionId;
  uint32_t titleId;
  uint64_t userTime;
  uint64_t inviteSessionId;
  uint64_t inviteTime;
  uint32_t presenceLength;     // characters of presence
  char16_t presence[64];
};
#pragma pack(pop)
static_assert(sizeof(FriendRecord_s) == 196);

inline constexpr uint32_t kFriendOnline = 0x00000001;           // XONLINE_FRIENDSTATE_FLAG_ONLINE
inline constexpr uint32_t kFriendOnXbox360 = 0x00001000;        // XONLINE_FRIENDSTATE_ENUM_CONSOLE_XBOX360

uint32_t FriendsEnumeratorCreate(uint32_t user, uint32_t start, uint32_t count, uint32_t* bufferSize, Handle* handle);
// False when handle is no friends enumerator; else *result is XEnumerate's.
bool FriendsEnumerate(Handle handle, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async, uint32_t* result);

// An enumeration of one step (the leaderboards' stats enumerators, XUserCreateStatsEnumeratorBy*): its first XEnumerate
// runs `step`, which fills the buffer and answers its result and the items it gave; on a worker thread when the
// enumeration has an async state (pending until the step is done), else at once. Every later step answers the end
// (ERROR_NO_MORE_FILES), as the console's do. Closed (HandleClose) like any handle.
using EnumeratorStep = std::function<uint32_t(void* buffer, uint32_t bufferSize, uint32_t* items)>;
Handle OneStepEnumeratorCreate(EnumeratorStep step);
// False when handle is no such enumerator; else *result is XEnumerate's.
bool OneStepEnumerate(Handle handle, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async, uint32_t* result);

// Sessions: none are made, found or joined.
struct SessionInfo {
  uint64_t id = 0;
  uint32_t openSlots = 0;
  uint32_t filledSlots = 0;
};
bool CreateSession(uint32_t user, uint32_t slots, SessionInfo& session);
uint32_t FindSessions(uint32_t user, SessionInfo* results, uint32_t maxResults);
bool JoinSession(uint32_t user, const SessionInfo& session);
void LeaveSession(uint32_t user);
bool InSession();

// Achievements: none are written to a service; false (not awarded online) every time.
bool AwardAchievement(uint32_t user, uint32_t achievementId);
// Rich presence: dropped.
void SetPresence(uint32_t user, uint32_t presenceId);
// Leaderboards: writes are dropped, reads find no rows.
void WriteLeaderboard(uint32_t user, uint32_t board, int64_t score);
uint32_t ReadLeaderboard(uint32_t board, uint32_t first, uint32_t count);
// Marketplace: no offers, nothing bought.
uint32_t MarketplaceOfferCount();

}  // namespace detip::native::platform::online
