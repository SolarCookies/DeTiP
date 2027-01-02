#include "platform/platform_guide.h"

#include <ctime>
#include <fstream>
#include <iterator>

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>

#include "platform/platform_files.h"
#include "platform/platform_input.h"
#include "platform/platform_input_script.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"
#include "platform/platform_time.h"
#include "platform/platform_win32.h"

#if DETIP_NATIVE_REXLIVELESS
#include <rexglue_guide/native.h>
#endif
#if defined(__SWITCH__)
#include "platform/platform_switch.h"
#endif

namespace detip::native::platform::guide {

namespace {

// UTF-16 (the console's text) to UTF-8 (RexLiveless's and the Switch's) and back.
std::string ToUtf8(const std::u16string& text) {
  char* converted = SDL_iconv_string("UTF-8", "UTF-16LE", reinterpret_cast<const char*>(text.data()), text.size() * sizeof(char16_t));
  std::string result = converted != nullptr ? converted : "";
  SDL_free(converted);
  return result;
}

std::u16string ToUtf16(const std::string& text) {
  char* converted = SDL_iconv_string("UTF-16LE", "UTF-8", text.data(), text.size());
  std::u16string result;
  if (converted != nullptr) {
    for (const char16_t* c = reinterpret_cast<const char16_t*>(converted); *c != 0; ++c) {
      result.push_back(*c);
    }
  }
  SDL_free(converted);
  return result;
}

}  // namespace

#if DETIP_NATIVE_REXLIVELESS

namespace {

namespace rl = rexglue_guide::native;

struct GuideState {
  bool started = false;
  uint32_t user = 0;      // whose controller drives what is up: the first player's, but for a keyboard another asked for
  Ticks lastFrame = 0;    // the game clock at the frame before
  bool holding = false;   // the pads held and the keyboard typing, for what is up
  uint64_t liveTold = 0;  // the Live account the game was told is signed in (its xuid), 0 for none
};

GuideState& State() {
  static GuideState state;
  return state;
}

// The characters the keys pressed this frame type, by the PC's keyboard layout with Shift as held. Keys with Ctrl or
// Alt held type nothing.
std::u16string TypedThisFrame() {
  std::u16string typed;
  const uint8_t modifiers = input::ModifiersHeld();
  if ((modifiers & (input::kModCtrl | input::kModAlt)) != 0) {
    return typed;
  }
  const SDL_Keymod keymod = (modifiers & input::kModShift) != 0 ? SDL_KMOD_SHIFT : SDL_KMOD_NONE;
  for (uint32_t code = 0; code < input::kKeyCount; ++code) {
    if (!input::KeyPressed(static_cast<input::Key>(code)) || !input::KeyDown(static_cast<input::Key>(code))) {
      continue;
    }
    const SDL_Keycode key = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(code), keymod, false);
    const bool printable = (key & SDLK_SCANCODE_MASK) == 0 && key >= 0x20 && key != 0x7F && key <= 0xFFFF;
    if (printable) {
      typed.push_back(static_cast<char16_t>(key));
    }
  }
  return typed;
}

// The frame's input as RexLiveless reads it: the user's controller (the menu state, which the pads' hold leaves alone),
// the keyboard's text, editing and menu keys, and the mouse while the game does not have it.
rl::FrameInput FrameInputOf(uint32_t user) {
  rl::FrameInput frame;
  input::PadState pad;
  if (input::GetMenuPadState(user, pad)) {
    frame.buttons = pad.buttons;
    frame.lx = static_cast<float>(pad.thumbLX) / 32767.0f;
    frame.ly = static_cast<float>(pad.thumbLY) / 32767.0f;
    frame.lt = static_cast<float>(pad.leftTrigger) / 255.0f;
    frame.rt = static_cast<float>(pad.rightTrigger) / 255.0f;
  }
  frame.pad_type = input::GamepadType(user);
  frame.typed = TypedThisFrame();
  frame.backspace = input::KeyDown(input::Key::kBackspace);
  frame.del = input::KeyDown(input::Key::kDelete);
  frame.left = input::KeyDown(input::Key::kLeft);
  frame.right = input::KeyDown(input::Key::kRight);
  frame.tab = input::KeyDown(input::Key::kTab);
  frame.shift = (input::ModifiersHeld() & input::kModShift) != 0;
  frame.caps_lock = input::KeyDown(input::Key::kCapsLock);
  frame.enter = input::KeyDown(input::Key::kReturn) || input::KeyDown(input::Key::kNumpadEnter);
  frame.escape = input::KeyDown(input::Key::kEscape);
  frame.up = input::KeyDown(input::Key::kUp);
  frame.down = input::KeyDown(input::Key::kDown);
  frame.page_up = input::KeyDown(input::Key::kPageUp);
  frame.page_down = input::KeyDown(input::Key::kPageDown);
  frame.guide = input::KeyDown(input::Key::kF9);
  const input::MouseState& mouse = input::Mouse();
  frame.mouse_valid = mouse.hasPosition && !input::MouseCaptured();
  frame.mouse_x = mouse.x;
  frame.mouse_y = mouse.y;
  frame.mouse_down = input::MouseButtonDown(input::MouseButton::kLeft);
  frame.mouse_right_down = input::MouseButtonDown(input::MouseButton::kRight);
  frame.mouse_wheel = mouse.wheelY;
  return frame;
}

// The title's SPA (its stats schema) the install extracted from the XEX (install/converters/spa.cpp), given to
// RexLiveless for the leaderboards. Without it the stats are neither written nor read.
void LoadSpa() {
  const std::filesystem::path file = ContentRoot() / online::kSpaFile;
  std::ifstream stream(file, std::ios::binary);
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(stream)), {});
  if (bytes.empty()) {
    LogWarn("guide: no {} in the install: the leaderboards have no stats views", file.string());
    return;
  }
  rl::stats::SetSpa(std::move(bytes));
}

