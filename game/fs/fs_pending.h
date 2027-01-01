#pragma once

// fs, native: what the native file system calls that has no native version yet. Declared only, with the guest symbol
// each stands for where it has one; they get their definitions when the platform layer, the app, the ui, the video,
// the thread and the xenontv modules go native.
//
// The file system's door to the host is the platform layer's console calls (platform/platform_win32.h: files by handle,
// events, save content, the async states), which keep the shape of the calls the game made so the native fs functions
// stay line for line with stage 1.

#include <cstdint>

#include "core/native_ptr.h"
#include "platform/platform_win32.h"

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads: a 16 byte header, then its payload

// threadMsgGetNextMail() (sub_8228D790): the calling thread's next message, or null. (Also in imap_pending.h.)
threadMsg_s* threadMsgGetNextMail();

}  // namespace detip::native::thread

namespace detip::native::xenontv {

// ZlibUncompressMemory(source, sourceSize, dest, destSize) (sub_822A88E8): a zlib stream inflated into dest, whose size
// *destSize gives and which it sets to the bytes produced.
int32_t ZlibUncompressMemory(const void* source, uint32_t sourceSize, void* dest, uint32_t* destSize);

}  // namespace detip::native::xenontv

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while something waits.
void videoMainUpdateUILoadingScreen();

}  // namespace detip::native::video

namespace detip::native::app {

// The device selector's request in the app's guide state (0x82C33E58 + 0x648), which fsGameDeviceSelect fills before
// it asks the guide for the selector: the async state, the user, whether it is wanted, the flags, the bytes needed and
// where the chosen device id goes.
struct appMainGuideDeviceSelector_s {
  platform::AsyncResult_s overlapped;  // +0x648
  int32_t userIndex;                   // +0x664
  uint32_t wanted;                     // +0x668
  uint32_t flags;                      // +0x66C
  uint64_t bytesRequired;              // +0x670
  Ptr<uint32_t> result;                // +0x678
};

// The device selector request inside the app's guide state.
appMainGuideDeviceSelector_s* appMainGetGuideDeviceSelector();

// The system flags at 0x82C33E5C (bit 2 is set while the system UI shows).
uint32_t appMainGetSystemFlags();

// meAppMainGuideSetMode(mode) (sub_821C8068): the guide asked to show mode (4 the device selector).
void meAppMainGuideSetMode(uint32_t mode);

}  // namespace detip::native::app

namespace detip::native::ui {

// MeUiSystemInst's word at +0x2C (0x83DBD4C0): the index of the signed in user.
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): strcmp. (Also in other pending headers.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// the guest CRT's own. (Also in other pending headers.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (Also in other pending
// headers.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt
