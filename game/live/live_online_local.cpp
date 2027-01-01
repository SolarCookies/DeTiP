// live_online_local, native: the console's user calls (live_online_pending.h) for the one local player, from the
// platform's online services (platform_online.h): signed in locally by default, so every path the game takes is the
// one it took on a console without a network; with a Live service, signed in to Live with RexLiveless's friends and,
// on a server, its achievements reported (the title's own web service is live_xts_local.cpp's).

#include <array>
#include <atomic>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "game/app/app_pending.h"
#include "game/game/game_pending.h"
#include "game/live/live_online_net.h"
#include "game/live/live_online_pending.h"
#include "game/replay/replay.h"
#include "platform/platform_guide.h"
#include "platform/platform_online.h"
#include "platform/platform_win32.h"

namespace detip::native::platform::online {

namespace {

constexpr uint32_t kErrorSuccess = 0;
constexpr uint32_t kErrorIoPending = 997;    // ERROR_IO_PENDING, an async call still running
constexpr uint32_t kErrorCancelled = 1223;   // ERROR_CANCELLED, the player backed out of a blade
constexpr uint32_t kErrorNoSuchUser = 1317;  // ERROR_NO_SUCH_USER, nobody signed in at the controller
constexpr uint32_t kKeyboardPassword = 0x80; // VKBD_LATIN_PASSWORD: a * for each character

constexpr uint32_t kUsers = 4;

// An async call ended with a result, which it answers too.
uint32_t Finish(AsyncResult_s* async, uint32_t result) {
  if (async != nullptr) {
    async->internalLow = result;
    async->internalHigh = 0;
    async->extendedError = 0;
  }
  return result;
}

// The contexts and properties each player set (XUserSetContext, XUserSetProperty): the values the console's sessions
// and presence advertise, kept by id. The game reads a context back (XUserGetContext); the session's search will read
// them.
struct UserValues {
  std::mutex mutex;
  std::array<std::map<uint32_t, uint32_t>, kUsers> contexts;
  std::array<std::map<uint32_t, std::vector<uint8_t>>, kUsers> properties;
};

UserValues& Values() {
  static UserValues values;
  return values;
}

void StoreContext(uint32_t user, uint32_t context, uint32_t value) {
  if (user >= kUsers) {
    return;
  }
  AdvertiseContext(context, value);
  UserValues& values = Values();
  std::lock_guard lock(values.mutex);
  values.contexts[user][context] = value;
}

void StoreProperty(uint32_t user, uint32_t property, uint32_t size, const void* value) {
  if (user >= kUsers || (value == nullptr && size != 0)) {
    return;
  }
  AdvertiseProperty(property, size, value);
  const auto* const bytes = static_cast<const uint8_t*>(value);
  UserValues& values = Values();
  std::lock_guard lock(values.mutex);
  values.properties[user][property].assign(bytes, bytes + size);
}

}  // namespace

// XUserGetSigninState(user): 0 nobody, 1 signed in locally, 2 signed in to Live.
uint32_t UserGetSigninState(uint32_t user) {
  return static_cast<uint32_t>(GetSignInState(user));
}

uint32_t GetSigninState(uint32_t user) {
  return UserGetSigninState(user);
}

uint32_t UserGetXuid(uint32_t user, uint64_t* xuid) {
  *xuid = GetXuid(user);
  return *xuid != 0 ? kErrorSuccess : kErrorNoSuchUser;
}

uint32_t UserGetName(uint32_t user, char* name, uint32_t size) {
  const std::string gamertag = GetGamertag(user);
  if (size == 0 || gamertag.empty()) {
    return kErrorNoSuchUser;
  }
  const size_t length = gamertag.copy(name, size - 1);
  name[length] = '\0';
  return kErrorSuccess;
}

// XUserCheckPrivilege(user, privilege, result): none of the online privileges.
uint32_t UserCheckPrivilege(uint32_t user, [[maybe_unused]] uint32_t privilege, int32_t* result) {
  *result = CanPlayOnline(user) ? 1 : 0;
  return kErrorSuccess;
}

// XUserReadProfileSettings(user, settingId, setting): the local profile has no value for any dashboard setting, which
// the game answers with its own default.
uint32_t ReadProfileSetting([[maybe_unused]] uint32_t user, [[maybe_unused]] uint32_t settingId, ProfileSetting_s* setting) {
  *setting = {};
  return kErrorSuccess;
}

// XUserSetContext, XUserSetProperty and their Ex forms: the value kept for the player, the async call (if any) done.
void UserSetContext(uint32_t user, uint32_t context, uint32_t value) {
  StoreContext(user, context, value);
}

void UserSetProperty(uint32_t user, uint32_t property, uint32_t size, const void* value) {
  StoreProperty(user, property, size, value);
}

uint32_t UserSetContextEx(uint32_t user, uint32_t context, uint32_t value, AsyncResult_s* async) {
  StoreContext(user, context, value);
  return Finish(async, kErrorSuccess);
}

uint32_t UserSetPropertyEx(uint32_t user, uint32_t property, uint32_t size, const void* value, AsyncResult_s* async) {
  StoreProperty(user, property, size, value);
  return Finish(async, kErrorSuccess);
}

// XUserGetContext(user, context): the XUSER_CONTEXT's value (its second word) for its id (the first), 0 when the player
// never set it.
uint32_t UserGetContext(uint32_t user, uint32_t* context) {
  if (user >= kUsers || context == nullptr) {
    return kErrorNoSuchUser;
  }
  UserValues& values = Values();
  std::lock_guard lock(values.mutex);
  const auto& contexts = values.contexts[user];
  const auto found = contexts.find(context[0]);
  context[1] = found != contexts.end() ? found->second : 0;
  return kErrorSuccess;
}

// XUserWriteAchievements: each achievement awarded reported to the Live service (signed in to a server it reaches it;
// platform_guide.h ReportAchievement), the write done at once.
uint32_t UserWriteAchievements(uint32_t count, const UserAchievement_s* achievements, AsyncResult_s* async) {
  for (uint32_t i = 0; i < count; ++i) {
    if (GetSignInState(achievements[i].userIndex) == SignInState::kSignedInOnline) {
      guide::ReportAchievement(achievements[i].achievementId);
    }
  }
  return Finish(async, kErrorSuccess);
}

// XOnlineUserListStart and the queries a request makes: the service keeps no user lists, so a list starts with no key
// and every query gives no entries, done at once.
uint32_t UserListStart([[maybe_unused]] uint32_t user, [[maybe_unused]] uint32_t type, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] const char16_t* title, char16_t* key, uint32_t* keySize) {
  if (key != nullptr) {
    key[0] = 0;
  }
  if (keySize != nullptr) {
    *keySize = 0;
  }
  return kErrorSuccess;
}