// The player signed in to the Live service chosen, if any: the mock as the local profile, or a RexLiveless server with
// the account remembered with the saves (without one RexLiveless's sign-in screen asks). They have its Guide then, which
// Start and Back pressed together open.
void StartLive() {
  rl::LiveOptions options;
  options.title_id = online::kOnlineTitleId;
  options.title_name = std::string(online::kOnlineTitleName);
  options.build = DETIP_BUILD_NAME;  // the server refuses scores that name no build (CMakeLists.txt)
  // An invite the player accepted on RexLiveless's "Game Invite" message: the game hears XN_LIVE_INVITE_ACCEPTED for the
  // first player and reads it (XInviteGetAcceptedInfo), as a console's title does.
  options.invite_accepted = [] { NotifyPost(kNotifyLiveInviteAccepted, 0); };
  options.gamertag = online::GetGamertag(0);
  switch (online::GetLiveService()) {
    case online::LiveService::kNone:
      return;
    case online::LiveService::kMock:
      options.backend = rl::LiveBackend::kMock;
      options.data_dir = PlayerFolder() / "rexliveless";
      LogInfo("guide: signing {} in to Live (RexLiveless's mock backend)", options.gamertag);
      break;
    case online::LiveService::kServer:
      options.backend = rl::LiveBackend::kServer;
      options.data_dir = SaveRoot() / "rexliveless";
      options.server = online::GetLiveServer();
      options.gamertag.clear();
      LogInfo("guide: signing in to Live (a RexLiveless server, the account in {})", options.data_dir.string());
      break;
  }
  rl::StartLive(std::move(options));
  input::SetGuideButtonsKept(true);
  LoadSpa();
}

// The pads held and the keyboard typing exactly while something of RexLiveless's has the input.
void FollowOpen(GuideState& state) {
  const bool open = rl::IsOpen();
  if (open == state.holding) {
    return;
  }
  state.holding = open;
  input::SetPadsHeld(open);
  input::SetKeyboardTyping(open);
  if (!open) {
    state.user = 0;
  }
}

// The game told of the Live account signed in, changed or gone, as a console's title is: that the player signed in (with
// the account's identity now) and whether Live is connected. It turns its Live play on and off from that.
void TellSignIn(GuideState& state) {
  const std::optional<Account> account = LiveAccount();
  const uint64_t xuid = account ? account->xuid : 0;
  if (xuid == state.liveTold) {
    return;
  }
  state.liveTold = xuid;
  NotifyPost(kNotifySignInChanged, 1);
  NotifyPost(kNotifyLiveConnectionChanged, xuid != 0 ? kLiveLogonConnectionEstablished : kLiveLogonDisconnected);
}

}  // namespace

