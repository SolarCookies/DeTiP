// live_support_string, native: strings checked by the online service, at most eight checks at once (stage 1
// game/live/live_support/live_support_string.cpp).

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_online_pending.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kFlagExecuted = 1;
constexpr uint32_t kFlagUseOverlapped = 2;
constexpr uint32_t kFlagPending = 4;
constexpr uint32_t kFlagRequested = 8;

constexpr int32_t kMaxVerifies = 8;
constexpr const char* kLocale = "en-us";  // 0x82119EC0
constexpr uint32_t kStillProcessing = 996;    // ERROR_IO_INCOMPLETE
constexpr uint32_t kErrorNotSignedOn = 4304;  // the check's result when the module is no longer signed on

// The checks in flight (the guest's word at 0x83D3CA48), at most 8.
int32_t& VerifiesRunning() {
  static int32_t running = 0;
  return running;
}

}  // namespace

// liveSupportStringVerifyInitData(data, allocSize): an empty string list growing by allocSize, nothing requested.
void liveSupportStringVerifyInitData(liveSupportStringVerify_s* verify, uint32_t count) {
  verify->reply = nullptr;
  verify->lastError = 0;
  verify->flags = 0;
  ds::dsList2ConstructX(&verify->strings, sizeof(liveSupportString_s), static_cast<int32_t>(count), 0);
  std::memset(&verify->overlapped, 0, sizeof(verify->overlapped));
}
DETIP_NATIVE(sub_8223E1D8, liveSupportStringVerifyInitData);

// liveSupportStringVerifyReleaseData(data): a check in flight waited for, every string freed, the response freed and
// the data reset.
void liveSupportStringVerifyReleaseData(liveSupportStringVerify_s* verify) {
  uint32_t finished = 0;
  while (verify->flags & kFlagPending) {
    liveSupportStringVerifyHasFinishedProcessing(verify, &finished);
  }
  ds::dsList2_s* list = &verify->strings;
  uint8_t* top = list->top;
  for (uint8_t* unit = list->base; unit < top; unit += sizeof(liveSupportString_s)) {
    liveSupportString_s* string = reinterpret_cast<liveSupportString_s*>(unit);
    if (string->string) {
      gl::glMemFree(string->string);
    }
    string->length = 0;
  }
  void* response = verify->reply;
  list->listSize = 0;
  list->top = list->base;
  if (response != nullptr) {
    gl::glMemFree(response);
    verify->reply = nullptr;
  }
  verify->flags = 0;
  std::memset(&verify->overlapped, 0, sizeof(verify->overlapped));
}
DETIP_NATIVE(sub_8223E230, liveSupportStringVerifyReleaseData);

// liveSupportStringVerifyAddString(data, string): a copy of the string added to the list. Returns its index.
uint32_t liveSupportStringVerifyAddString(liveSupportStringVerify_s* verify, const char16_t* text) {
  const uint32_t index = verify->strings.listSize;
  liveSupportString_s* unit = static_cast<liveSupportString_s*>(ds::dsList2Insert(&verify->strings));
  const uint32_t length = static_cast<uint32_t>(xapi::lstrlenW(text)) & 0xFFFF;
  unit->length = static_cast<uint16_t>(length);
  char16_t* copy = static_cast<char16_t*>(gl::glMemAlloc((length + 1) * 2));
  unit->string = copy;
  libcmt::wcsncpy_s(copy, static_cast<uint32_t>(unit->length) + 1, text, unit->length);
  return index;
}
DETIP_NATIVE(sub_8223E2E8, liveSupportStringVerifyAddString);

