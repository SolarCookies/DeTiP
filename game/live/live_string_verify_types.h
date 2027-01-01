// live_string_verify_types: the strings the online service checks (a rename, a name another box gave), in a header of
// their own so the pinata actor, which keeps one, can include it without the rest of live_types.h (whose pending
// declarations clash with the pinata modules').

#pragma once

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "platform/platform_win32.h"

namespace detip::native::live {

// STRING_DATA: a string to check, its length and the string (6 bytes on the guest).
#pragma pack(push, 2)
struct liveSupportString_s {
  uint16_t length;
  Ptr<char16_t> string;
};
#pragma pack(pop)

// liveSupportStringVerify_s: strings checked by the online service (60 bytes on the guest): the strings, the
// service's response (XSTRING_VERIFY_RESPONSE: the count, then the results), the overlapped, the last result and the
// flags (1 executed, 2 asynchronous, 4 pending, 8 requested).
struct liveSupportStringVerify_s {
  ds::dsList2_s strings;               // +0x00 liveSupportString_s
  Ptr<void> reply;                     // +0x14
  platform::AsyncResult_s overlapped;  // +0x18
  uint32_t lastError;                  // +0x34
  uint32_t flags;                      // +0x38
};

}  // namespace detip::native::live