void Init(CreateTexture create, DestroyTexture destroy) {
  GuideState& state = State();
  if (state.started) {
    return;
  }
  // ImGui's own font stays the first, so what the program draws with the default font keeps it.
  ImFontAtlas* const atlas = ImGui::GetIO().Fonts;
  if (atlas->Fonts.empty()) {
    atlas->AddFontDefault();
  }
  rl::ConfigureFonts(atlas);
  rl::Host host;
  host.create_texture = [create](uint32_t width, uint32_t height, const uint8_t* rgba) { return create(width, height, rgba); };
  host.destroy_texture = [destroy](ImTextureID texture) { destroy(texture); };
  // The background list is the program's own screens' (the PC settings): drawn into the game's frame, so screenshots
  // and recordings show the keyboard too. Drawn after those screens, it is over them.
  host.draw_list = [] { return ImGui::GetBackgroundDrawList(); };
  host.log = [](int level, const std::string& text) { LogWrite(level >= 2 ? LogLevel::kError : level == 1 ? LogLevel::kWarn : LogLevel::kInfo, text); };
#if defined(__SWITCH__)
  // The console's own keyboard, a screen of the system's that holds the program until the player is done.
  host.show_keyboard = [](const rexglue_guide::TextInput& request, rexglue_guide::TextInputDone done) {
    done(SwitchAskKeyboard({.title = request.title, .description = request.description, .text = request.text, .maxLength = static_cast<uint32_t>(request.max_length), .masked = request.masked}));
  };
#endif
  rl::Install(std::move(host));
  StartLive();
  state.lastFrame = GameNow();
  state.started = true;
}

void Shutdown() {
  GuideState& state = State();
  if (!state.started) {
    return;
  }
  rl::Shutdown();
  input::SetGuideButtonsKept(false);
  FollowOpen(state);
  state.started = false;
}

void Frame() {
  GuideState& state = State();
  if (!state.started) {
    return;
  }
  const Ticks now = GameNow();
  const float dt = static_cast<float>(TicksToSeconds(now - state.lastFrame));
  state.lastFrame = now;
  // Another of the program's own screens (the PC settings, the mods) holds the pads: the input is that one's.
  const bool others = input::PadsHeld() && !state.holding;
  rl::Frame(others ? rl::FrameInput{} : FrameInputOf(state.user), dt);
  FollowOpen(state);
  if (state.holding) {
    input::InputScriptNote(input::RouteSign::kState, "keyboard");  // a test route's "wait keyboard"
  }
  TellSignIn(state);
}

bool IsOpen() {
  return State().started && rl::IsOpen();
}

bool ShowKeyboard(uint32_t user, const std::u16string& title, const std::u16string& description, const std::u16string& defaultText, uint32_t maxLength, bool masked, KeyboardDone done) {
  GuideState& state = State();
  if (!state.started) {
    return false;
  }
  rexglue_guide::TextInput request;
  request.title = ToUtf8(title);
  request.description = ToUtf8(description);
  request.text = ToUtf8(defaultText);
  request.masked = masked;
  request.max_length = maxLength;
  state.user = user < input::kPadCount ? user : 0;
  const bool shown = rl::ShowKeyboard(std::move(request), [done = std::move(done)](std::optional<std::string> text) {
    if (text) {
      LogInfo("guide: the keyboard closes with \"{}\"", *text);
    } else {
      LogInfo("guide: the keyboard closes, cancelled");
    }
    done(text ? std::optional<std::u16string>(ToUtf16(*text)) : std::nullopt);
  });
  if (shown) {
    LogInfo("guide: the keyboard opens for player {} (up to {} characters)", user, maxLength);
    FollowOpen(state);
  }
  return shown;
}

bool ReadFriends(FriendsDone done) {
  if (!State().started) {
    return false;
  }
  return rl::ReadFriends([done = std::move(done)](std::vector<rl::LiveFriend> from) {
    std::vector<Friend> friends;
    for (const rl::LiveFriend& each : from) {
      friends.push_back({each.xuid, each.gamertag, each.online, ToUtf16(each.status)});
    }
    LogInfo("guide: Live gives {} friends", friends.size());
    done(std::move(friends));
  });
}