uint32_t UserListQuery2([[maybe_unused]] uint32_t user, [[maybe_unused]] const char16_t* key, [[maybe_unused]] uint32_t size, UserListResults_s* results, AsyncResult_s* async) {
  if (results != nullptr) {
    results->count = 0;
  }
  return Finish(async, kErrorSuccess);
}

// XFriendsCreateEnumerator: the friends of a player signed in to Live (platform_online.h).
uint32_t FriendsCreateEnumerator(uint32_t user, uint32_t start, uint32_t count, uint32_t* bufferSize, Handle* handle) {
  return FriendsEnumeratorCreate(user, start, count, bufferSize, handle);
}

// XEnumerate: a friends enumeration's step, pending until the Live service has the friends, or a leaderboard stats
// enumeration's (platform_online.h, live_online_stats.cpp), pending until the server has answered. Any other handle is
// answered as before: done, with nothing given.
uint32_t Enumerate(Handle handle, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async) {
  uint32_t result = kErrorSuccess;
  if (FriendsEnumerate(handle, buffer, bufferSize, itemCount, async, &result) || OneStepEnumerate(handle, buffer, bufferSize, itemCount, async, &result)) {
    return result;
  }
  return kErrorSuccess;
}

// ---------------------------------------------------------------------------------------------------------------------
// The guide's blades the game runs. The keyboard is the program's own (platform_guide.h); the others answer at once,
// their async call ended with the same result, so the game goes on as after the player closed the blade.
// ---------------------------------------------------------------------------------------------------------------------

