#pragma once

// The console's guide, from RexLiveless (thirdparty/RexLiveless, built without rexglue: its
// include/rexglue_guide/native.h): the on-screen keyboard XShowKeyboardUI shows, and with a Live service
// (platform_online.h SetLiveService) the Guide itself, which signs the player in to Live and has their friends, messages,
// achievements, leaderboards and profile. Start and Back pressed together open and close it, or F9. Signed in to a
// server RexLiveless carries the game's crates and takes the player's achievements too. No SDL or RexLiveless type
// shows here.
//
//   platform::guide::Init(render::overlay::CreateImage, render::overlay::DestroyImage);   // after platform::imgui::Init
//   each frame, inside ImGui's: platform::guide::Frame();
//   platform::guide::Shutdown();
//
// They read the frame's input as the game does (platform_input.h): the controls, the keys, the mouse and the game
// clock, which a recording keeps and a replay gives back, so a replay types the same text. While one is up the pads
// are held and the keyboard types instead of pressing pad controls; after it closes they stay held until the press
// that closed it is let go.
//
// The Switch has all of it but the keyboard, which is the system's own.
//
// Without the RexLiveless submodule checked out (DETIP_NATIVE_REXLIVELESS unset) there is no keyboard but the Switch's:
// ShowKeyboard answers false and the caller takes the default text as typed. Nor are there friends: ReadFriends answers false.

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