bool SendCrate(uint64_t to, const std::u16string& description, std::vector<uint8_t> data, CrateSent done) {
  if (!State().started) {
    return false;
  }
  return rl::SendCrate(to, ToUtf8(description), std::move(data), [done = std::move(done)](bool sent, const std::string& error) {
    if (!sent) {
      LogWarn("guide: a crate was not sent: {}", error);
    }
    done(sent);
  });
}

bool ReceiveCrates(uint32_t max, CratesReceived done) {
  if (!State().started) {
    return false;
  }
  return rl::ReceiveCrates(max, [done = std::move(done)](bool ok, std::vector<rl::LiveCrate> from, uint32_t remaining) {
    std::vector<Crate> crates;
    for (rl::LiveCrate& each : from) {
      crates.push_back({each.from_xuid, std::move(each.from), ToUtf16(each.description), std::move(each.data)});
    }
    done(ok, std::move(crates), remaining);
  });
}

bool SubmitPhoto(std::vector<uint8_t> stats, std::vector<uint8_t> jpeg, PhotoSubmitted done) {
  if (!State().started) {
    return false;
  }
  return rl::SubmitPhoto(std::move(stats), std::move(jpeg), [done = std::move(done)](bool ok, uint32_t id, const std::string& error) {
    if (!ok) {
      LogWarn("guide: a photo was not submitted: {}", error);
    }
    done(ok, id);
  });
}

std::optional<Gamercard> FindGamercard(uint64_t xuid) {
  if (!State().started) {
    return std::nullopt;
  }
  std::optional<rl::LiveGamercard> card = rl::FindGamercard(xuid);
  if (!card) {
    return std::nullopt;
  }
  return Gamercard{card->xuid, std::move(card->gamertag), card->gamerscore, std::move(card->motto), card->online, std::move(card->status)};
}

bool ShowSystemMessage(std::string title, std::string body, std::vector<std::string> buttons, MessageDone done) {
  if (!State().started) {
    return false;
  }
  const bool shown = rl::ShowMessage(std::move(title), std::move(body), std::move(buttons), [done = std::move(done)](int pressed) {
    NotifyPost(kNotifySystemUi, 0);
    if (done) {
      done(pressed);
    }
  });
  if (shown) {
    NotifyPost(kNotifySystemUi, 1);
  }
  return shown;
}

void ReportAchievement(uint32_t achievementId) {
  if (!State().started) {
    return;
  }
  // Its gamerscore and name are left to the server to fill in from the title's own record.
  rl::ReportAchievements({{.id = achievementId, .unlocked = static_cast<int64_t>(std::time(nullptr))}});
}

std::optional<Account> LiveAccount() {
  if (!State().started || rl::GetLiveStatus() != rl::LiveStatus::kSignedIn) {
    return std::nullopt;
  }
  rl::LivePlayer player = rl::GetLivePlayer();
  if (player.xuid == 0) {
    return std::nullopt;
  }
  return Account{player.xuid, std::move(player.gamertag)};
}

bool LiveSignInCancelled() {
  return State().started && rl::GetLiveStatus() == rl::LiveStatus::kSignedOut;
}

bool IsFriend(uint64_t xuid) {
  return State().started && rl::IsFriend(xuid);
}