// XShowKeyboardUI: the guide's on-screen keyboard (platform_guide.h), pending until the player closes it. Done, the
// typed text goes to the result; cancelled, the result is left alone and the call ends with the extended error
// ERROR_CANCELLED, as the console's does. Without the keyboard, or without an overlapped to end, the default text is
// taken as typed at once.
uint32_t ShowKeyboardUI(uint32_t userIndex, uint32_t flags, const char16_t* defaultText, const char16_t* title, const char16_t* description, char16_t* result, uint32_t resultSize, AsyncResult_s* async) {
  if (resultSize == 0) {
    return Finish(async, kErrorSuccess);
  }
  const auto text = [](const char16_t* chars) { return chars != nullptr ? std::u16string(chars) : std::u16string(); };
  const auto done = [result, resultSize, async](std::optional<std::u16string> typed) {
    if (typed) {
      result[typed->copy(result, resultSize - 1)] = 0;
    }
    async->internalHigh = 0;
    async->extendedError = typed ? kErrorSuccess : kErrorCancelled;
    std::atomic_ref<uint32_t>(async->internalLow).store(kErrorSuccess, std::memory_order_release);
  };
  if (async != nullptr) {
    async->internalLow = kErrorIoPending;
    async->extendedError = 0;
    if (guide::ShowKeyboard(userIndex, text(title), text(description), text(defaultText), resultSize - 1, (flags & kKeyboardPassword) != 0, done)) {
      return kErrorIoPending;
    }
  }
  result[text(defaultText).copy(result, resultSize - 1)] = 0;
  return Finish(async, kErrorSuccess);
}

// XShowDeviceSelectorUI: the one save device, the save root.
uint32_t ShowDeviceSelectorUI([[maybe_unused]] uint32_t userIndex, [[maybe_unused]] uint32_t contentType, [[maybe_unused]] uint32_t flags, [[maybe_unused]] uint64_t bytesRequested, uint32_t* deviceId, AsyncResult_s* async) {
  *deviceId = kSaveDeviceId;
  return Finish(async, kErrorSuccess);
}

// The guide's blades RexLiveless has no page for natively (the gamer card, the player review, the sign in and the
// marketplace) are a message box over the game saying what the console's blade would have, or that it is not there
// (docs/native_online.md, "The guide's other blades"). As a console's guide does, the game hears the system UI open and
// close around it (XN_SYS_UI), which pauses it, and ends the marketplace's and the sign in's guide modes. While the guide
// already shows something the call answers busy (5), as the console's does; the game asks again later.
namespace {

constexpr uint32_t kErrorGuideBusy = 5;            // ERROR_ACCESS_DENIED: the guide is showing something else
constexpr uint32_t kErrorNotLoggedOn = 1245;       // ERROR_NOT_LOGGED_ON: no Live account to show a card from

uint32_t ShowScreen(std::string title, std::string body) {
  if (guide::IsOpen()) {
    return kErrorGuideBusy;
  }
  if (!guide::ShowSystemMessage(std::move(title), std::move(body), {"Back"})) {
    // Without the guide nothing shows: the game still hears it open and close, so a mode waiting on the close ends.
    NotifyPost(guide::kNotifySystemUi, 1);
    NotifyPost(guide::kNotifySystemUi, 0);
  }
  return kErrorSuccess;
}

// A gamer card's lines: the gamertag, the gamerscore, the motto and whether they are online.
std::string CardText(const guide::Gamercard& card) {
  std::string text = card.gamertag + "\nGamerscore " + std::to_string(card.gamerscore);
  if (!card.motto.empty()) {
    text += "\n\"" + card.motto + "\"";
  }
  text += card.online ? (card.status.empty() ? "\nOnline" : "\nOnline: " + card.status) : "\nOffline";
  return text;
}

}  // namespace