namespace detip::native::platform::guide {

using CreateTexture = ImTextureID (*)(uint32_t width, uint32_t height, const uint8_t* rgba);
using DestroyTexture = void (*)(ImTextureID texture);

// After the ImGui context and platform::imgui::Init, before the first frame: the guide's fonts added to the atlas, and
// the renderer's texture calls for its button icons. With a Live service the player's sign in starts too: RexLiveless's
// mock backend (its account kept in the folder rexliveless beside the executable), finishing a game second later; or a
// RexLiveless server as kOnlineTitleId, the account remembered in <save root>\rexliveless, else asked for on the
// sign-in screen (Create New Profile, Sign In With Existing Profile or Play Offline).
void Init(CreateTexture create, DestroyTexture destroy);
void Shutdown();

// Once a frame, between ImGui::NewFrame and ImGui::Render, over everything else the program draws.
void Frame();

// True while the Guide, a keyboard or a message box is up or about to open, and until its closing press is let go.
bool IsOpen();

// The text the player typed, or nullopt when they cancelled.
using KeyboardDone = std::function<void(std::optional<std::u16string> text)>;

// XShowKeyboardUI's keyboard for the player at `user`: opens with the next frame, starting from defaultText, with
// room for maxLength characters. done is called once, from a later Frame (or Shutdown). False when there is no keyboard
// (done is not called then).
bool ShowKeyboard(uint32_t user, const std::u16string& title, const std::u16string& description, const std::u16string& defaultText, uint32_t maxLength, bool masked, KeyboardDone done);

// A friend of the player signed in to Live.
struct Friend {
  uint64_t xuid = 0;
  std::string gamertag;    // as the console's records keep it: up to 15 characters
  bool online = false;
  std::u16string status;   // what they are doing, while online
};

using FriendsDone = std::function<void(std::vector<Friend> friends)>;

// The friends of the player signed in to Live: done is called once, from the first frame the Live service has them
// (or Shutdown, with none). They come on the game clock, so a replay has them at the same frame. False when there is no
// Live service (done is not called then).
bool ReadFriends(FriendsDone done);

// A crate (the game's gift to a friend) as the Live service hands it over.
struct Crate {
  uint64_t fromXuid = 0;
  std::string from;           // the sender's gamertag
  std::u16string description;
  std::vector<uint8_t> data;
};

// A crate sent to a friend through the Live service: done is called once, from a later frame, with whether the
// service took it. The mock takes every crate. False when there is no Live service (done is not called then).
using CrateSent = std::function<void(bool sent)>;
bool SendCrate(uint64_t to, const std::u16string& description, std::vector<uint8_t> data, CrateSent done);

// Up to max of the crates waiting for the player, handed over, and how many more wait: done is called once, from a
// later frame (ok false when the service could not be asked). The mock holds none. False without a Live service.
using CratesReceived = std::function<void(bool ok, std::vector<Crate> crates, uint32_t waiting)>;
bool ReceiveCrates(uint32_t max, CratesReceived done);

// A photo submitted to the title's own service (XTS_PhotoSubmit): the game's photo record and the JPEG, kept by the Live
// service. done is called once, from a later frame, with whether the service took it and its id for the photo. The
// mock takes every photo. False when there is no Live service (done is not called then).
using PhotoSubmitted = std::function<void(bool ok, uint32_t id)>;
bool SubmitPhoto(std::vector<uint8_t> stats, std::vector<uint8_t> jpeg, PhotoSubmitted done);

// An achievement the player unlocked now, reported to the Live service (once each, when it can be reached).
void ReportAchievement(uint32_t achievementId);

// A player's gamer card as the Live service knows it: the player signed in, or one of their friends. None for anyone
// else, or without a Live service. Any thread.
struct Gamercard {
  uint64_t xuid = 0;
  std::string gamertag;
  uint32_t gamerscore = 0;
  std::string motto;
  bool online = false;
  std::string status;
};
std::optional<Gamercard> FindGamercard(uint64_t xuid);

// A system screen the guide has no page for (a gamer card, the marketplace, a sign in prompt) shown as a message box
// over the game: a title, a body and its buttons. As a console's guide does, the game hears the system UI open
// (XN_SYS_UI 1) at once and close (XN_SYS_UI 0) from the frame the player answers, done being called then with the
// button pressed (-1 backed out). Both come on the game clock and the pads' input, so a replay sees them at the same
// frames. False when the guide is not running (nothing is posted then).
inline constexpr uint32_t kNotifySystemUi = 0x00000009;
using MessageDone = std::function<void(int pressed)>;
bool ShowSystemMessage(std::string title, std::string body, std::vector<std::string> buttons, MessageDone done = {});

// The account signed in to the Live service: its xuid and gamertag once the sign in is done; none while it is still
// under way, after the player backed out of it, or without a Live service. Any thread.
struct Account {
  uint64_t xuid = 0;
  std::string gamertag;
};
std::optional<Account> LiveAccount();

// Whether the player chose to play offline, or signed out: they can sign in later, in the Guide. Any thread.
bool LiveSignInCancelled();

// What the game is told once the account has signed in, and when it changes or signs out (from Frame; a Live listener
// made later is told at once, platform_win32_system.cpp): XN_SYS_SIGNINCHANGED for the first player, and
// XN_LIVE_CONNECTIONCHANGED with XONLINE_S_LOGON_CONNECTION_ESTABLISHED or XONLINE_S_LOGON_DISCONNECTED.
inline constexpr uint32_t kNotifySignInChanged = 0x0000000A;
inline constexpr uint32_t kNotifyLiveConnectionChanged = 0x02000001;
inline constexpr uint32_t kLiveLogonConnectionEstablished = 0x001510F0;
inline constexpr uint32_t kLiveLogonDisconnected = 0x001510F1;
// XN_LIVE_INVITE_ACCEPTED, with the user who accepted: posted when the player accepts a game invite on RexLiveless's
// "Game Invite" message (from Frame), after which XInviteGetAcceptedInfo finds it.
inline constexpr uint32_t kNotifyLiveInviteAccepted = 0x02000002;

// Whether a player (by XUID) is the signed in player's friend, as of the Live service's last sync. Any thread.
bool IsFriend(uint64_t xuid);

// ---------------------------------------------------------------------------------------------------------------------
// Online play: RexLiveless's sockets, XNet addressing, relay and Xbox Live sessions, which the console's XNet, Winsock
// and XSession calls become while the player is signed in to Live (game/live/live_online_net.cpp). The game's own
// title id keys everything on the server, so its sessions never meet the recompilation's. Any thread; the session and
// QoS calls wait on the server (a few seconds at most). Without RexLiveless every call fails.
// ---------------------------------------------------------------------------------------------------------------------

namespace net {

// XNADDR (36 bytes) and XNKID (8), as the console lays them out.
using XnAddr = std::array<uint8_t, 36>;
using XnKid = std::array<uint8_t, 8>;

// What tells this device from others of the same host name (platform_online.h PrepareNetwork). Before any other call here.
void SetDeviceId(std::string id);

// A socket of the console's type (1 stream, 2 datagram): its handle, or 0 (SocketLastError).
uint32_t OpenSocket(uint32_t type);
bool CloseSocket(uint32_t socket);
// setsockopt with the console's level and option numbers; ioctlsocket FIONBIO; bind to the game's port.
bool SetSocketOption(uint32_t socket, uint32_t level, uint32_t option, int value);
bool SetSocketNonBlocking(uint32_t socket, bool on);
bool BindSocket(uint32_t socket, uint16_t port);
// select on one socket with no wait: 1 readable, 0 not, -1 for an error.
int SocketReadable(uint32_t socket);
// sendto and recvfrom with the IPv4 address as a number (a peer's IN_ADDR, a broadcast or a plain address): the bytes,
// or -1 (SocketLastError).
int SendTo(uint32_t socket, const void* data, uint32_t size, uint32_t address, uint16_t port);
int ReceiveFrom(uint32_t socket, void* buffer, uint32_t size, uint32_t* address, uint16_t* port);
uint32_t SocketLastError();

// XNetGetTitleXnAddr's flags and address; XNetXnAddrToInAddr and XNetInAddrToXnAddr.
uint32_t GetTitleXnAddr(XnAddr* address);
uint32_t XnAddrToInAddr(const XnAddr& address, const XnKid* kid);
bool InAddrToXnAddr(uint32_t inAddr, XnAddr* address, XnKid* kid);

// XNetQosLookup's answer for a session's host: contacted, its listen data, and the round trip and bandwidth.
struct QosAnswer {
  bool contacted = false;
  std::vector<uint8_t> data;
  uint32_t rttMinMs = 0;
  uint32_t rttMedianMs = 0;
  uint32_t upBitsPerSecond = 0;
  uint32_t downBitsPerSecond = 0;
};
std::vector<QosAnswer> QosLookup(const std::vector<XnKid>& sessions);
// XNetQosListen's data for the hosted session.
void QosListen(const XnKid& session, std::vector<uint8_t> data);

}  // namespace net

namespace sessions {

// XSESSION_INFO (60 bytes).
using SessionInfo = std::array<uint8_t, 60>;

// A session's property: id, XUSER_DATA type, a number's bits (an int32 or float in the low 32), a string's text or a
// blob's bytes.
struct Property {
  uint32_t id = 0;
  uint8_t type = 0;
  uint64_t value = 0;
  std::u16string text;
  std::vector<uint8_t> blob;
};
using Context = std::pair<uint32_t, uint32_t>;

// XSessionCreate (the host makes *info and *nonce), XSessionModify, the joins and leaves (count players) and
// XSessionDelete, for the game's handle of a session.
uint32_t Create(uint32_t handle, uint32_t flags, uint32_t slotsPublic, uint32_t slotsPrivate, SessionInfo* info, uint64_t* nonce);
uint32_t Modify(uint32_t handle, uint32_t flags, uint32_t slotsPublic, uint32_t slotsPrivate);
uint32_t Join(uint32_t handle, uint32_t count);
uint32_t Leave(uint32_t handle, uint32_t count);
uint32_t Delete(uint32_t handle);

// What the game's sessions advertise (XUserSetContext, XUserSetProperty).
void SetContext(uint32_t id, uint32_t value);
void SetProperty(const Property& property);

// A session another player hosts, as a search finds it.
struct Found {
  SessionInfo info{};
  uint32_t openPublic = 0, openPrivate = 0;
  uint32_t filledPublic = 0, filledPrivate = 0;
  std::vector<Property> properties;
  std::vector<Context> contexts;
};
std::vector<Found> Search(uint32_t maxResults, const std::vector<Property>& filterProperties, const std::vector<Context>& filterContexts);

// XInviteSend to a friend; XInviteGetAcceptedInfo's inviter and session.
bool SendInvite(uint64_t xuid);
struct AcceptedInvite {
  uint64_t inviter = 0;
  SessionInfo info{};
};
std::optional<AcceptedInvite> GetAcceptedInvite();

}  // namespace sessions

// Stats and leaderboards through RexLiveless's server (its native.h stats), kept under the program's title id. The
// title's SPA (its stats schema) is given once (SetSpa), from the install; writes go to the server in the background,
// reads wait on it, so they are made off the game's thread.
namespace stats {

// The title's SPA, its XDBF as the XEX's title resource holds it. False when it is none (no stats views then).
bool SetSpa(std::vector<uint8_t> xdbf);

// An XUSER_DATA value: its type, a number (the integer types, date times), a real (double, float), or a string's
// UTF-16BE bytes or a blob's bytes.
struct Value {
  uint8_t type = 0xFF;
  int64_t number = 0;
  double real = 0.0;
  std::vector<uint8_t> data;
};
struct Property {
  uint32_t id = 0;
  Value value;
};
struct ViewProperties {
  uint32_t view = 0;
  std::vector<Property> properties;
};

// XSessionWriteStats: the player's properties per view, sent. The console's result.
uint32_t Write(uint64_t xuid, const std::vector<ViewProperties>& views);

// XUSER_STATS_SPEC, and what a read gives back: a view per spec, its rows and their columns (the spec's).
struct Spec {
  uint32_t view = 0;
  std::vector<uint16_t> columns;
};
struct Column {
  uint16_t id = 0;
  Value value;
};
struct Row {
  uint64_t xuid = 0;
  uint32_t rank = 0;
  int64_t rating = 0;
  std::string gamertag;
  std::vector<Column> columns;
};
struct View {
  uint32_t id = 0;
  uint32_t total = 0;
  std::vector<Row> rows;
};

// XUserReadStats (a row per player asked for), and the enumerations by XUID, rank and rating. They wait on the server.
std::vector<View> ReadPlayers(uint32_t titleId, const std::vector<uint64_t>& xuids, const std::vector<Spec>& specs);
enum class Pivot { kXuid, kRank, kRating };
std::vector<View> Enumerate(uint32_t titleId, Pivot by, uint64_t pivot, uint32_t rows, const std::vector<Spec>& specs);

// Whether a view's column holds a string (the gamer name, a unicode or binary column).
bool IsStringColumn(uint32_t view, uint16_t column);

}  // namespace stats

}  // namespace detip::native::platform::guide