namespace net {

void SetDeviceId(std::string id) {
  rl::net::SetMachineId(std::move(id));
}

uint32_t OpenSocket(uint32_t type) {
  return rl::net::OpenSocket(type);
}

bool CloseSocket(uint32_t socket) {
  return rl::net::CloseSocket(socket);
}

bool SetSocketOption(uint32_t socket, uint32_t level, uint32_t option, int value) {
  return rl::net::SetSocketOption(socket, level, option, value);
}

bool SetSocketNonBlocking(uint32_t socket, bool on) {
  return rl::net::SetSocketNonBlocking(socket, on);
}

bool BindSocket(uint32_t socket, uint16_t port) {
  return rl::net::BindSocket(socket, port);
}

int SocketReadable(uint32_t socket) {
  return rl::net::SocketReadable(socket, 0);
}

int SendTo(uint32_t socket, const void* data, uint32_t size, uint32_t address, uint16_t port) {
  return rl::net::SendTo(socket, data, size, address, port);
}

int ReceiveFrom(uint32_t socket, void* buffer, uint32_t size, uint32_t* address, uint16_t* port) {
  return rl::net::ReceiveFrom(socket, buffer, size, address, port);
}

uint32_t SocketLastError() {
  return rl::net::LastError();
}

uint32_t GetTitleXnAddr(XnAddr* address) {
  return rl::net::GetTitleXnAddr(address);
}

uint32_t XnAddrToInAddr(const XnAddr& address, const XnKid* kid) {
  return rl::net::XnAddrToInAddr(address, kid);
}

bool InAddrToXnAddr(uint32_t inAddr, XnAddr* address, XnKid* kid) {
  return rl::net::InAddrToXnAddr(inAddr, address, kid);
}

std::vector<QosAnswer> QosLookup(const std::vector<XnKid>& sessions) {
  std::vector<QosAnswer> answers;
  for (rl::net::QosAnswer& each : rl::net::QosLookup(sessions)) {
    answers.push_back({each.contacted, std::move(each.data), each.rtt_min_ms, each.rtt_median_ms, each.up_bits_per_second, each.down_bits_per_second});
  }
  return answers;
}

void QosListen(const XnKid& session, std::vector<uint8_t> data) {
  rl::net::QosListen(session, std::move(data));
}

}  // namespace net

namespace sessions {

namespace {

rl::sessions::Property ToRexLiveless(const Property& property) {
  return {property.id, property.type, property.value, property.text, property.blob};
}

Property FromRexLiveless(const rl::sessions::Property& property) {
  return {property.id, property.type, property.value, property.text, property.blob};
}

}  // namespace

uint32_t Create(uint32_t handle, uint32_t flags, uint32_t slotsPublic, uint32_t slotsPrivate, SessionInfo* info, uint64_t* nonce) {
  return rl::sessions::Create(handle, flags, slotsPublic, slotsPrivate, info, nonce);
}

uint32_t Modify(uint32_t handle, uint32_t flags, uint32_t slotsPublic, uint32_t slotsPrivate) {
  return rl::sessions::Modify(handle, flags, slotsPublic, slotsPrivate);
}

uint32_t Join(uint32_t handle, uint32_t count) {
  return rl::sessions::Join(handle, count);
}

uint32_t Leave(uint32_t handle, uint32_t count) {
  return rl::sessions::Leave(handle, count);
}

uint32_t Delete(uint32_t handle) {
  return rl::sessions::Delete(handle);
}

void SetContext(uint32_t id, uint32_t value) {
  rl::sessions::SetContext(id, value);
}

void SetProperty(const Property& property) {
  rl::sessions::SetProperty(ToRexLiveless(property));
}

std::vector<Found> Search(uint32_t maxResults, const std::vector<Property>& filterProperties, const std::vector<Context>& filterContexts) {
  std::vector<rl::sessions::Property> filters;
  for (const Property& each : filterProperties) {
    filters.push_back(ToRexLiveless(each));
  }
  std::vector<Found> found;
  for (const rl::sessions::Found& each : rl::sessions::Search(maxResults, filters, filterContexts)) {
    Found session{each.info, each.open_public, each.open_private, each.filled_public, each.filled_private, {}, each.contexts};
    for (const rl::sessions::Property& property : each.properties) {
      session.properties.push_back(FromRexLiveless(property));
    }
    found.push_back(std::move(session));
  }
  return found;
}

bool SendInvite(uint64_t xuid) {
  return rl::sessions::SendInvite(xuid);
}

std::optional<AcceptedInvite> GetAcceptedInvite() {
  const std::optional<rl::sessions::AcceptedInvite> invite = rl::sessions::GetAcceptedInvite();
  if (!invite) {
    return std::nullopt;
  }
  return AcceptedInvite{invite->inviter, invite->info};
}

}  // namespace sessions