// XShowGamerCardUI(user, xuid): the player's gamer card, for the player signed in to Live or one of their friends (the
// Live service knows no one else's). Without a Live account there is no card to show.
uint32_t ShowGamerCardUI([[maybe_unused]] uint32_t user, uint64_t xuid) {
  if (!guide::LiveAccount()) {
    return kErrorNotLoggedOn;
  }
  const std::optional<guide::Gamercard> card = guide::FindGamercard(xuid);
  return ShowScreen("Gamer Card", card ? CardText(*card) : "This player's gamer card can't be shown here: only your own and your friends' are known.");
}

// The leaderboard's gamer card (XShowGamerCardUI, inlined there).
uint32_t onlineShowGamerCard(uint32_t user, uint64_t xuid) {
  return ShowGamerCardUI(user, xuid);
}

// XShowPlayerReviewUI(user, xuid): the review of a player met online. RexLiveless keeps no reviews.
uint32_t ShowPlayerReviewUI([[maybe_unused]] uint32_t user, uint64_t xuid) {
  if (!guide::LiveAccount()) {
    return kErrorNotLoggedOn;
  }
  const std::optional<guide::Gamercard> card = guide::FindGamercard(xuid);
  const std::string who = card ? card->gamertag : std::string("this player");
  return ShowScreen("Player Review", "Reviewing " + who + " isn't available: RexLiveless keeps no player reviews.");
}

// XShowSigninUI(panes, flags): the sign in. Natively the Live account is chosen on the PC settings' Online page and signs
// in at the start (platform_guide.h StartLive), so the box says where.
uint32_t ShowSigninUI([[maybe_unused]] uint32_t panes, [[maybe_unused]] uint32_t flags) {
  return ShowScreen("Sign In", "To play on Xbox LIVE, set Xbox Live on the PC settings' Online page (Mock, or Server with your RexLiveless account) and start the game again.");
}

// XShowMarketplaceUI(user, entryPoint, offerId, categories): the marketplace, which has no store natively.
uint32_t ShowMarketplaceUI([[maybe_unused]] uint32_t userIndex, [[maybe_unused]] uint32_t entryPoint, [[maybe_unused]] uint64_t offerId, [[maybe_unused]] uint32_t contentCategories) {
  return ShowScreen("Xbox LIVE Marketplace", "The Marketplace isn't available in this version of the game.");
}

// XTitleServerCreateEnumerator's enumerator: the title's servers, which natively are none to list (the title's own
// service is RexLiveless's server, reached directly by live_xts_local.cpp). Its one step gives no servers.
uint32_t CreateTitleServerEnumerator([[maybe_unused]] const char* name, [[maybe_unused]] uint32_t maxItems, uint32_t* handle) {
  *handle = OneStepEnumeratorCreate([](void*, uint32_t, uint32_t* items) {
    *items = 0;
    return kErrorSuccess;
  });
  return kErrorSuccess;
}

}  // namespace detip::native::platform::online

namespace detip::native::xnet {

// XNetRandom(buffer, size): random bytes, for ids and nonces. In a recorded or replayed run they come from the
// recording's seed (game/replay/replay.h), so the ids are the same on every run of it.
void XNetRandom(uint8_t* buffer, uint32_t size) {
  if (replay::replayRandomBytes(buffer, size)) {
    return;
  }
  static std::random_device device;
  for (uint32_t i = 0; i < size; ++i) {
    buffer[i] = static_cast<uint8_t>(device());
  }
}

}  // namespace detip::native::xnet
