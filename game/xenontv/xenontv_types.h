#pragma once

// xenontv, native: the XTS (Xbox telemetry) console's logger (stage 1 game/xenontv). The console itself is
// app::xenontvConsole_s (game/app/app_types.h).
//
// The logger is a C++ object with two vtables on the guest. Natively its vtables are tables of host functions, held by
// plain pointers like a C++ object's own (they are constant data, never saved).

#include <cstdint>

namespace detip::native::xenontv {

struct xenontvLogger_s;

// The logger's vtable as the decompiled code calls it (0x82129E74 for a new logger, 0x82129ED4 once destroyed).
struct xenontvLoggerVtable_s {
  void (*addRef)(xenontvLogger_s* self, const char* name);                                       // +0x00
  uint32_t (*release)(xenontvLogger_s* self);                                                    // +0x04
  uint32_t (*logNoise)(xenontvLogger_s* self, uint32_t flags, const char* text);                 // +0x08
  uint32_t (*logDebug)(xenontvLogger_s* self, uint32_t flags, const char* text);                 // +0x0C
  uint32_t (*logInfo)(xenontvLogger_s* self, uint32_t flags, const char* text);                  // +0x10
  uint32_t (*logInfoAlways)(xenontvLogger_s* self, uint32_t flags, const char* text);            // +0x14
  uint32_t (*logWarning)(xenontvLogger_s* self, uint32_t flags, const char* text);               // +0x18
  uint32_t (*logError)(xenontvLogger_s* self, uint32_t flags, const char* text);                 // +0x1C
  uint32_t (*logRelease)(xenontvLogger_s* self, uint32_t flags, const char* text);               // +0x20
  uint32_t (*logEvent)(xenontvLogger_s* self, uint32_t always, uint32_t level, uint32_t flags, const char* text);  // +0x24
  uint32_t (*log)(xenontvLogger_s* self, uint32_t level, uint32_t flags, const char* text);      // +0x28 nullsub_1 in retail
  xenontvLogger_s* (*destruct)(xenontvLogger_s* self, uint32_t flags);                           // +0x2C
};

// xenontvLogger: the console's logger (2072 bytes on the guest), reference counted.
struct xenontvLogger_s {
  const xenontvLoggerVtable_s* vtable;  // +0x000
  const void* logEventVtable;           // +0x004 the ILogEvent part's vtable
  uint32_t unknown_08;                  // +0x008
  uint32_t unknown_0C;                  // +0x00C
  uint32_t unknown_10;                  // +0x010
  uint8_t unknown_14[2048];             // +0x014
  uint32_t refCount;                    // +0x814
};

// A console task (12 bytes): the XTS task, the last tick's result and the task's own result.
struct xenontvTask_s {
  uint32_t xts;     // +0x00 the online layer's task handle, 0 for none
  uint32_t result;  // +0x04
  uint32_t own;     // +0x08
};
static_assert(sizeof(xenontvTask_s) == 12);

// The header of a digital object's buffer (40 bytes), the object's packed create data after it.
struct xenontvDigitalObjectHeader_s {
  uint32_t tag;            // +0x00 35
  uint8_t unknown_04[4];   // +0x04
  uint64_t xuid;           // +0x08 the user's
  uint8_t systemTime[16];  // +0x10 SYSTEMTIME
  uint32_t kind;           // +0x20
  uint32_t version;        // +0x24 3
};
static_assert(sizeof(xenontvDigitalObjectHeader_s) == 40);

}  // namespace detip::native::xenontv