namespace stats {

namespace {

rl::stats::Value ToRexLiveless(const Value& value) {
  return {value.type, value.number, value.real, value.data};
}

Value FromRexLiveless(const rl::stats::Value& value) {
  return {value.type, value.number, value.real, value.data};
}

std::vector<rl::stats::Spec> ToRexLiveless(const std::vector<Spec>& specs) {
  std::vector<rl::stats::Spec> out;
  for (const Spec& spec : specs) out.push_back({spec.view, spec.columns});
  return out;
}

std::vector<View> FromRexLiveless(const std::vector<rl::stats::View>& views) {
  std::vector<View> out;
  for (const rl::stats::View& view : views) {
    View copy{view.id, view.total, {}};
    for (const rl::stats::Row& row : view.rows) {
      Row rowCopy{row.xuid, row.rank, row.rating, row.gamertag, {}};
      for (const rl::stats::Column& column : row.columns) rowCopy.columns.push_back({column.id, FromRexLiveless(column.value)});
      copy.rows.push_back(std::move(rowCopy));
    }
    out.push_back(std::move(copy));
  }
  return out;
}

}  // namespace

bool SetSpa(std::vector<uint8_t> xdbf) {
  return rl::stats::SetSpa(std::move(xdbf));
}

uint32_t Write(uint64_t xuid, const std::vector<ViewProperties>& views) {
  std::vector<rl::stats::ViewProperties> out;
  for (const ViewProperties& view : views) {
    rl::stats::ViewProperties copy{view.view, {}};
    for (const Property& property : view.properties) copy.properties.push_back({property.id, ToRexLiveless(property.value)});
    out.push_back(std::move(copy));
  }
  return rl::stats::Write(xuid, out);
}

std::vector<View> ReadPlayers(uint32_t titleId, const std::vector<uint64_t>& xuids, const std::vector<Spec>& specs) {
  return FromRexLiveless(rl::stats::ReadPlayers(titleId, xuids, ToRexLiveless(specs)));
}

std::vector<View> Enumerate(uint32_t titleId, Pivot by, uint64_t pivot, uint32_t rows, const std::vector<Spec>& specs) {
  const rl::stats::Pivot pivotBy = by == Pivot::kXuid ? rl::stats::Pivot::kXuid : by == Pivot::kRank ? rl::stats::Pivot::kRank : rl::stats::Pivot::kRating;
  return FromRexLiveless(rl::stats::Enumerate(titleId, pivotBy, pivot, rows, ToRexLiveless(specs)));
}

bool IsStringColumn(uint32_t view, uint16_t column) {
  return rl::stats::IsStringColumn(view, column);
}

}  // namespace stats

#else

void Init(CreateTexture create, DestroyTexture destroy) {}

#if defined(__SWITCH__)

// The Switch's own keyboard: a screen of the system's that holds the program until the player is done, opened from the next
// frame as the interface says.
namespace {

struct Request {
  SwitchKeyboardText text;
  KeyboardDone done;
};

// Asks the player, and tells the one who asked what they typed.
void Answer(const Request& request) {
  const std::optional<std::string> typed = SwitchAskKeyboard(request.text);
  request.done(typed ? std::optional<std::u16string>(ToUtf16(*typed)) : std::nullopt);
}

std::optional<Request>& Asked() {
  static std::optional<Request> request;
  return request;
}

}  // namespace

void Frame() {
  if (std::optional<Request> request = std::exchange(Asked(), std::nullopt)) {
    Answer(*request);
  }
}
void Shutdown() {
  if (std::optional<Request> request = std::exchange(Asked(), std::nullopt)) {
    request->done(std::nullopt);
  }
}
bool IsOpen() {
  return Asked().has_value();
}
bool ShowKeyboard(uint32_t user, const std::u16string& title, const std::u16string& description, const std::u16string& defaultText, uint32_t maxLength, bool masked, KeyboardDone done) {
  if (IsOpen()) {
    return false;
  }
  Asked() = Request{{.title = ToUtf8(title), .description = ToUtf8(description), .text = ToUtf8(defaultText), .maxLength = maxLength, .masked = masked}, std::move(done)};
  return true;
}

#else

void Shutdown() {}
void Frame() {}
bool IsOpen() {
  return false;
}
bool ShowKeyboard(uint32_t user, const std::u16string& title, const std::u16string& description, const std::u16string& defaultText, uint32_t maxLength, bool masked, KeyboardDone done) {
  return false;
}

