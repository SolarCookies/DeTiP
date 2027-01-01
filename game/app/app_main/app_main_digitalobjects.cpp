// app_main_digitalobjects, native: digital objects (stage 1 game/app/app_main/app_main_digitalobjects.cpp), the crates
// players gift each other through the Xbox Live TV service: logging the console on and off, sending gifts and
// receiving them, with the game's callbacks told of each result.

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "platform/platform_online.h"

namespace detip::native::app {

namespace {

// The console modes the digital objects ask for (meXenontvConsoleSetMode).
constexpr int32_t kConsoleLogOff = 1;
constexpr int32_t kConsoleLogOn = 2;

// The log levels of the gift and the retrieve messages.
constexpr uint32_t kLogGift = 102;
constexpr uint32_t kLogRetrieve = 103;

constexpr const char* kAttemptingToSend = "Attempting to send: %S (%d bytes).";                                     // 0x8211311C
constexpr const char* kGiftCommitted = "Our gift has been committed.";                                                // 0x82113160
constexpr const char* kGiftRolledBack = "Our gifting has been rolled back: 0x%08x.";                                  // 0x82113180
constexpr const char* kParseFailed = "XTS_PinataServiceRetrieveForUser_ParseResults() has failed with HRESULT: 0x%08x\n";  // 0x82113240
constexpr const char* kParseOverflow = "XTS_PinataServiceRetrieveForUser_ParseResults() failed due to a buffer overflow. Probably because a result contained more than %d bytes\n";  // 0x821131B0
constexpr const char* kReceivedGifts = "We have received %d gifts.";                                                  // 0x82113294
constexpr const char* kReceivedGiftDiscarded = "We have received a gift of %d bytes - THIS IS TOO BIG/SMALL SO DISCARDING - %S.";  // 0x821132E0
constexpr const char* kReceivedGift = "We have received a gift of %d bytes: %S.";                                     // 0x821132B0
constexpr const char* kRetrieveRolledBack = "Our retrieving has been rolled back: 0x%08x.";                          // 0x82113330

// A gift flag: send the data to this console's own retrieve callbacks instead of the service (a local test).
constexpr uint32_t kGiftToSelf = 0x10;

// The signed in state that is signed in to Xbox Live.
constexpr int32_t kSignedInToLive = 2;

constexpr uint32_t kErrorFail = 0x80004005;  // E_FAIL, what a gift that could not be sent rolls back with

// XTS_PinataServiceRetrieveForUser_ParseResults' failure for a result over its buffer.
constexpr int32_t kParseBufferOverflow = static_cast<int32_t>(0x8050004Eu);

// At most this many gifts are parsed; gifts under 40 or over 8000 bytes are discarded.
constexpr uint32_t kMaxResults = 10;
constexpr uint32_t kResultMaxSize = 8000;
constexpr uint32_t kResultMinSize = 40;

// The console logged on as the UI's user.
void LogOn(xenontvConsole_s* console) {
  console->userIndex = ui::uiSystemGetSignedInUser();
  xenontv::meXenontvConsoleSetMode(console, kConsoleLogOn);
}

}  // namespace

// appMainDigitalObjectsTick(): the console ticked while it logs on or is on: logging on becomes active once the console
// is, or inactive when it gave up; an active console that dropped is logged on again (and given up on, when that
// fails at once).
void appMainDigitalObjectsTick() {
  appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  const int32_t mode = workspace->mode;
  if (mode == kDigitalObjectsModeLoggingOn) {
    xenontv::xenontvConsoleTick(workspace->console);
    xenontvConsole_s* console = workspace->console;
    const int32_t consoleMode = console->mode;
    if (consoleMode == kConsoleModeActive) {
      if (workspace->mode != kDigitalObjectsModeActive) {
        workspace->mode = kDigitalObjectsModeActive;
      }
    } else if (consoleMode == kConsoleModeInactive && workspace->mode != kDigitalObjectsModeInactive) {
      workspace->mode = kDigitalObjectsModeInactive;
      xenontv::meXenontvConsoleSetMode(console, kConsoleLogOff);
    }
  } else if (mode == kDigitalObjectsModeActive) {
    xenontv::xenontvConsoleTick(workspace->console);
    xenontvConsole_s* console = workspace->console;
    if (console->mode == kConsoleModeActive || workspace->mode == kDigitalObjectsModeLoggingOn) {
      return;
    }
    workspace->mode = kDigitalObjectsModeLoggingOn;
    LogOn(console);
    if (console->mode == kConsoleModeInactive) {
      meAppMainDigitalObjectsSetMode(kDigitalObjectsModeInactive);
    }
  }
}
DETIP_NATIVE(sub_821C4DD0, appMainDigitalObjectsTick);

// appMainDigitalObjectsGiftData(data, size, userIndex, sendTo, description, flags): data sent as a gift to sendTo. Sent
// to self, it goes through the retrieve callbacks as one received gift; otherwise it goes to the service when the
// console is on and the user signed in to Xbox Live, and is rolled back with E_FAIL when not.
void appMainDigitalObjectsGiftData(const void* data, uint32_t size, uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t flags) {
  const appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  const appMainDigitalObjectsCallbacks_s& callbacks = workspace->callbacks;
  xenontv::xenontvConsoleSendToLog(workspace->console, kLogGift, kAttemptingToSend, description, size);
  if ((flags & kGiftToSelf) != 0) {
    if (callbacks.retrieveOnCommitStart) {
      callbacks.retrieveOnCommitStart(1);
    }
    if (callbacks.retrieveOnCommit) {
      callbacks.retrieveOnCommit(userIndex, data, size, 0);
    }
    if (callbacks.retrieveOnCommitEnd) {
      callbacks.retrieveOnCommitEnd();
    }
    return;
  }
  if (workspace->mode != kDigitalObjectsModeInactive && static_cast<int32_t>(platform::online::GetSignInState(userIndex)) == kSignedInToLive) {
    platform::online::PinataServiceGift(userIndex, sendTo, description, size, data, 0);
    return;
  }
  if (callbacks.giftOnRollback) {
    callbacks.giftOnRollback(userIndex, sendTo, description, size, data, kErrorFail);
  }
}
DETIP_NATIVE(sub_821C4ED0, appMainDigitalObjectsGiftData);

// meAppMainDigitalObjectsSetMode(mode): the mode changed: inactive logs the console off; logging on logs it on as the
// UI's user, and gives up (inactive) when the console fails at once.
void meAppMainDigitalObjectsSetMode(uint32_t mode) {
  appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  if (static_cast<int32_t>(mode) == workspace->mode) {
    return;
  }
  for (;;) {
    workspace->mode = static_cast<int32_t>(mode);
    if (mode == static_cast<uint32_t>(kDigitalObjectsModeInactive)) {
      xenontv::meXenontvConsoleSetMode(workspace->console, kConsoleLogOff);
      return;
    }
    if (mode != static_cast<uint32_t>(kDigitalObjectsModeLoggingOn)) {
      return;
    }
    xenontvConsole_s* console = workspace->console;
    LogOn(console);
    if (console->mode != kConsoleModeInactive || workspace->mode == kDigitalObjectsModeInactive) {
      return;
    }
    mode = static_cast<uint32_t>(kDigitalObjectsModeInactive);
  }
}
DETIP_NATIVE(sub_821C5018, meAppMainDigitalObjectsSetMode);

// XTS_PinataServiceGift_OnCommit(userIndex, sendTo, description, size, data, context): the service took a gift; logged,
// then passed to the game's callback.
void XTS_PinataServiceGift_OnCommit(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t context) {
  const appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  xenontv::xenontvConsoleSendToLog(workspace->console, kLogGift, kGiftCommitted);
  if (workspace->callbacks.giftOnCommit) {
    workspace->callbacks.giftOnCommit(userIndex, sendTo, description, size, data, context);
  }
}
DETIP_NATIVE(sub_821C50A0, XTS_PinataServiceGift_OnCommit);

// XTS_PinataServiceGift_OnRollback(userIndex, sendTo, description, size, data, result): a gift failed; logged with its
// result, then passed to the game's callback.
void XTS_PinataServiceGift_OnRollback(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t result) {
  const appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  xenontv::xenontvConsoleSendToLog(workspace->console, kLogGift, kGiftRolledBack, result);
  if (workspace->callbacks.giftOnRollback) {
    workspace->callbacks.giftOnRollback(userIndex, sendTo, description, size, data, result);
  }
}
DETIP_NATIVE(sub_821C5118, XTS_PinataServiceGift_OnRollback);

// XTS_PinataServiceRetrieveForUser_OnCommit(userIndex, unused, response): the gifts waiting for a user, parsed from the
// service's response (at most 10) and handed to the retrieve callbacks between a start (with the count) and an end.
// Gifts under 40 or over 8000 bytes are logged and dropped. The original calls the receive callback without a null
// check; natively a missing one would stop the program, so it is checked (the game's controller always sets it).
void XTS_PinataServiceRetrieveForUser_OnCommit(uint32_t userIndex, uint32_t unused, const void* response) {
  platform::online::PinataServiceResult_s results[kMaxResults];
  const appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  const appMainDigitalObjectsCallbacks_s& callbacks = workspace->callbacks;
  uint32_t count = 0;
  uint32_t total = 0;
  const int32_t result = platform::online::PinataServiceRetrieveParseResults(response, kMaxResults, &count, results, &total);
  if (result < 0) {
    if (result == kParseBufferOverflow) {
      xenontv::xenontvConsoleSendToLog(workspace->console, kLogRetrieve, kParseOverflow, static_cast<uint32_t>(kParseBufferOverflow), kResultMaxSize);
    } else {
      xenontv::xenontvConsoleSendToLog(workspace->console, kLogRetrieve, kParseFailed, static_cast<uint32_t>(result));
    }
    return;
  }
  xenontv::xenontvConsoleSendToLog(workspace->console, kLogRetrieve, kReceivedGifts, total);
  if (count == 0) {
    return;
  }
  if (callbacks.retrieveOnCommitStart) {
    callbacks.retrieveOnCommitStart(count);
  }
  for (uint32_t i = 0; i < count; ++i) {
    const platform::online::PinataServiceResult_s& gift = results[i];
    const uint32_t size = gift.size;
    if (size > kResultMaxSize || size < kResultMinSize) {
      xenontv::xenontvConsoleSendToLog(workspace->console, kLogRetrieve, kReceivedGiftDiscarded, size, gift.description);
    } else {
      xenontv::xenontvConsoleSendToLog(workspace->console, kLogRetrieve, kReceivedGift, size, gift.description);
      if (callbacks.retrieveOnCommit) {
        callbacks.retrieveOnCommit(userIndex, gift.data, gift.size, 1);
      }
    }
  }
  if (callbacks.retrieveOnCommitEnd) {
    callbacks.retrieveOnCommitEnd();
  }
}
DETIP_NATIVE(sub_821C5198, XTS_PinataServiceRetrieveForUser_OnCommit);

// XTS_PinataServiceRetrieveForUser_OnRollback(userIndex, unused, result): retrieving failed; logged with its result,
// then passed to the game's callback.
void XTS_PinataServiceRetrieveForUser_OnRollback(uint32_t userIndex, uint32_t unused, uint32_t result) {
  const appMainDigitalObjectsWorkspace_s* workspace = appMainDigitalObjectsGetWorkspace();
  xenontv::xenontvConsoleSendToLog(workspace->console, kLogRetrieve, kRetrieveRolledBack, result);
  if (workspace->callbacks.retrieveOnRollback) {
    workspace->callbacks.retrieveOnRollback(result);
  }
}
DETIP_NATIVE(sub_821C5328, XTS_PinataServiceRetrieveForUser_OnRollback);

}  // namespace detip::native::app
