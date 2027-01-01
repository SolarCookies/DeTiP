// fs_error_ida, native: a file call's error reported. Retail 0x82212240, never decompiled in stage 1 game/fs/fs_error.cpp
// (its fsErrorReportEx), so converted straight from the IDB.
//
// The retail report looks the error up in its table of named Win32 errors (0x82BF1F28: the code, its name and its
// description, ended by a code of 0) and does nothing more for a named one. Any other is printed as "%d" into a 16 byte
// buffer of its own (0x83EA04B0), and then "Error Code" through a stack word that was never set (a retail bug the
// native version leaves out, as the target is no address). Nothing reads either; natively the fs module logs errors
// through the platform (fs_error.cpp), and this stays for faithfulness.

#include "game/fs/fs_error_ida.h"

#include <cstdint>
#include <cstdio>

#include "core/native.h"

namespace detip::native::fs {

namespace {

// The codes of the named errors, in the table's order.
constexpr int32_t kNamedErrors[] = {0x70, 0xB7, 0x52, 0x2, 0x3, 0xF, 0x57, 0x6F8, 0x8, 0xE, 0x17, 0xD, 0x12, 0x3E3, 0x6, 0x5, 0x7B, 0xCE, 0x20, 0x1D, 0x1E, 0x26, 0x10B, 0x10F0, 0x570, 0x4D5, 0x54F, 0xAA, 0x491, 0x65D, 0x51A, 0x6E, 0x4DE, 0x3E5};

// The buffer an unnamed error's number is printed into.
constexpr uint32_t kCodeTextSize = 16;
char g_codeText[kCodeTextSize];

}  // namespace

// fsErrorReportEx(function, file, error): nothing for a named error; any other printed as a number into the report's
// buffer.
void fsErrorReportEx(const char* function, const char* file, int32_t error) {
  for (const int32_t named : kNamedErrors) {
    if (named == error) {
      return;
    }
  }
  std::snprintf(g_codeText, kCodeTextSize, "%d", error);
}
DETIP_NATIVE(sub_82212240, fsErrorReportEx);

}  // namespace detip::native::fs