#endif
bool ReadFriends(FriendsDone done) {
  return false;
}
bool SendCrate(uint64_t to, const std::u16string& description, std::vector<uint8_t> data, CrateSent done) {
  return false;
}
bool ReceiveCrates(uint32_t max, CratesReceived done) {
  return false;
}
bool SubmitPhoto(std::vector<uint8_t> stats, std::vector<uint8_t> jpeg, PhotoSubmitted done) {
  return false;
}
std::optional<Gamercard> FindGamercard(uint64_t xuid) {
  return std::nullopt;
}
bool ShowSystemMessage(std::string title, std::string body, std::vector<std::string> buttons, MessageDone done) {
  return false;
}
void ReportAchievement(uint32_t achievementId) {}
std::optional<Account> LiveAccount() {
  return std::nullopt;
}
bool LiveSignInCancelled() {
  return false;
}
bool IsFriend(uint64_t xuid) {
  return false;
}

namespace net {
void SetDeviceId(std::string id) {}
uint32_t OpenSocket(uint32_t type) {
  return 0;
}
bool CloseSocket(uint32_t socket) {
  return false;
}
bool SetSocketOption(uint32_t socket, uint32_t level, uint32_t option, int value) {
  return false;
}
bool SetSocketNonBlocking(uint32_t socket, bool on) {
  return false;
}
bool BindSocket(uint32_t socket, uint16_t port) {
  return false;
}
int SocketReadable(uint32_t socket) {
  return -1;
}
int SendTo(uint32_t socket, const void* data, uint32_t size, uint32_t address, uint16_t port) {
  return -1;
}
int ReceiveFrom(uint32_t socket, void* buffer, uint32_t size, uint32_t* address, uint16_t* port) {
  return -1;
}
uint32_t SocketLastError() {
  return 10050;  // WSAENETDOWN
}
uint32_t GetTitleXnAddr(XnAddr* address) {
  *address = {};
  return 0x0001;  // XNET_GET_XNADDR_NONE
}
uint32_t XnAddrToInAddr(const XnAddr& address, const XnKid* kid) {
  return 0;
}
bool InAddrToXnAddr(uint32_t inAddr, XnAddr* address, XnKid* kid) {
  return false;
}
std::vector<QosAnswer> QosLookup(const std::vector<XnKid>& sessions) {
  return std::vector<QosAnswer>(sessions.size());
}
void QosListen(const XnKid& session, std::vector<uint8_t> data) {}
}  // namespace net

namespace sessions {
uint32_t Create(uint32_t handle, uint32_t flags, uint32_t slotsPublic, uint32_t slotsPrivate, SessionInfo* info, uint64_t* nonce) {
  return 0;
}
uint32_t Modify(uint32_t handle, uint32_t flags, uint32_t slotsPublic, uint32_t slotsPrivate) {
  return 0;
}
uint32_t Join(uint32_t handle, uint32_t count) {
  return 0;
}
uint32_t Leave(uint32_t handle, uint32_t count) {
  return 0;
}
uint32_t Delete(uint32_t handle) {
  return 0;
}
void SetContext(uint32_t id, uint32_t value) {}
void SetProperty(const Property& property) {}
std::vector<Found> Search(uint32_t maxResults, const std::vector<Property>& filterProperties, const std::vector<Context>& filterContexts) {
  return {};
}
bool SendInvite(uint64_t xuid) {
  return false;
}
std::optional<AcceptedInvite> GetAcceptedInvite() {
  return std::nullopt;
}
}  // namespace sessions

namespace stats {
bool SetSpa(std::vector<uint8_t> xdbf) {
  return false;
}
uint32_t Write(uint64_t xuid, const std::vector<ViewProperties>& views) {
  return 0;
}
std::vector<View> ReadPlayers(uint32_t titleId, const std::vector<uint64_t>& xuids, const std::vector<Spec>& specs) {
  return {};
}
std::vector<View> Enumerate(uint32_t titleId, Pivot by, uint64_t pivot, uint32_t rows, const std::vector<Spec>& specs) {
  return {};
}
bool IsStringColumn(uint32_t view, uint16_t column) {
  return false;
}
}  // namespace stats

#endif

}  // namespace detip::native::platform::guide