// liveSupportStringVerifyHasFinishedProcessing(data, finished): *finished becomes whether the check is over. Not yet
// requested, or requested and not yet started (it starts now), gives 996; a finished check gives its result (4304 when
// the module is no longer signed on), and 0 when there is nothing in flight.
uint32_t liveSupportStringVerifyHasFinishedProcessing(liveSupportStringVerify_s* verify, uint32_t* done) {
  *done = 0;
  const uint32_t flags = verify->flags;
  if ((flags & kFlagRequested) == 0) {
    return kStillProcessing;
  }
  if ((flags & kFlagExecuted) == 0) {
    meExecuteStringVerify(verify);
    return kStillProcessing;
  }
  if ((flags & kFlagPending) == 0) {
    return 0;
  }
  if (liveMainGetWorkspace()->state != kMainStateSignedOn) {
    const int32_t running = VerifiesRunning();
    verify->lastError = kErrorNotSignedOn;
    verify->flags = flags & ~kFlagPending;
    *done = 1;
    VerifiesRunning() = running - 1;
    return kErrorNotSignedOn;
  }
  if (verify->overlapped.internalLow == kErrorIoPending) {
    return kStillProcessing;
  }
  const uint32_t result = platform::AsyncGetExtendedError(&verify->overlapped);
  const uint32_t now = verify->flags;
  const int32_t running = VerifiesRunning();
  verify->lastError = result;
  *done = 1;
  verify->flags = now & ~kFlagPending;
  VerifiesRunning() = running - 1;
  return result;
}
DETIP_NATIVE(sub_8223E348, liveSupportStringVerifyHasFinishedProcessing);

// liveSupportStringVerifyReplyGetResultAt(reply, index) and liveSupportStringVerifyReplyGetResult(reply): the service's
// result word for a string of a verify's reply, or the first string's (the original reads them inline, through the
// address at +2 of the reply); natively the words follow the count at kStringVerifyReplyResults (live_online_pending.h).
int32_t liveSupportStringVerifyReplyGetResultAt(const void* reply, uint32_t index) {
  int32_t result = 0;
  std::memcpy(&result, static_cast<const uint8_t*>(reply) + platform::online::kStringVerifyReplyResults + index * sizeof(result), sizeof(result));
  return result;
}

int32_t liveSupportStringVerifyReplyGetResult(const void* reply) {
  return liveSupportStringVerifyReplyGetResultAt(reply, 0);
}

// liveSupportStringVerifyGetString(data): the first string of the check (the original reads it inline, through the
// address at +2 of the list's first block). The rename a finished check applies names the pinata with it.
const char16_t* liveSupportStringVerifyGetString(const liveSupportStringVerify_s* verify) {
  return reinterpret_cast<const liveSupportString_s*>(verify->strings.base.get())->string.get();
}

// meExecuteStringVerify(data): the check started when fewer than eight run: a response buffer for the strings, and the
// service's check (asynchronous with kFlagUseOverlapped). Returns 1 when it runs, 0 when it could not start.
uint32_t meExecuteStringVerify(liveSupportStringVerify_s* verify) {
  if (VerifiesRunning() >= kMaxVerifies) {
    return 0;
  }
  const ds::dsList2_s* list = &verify->strings;
  const uint32_t count = list->listSize;
  const uint32_t flags = verify->flags;
  const uint8_t* strings = list->base;
  const uint32_t size = (count << 2) + 6;
  void* response = gl::glMemAlloc(size);
  verify->reply = response;
  platform::AsyncResult_s* overlapped = (flags & kFlagUseOverlapped) ? &verify->overlapped : nullptr;
  const uint32_t result = platform::online::StringVerify(0, kLocale, count, strings, size, response, overlapped);
  const uint32_t executed = verify->flags | kFlagExecuted;
  const int32_t running = VerifiesRunning() + 1;
  verify->lastError = result;
  verify->flags = executed;
  VerifiesRunning() = running;
  if (result != 0 && result != kErrorIoPending) {
    VerifiesRunning() = running - 1;
    return 0;
  }
  verify->flags = executed | kFlagPending;
  return 1;
}
DETIP_NATIVE(sub_8223E420, meExecuteStringVerify);

}  // namespace detip::native::live
