// xenontv_console, native: the XTS (Xbox telemetry) console: the log event levels, the console's tick through its
// modes, its log, the logon, the mode switch, and the logger's reference count and destructor. XTS itself is the online
// layer's (xenontv_pending.h).

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <unordered_map>

#include "core/native.h"
#include "game/app/app_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/xenontv/xenontv.h"
#include "game/xenontv/xenontv_pending.h"
#include "lib/bsdiffwrapper/bsdiffwrapper.h"
#include "lib/libcmt/libcmt.h"

namespace detip::native::libcmt {

// operator delete(block) (the guest CRT's). (As in ui_xui_frontend_pending.h.)
void operator_delete(void* block);

}  // namespace detip::native::libcmt

namespace detip::native::xenontv {

namespace {

constexpr int32_t kModeNull = 0;
constexpr int32_t kModeIdle = 1;
constexpr int32_t kModeLogon = 2;
constexpr int32_t kModeRunning = 3;
constexpr int32_t kModeSecondTask = 4;

constexpr uint32_t kTaskPending = 0x8000000Au;
constexpr uint32_t kAlreadyInitialised = 0x80500051u;
constexpr uint32_t kLevelConsole = 101;
constexpr uint32_t kLogBufferSize = 1023;

// The permission the console asks for (0x82129CC8, a wide string).
constexpr char16_t kPermissionName[] = u"Xts.Titles.Pinata.WebServices.Service.Gift";

// The text of the last log line (0x83E9E2D8).
char* LogBuffer() {
  static char buffer[kLogBufferSize + 1];
  return buffer;
}

// nullsub_1, the logger's Log in retail (+0x28).
uint32_t LogNothing(xenontvLogger_s*, uint32_t, uint32_t, const char*) {
  return 0;
}

void AddRefNothing(xenontvLogger_s*, const char*) {}
uint32_t ReleaseNothing(xenontvLogger_s*) {
  return 0;
}

// The vtable a new logger starts with (RefCounted<xenontvLogger>, 0x82129E74) and the one its destructor puts back
// (xenontvLogger, 0x82129ED4).
const xenontvLoggerVtable_s kNewLoggerVtable = {RefCounted_xenontvLogger___AddRef, RefCounted_xenontvLogger___Release, ILogEvent__LogNoise, ILogEvent__LogDebug, ILogEvent__LogInfo, ILogEvent__LogInfoAlways, ILogEvent__LogWarning, ILogEvent__LogError, ILogEvent__LogRelease, xenontvLogger__Log, LogNothing, xenontvLogger__Destruct};
const xenontvLoggerVtable_s kLoggerVtable = {AddRefNothing, ReleaseNothing, ILogEvent__LogNoise, ILogEvent__LogDebug, ILogEvent__LogInfo, ILogEvent__LogInfoAlways, ILogEvent__LogWarning, ILogEvent__LogError, ILogEvent__LogRelease, xenontvLogger__Log, LogNothing, xenontvLogger__Destruct};

// The ILogEvent part's vtables (0x82129EA4 new, 0x82129F04 destroyed); the decompiled code never calls through them.
const uint32_t kNewLoggerLogEventVtable[4] = {};
const uint32_t kLoggerLogEventVtable[4] = {};

// ILogEvent::Log at one level (and whether it always logs).
uint32_t LogAt(xenontvLogger_s* self, uint32_t always, uint32_t level, uint32_t flags, const char* text) {
  return self->vtable->logEvent(self, always, level, flags, text);
}

xenontvLogger_s* LoggerOf(const app::xenontvConsole_s* console) {
  return static_cast<xenontvLogger_s*>(console->log.get());
}

xenontvTask_s* TaskOf(const app::xenontvConsole_s* console) {
  return static_cast<xenontvTask_s*>(console->handle.get());
}

// The second task (+0x14). app_types.h keeps that field as a word, which cannot hold a pointer in 64 bit mode, so the
// task is kept beside the console by its address until the field is retyped.
xenontvTask_s*& SecondTaskOf(const app::xenontvConsole_s* console) {
  static std::unordered_map<const app::xenontvConsole_s*, xenontvTask_s*> tasks;
  return tasks[console];
}

// A console task ticked: the XTS task continued, its result and the tick's kept; the tick's result.
uint32_t TickTask(xenontvTask_s* task) {
  const uint32_t continued = platform::online::XtsTaskContinue(task->xts);
  task->own = continued;
  const uint32_t result = xenontvTaskHandleTick(continued);
  task->result = result;
  return result;
}

// The tick error logged with the first task's two results.
void LogTickError(app::xenontvConsole_s* console) {
  const xenontvTask_s* task = TaskOf(console);
  xenontvConsoleSendToLog(console, kLevelConsole, "Error during ticking - 0x%08x from 0x%08x - hoping we autorecover", task->result, task->own);
}

// A console task allocated and cleared.
xenontvTask_s* NewTask() {
  xenontvTask_s* const task = static_cast<xenontvTask_s*>(gl::glMemAlloc(sizeof(xenontvTask_s)));
  gl::glMemClear1(task, 0, sizeof(xenontvTask_s));
  task->xts = 0;
  return task;
}

// A console task's XTS task closed (its result kept) and the task freed.
void FreeTask(xenontvTask_s* task) {
  const uint32_t xts = task->xts;
  if (xts != 0) {
    task->result = platform::online::XtsTaskClose(xts);
    task->xts = 0;
  }
  gl::glMemFree(task);
}

// The console's first start: its first task, a new logger (AddRef'd), its second task, and the welcome line.
void StartConsole(app::xenontvConsole_s* console) {
  console->handle = NewTask();
  xenontvLogger_s* const logger = static_cast<xenontvLogger_s*>(libcmt::operator_new(sizeof(xenontvLogger_s)));
  if (logger != nullptr) {
    logger->vtable = &kNewLoggerVtable;
    logger->logEventVtable = kNewLoggerLogEventVtable;
    logger->unknown_08 = 0;
    logger->unknown_0C = 0;
    logger->unknown_10 = 0;
    logger->refCount = 0;
  }
  console->log = logger;
  // Retail calls through the logger's vtable even when the allocation failed; operator_new throws instead natively.
  logger->vtable->addRef(logger, "foo");
  xenontvLogger_s* const kept = LoggerOf(console);
  kept->unknown_08 = 0;
  kept->unknown_0C = 0;
  kept->unknown_10 = 0;
  console->permissions = 0;
  SecondTaskOf(console) = NewTask();
  xenontvConsoleSendToLog(console, kLevelConsole, "Welcome to our log.");
}

// The console's work on entering `mode`; true when it falls back to inactive (a failed logon or permission check).
bool EnterMode(app::xenontvConsole_s* console, int32_t mode) {
  switch (mode) {
    case kModeNull:
      xenontvConsoleSendToLog(console, kLevelConsole, "Console in mode NULL");
      FreeTask(TaskOf(console));
      console->permissions = 0;
      console->handle = nullptr;
      FreeTask(SecondTaskOf(console));
      SecondTaskOf(console) = nullptr;
      return false;
    case kModeIdle:
      xenontvConsoleSendToLog(console, kLevelConsole, "Console in mode Inactive");
      return false;
    case kModeLogon:
      xenontvConsoleSendToLog(console, kLevelConsole, "Console in mode LoggingOn");
      return meXenontvConsoleRunLogon(console) == 0;
    case kModeRunning: {
      xenontvConsoleSendToLog(console, kLevelConsole, "Console in mode CheckingPermissions");
      const int32_t result = platform::online::XtsWebServicesSecurityHasPermission(console->userIndex, kPermissionName, &console->permissions, &SecondTaskOf(console)->xts);
      if (result >= 0) {
        return false;
      }
      xenontvConsoleSendToLog(console, kLevelConsole, "Failure with XTS_WebServicesSecurityHasPermission (%d - 0x%08x).", result, result);
      return true;
    }
    case kModeSecondTask:
      xenontvConsoleSendToLog(console, kLevelConsole, "Console in mode Active");
      return false;
    default:
      return false;
  }
}

}  // namespace

// ILogEvent::LogNoise(self, flags, text): logged at level 0.
uint32_t ILogEvent__LogNoise(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 0, 0, flags, text);
}
DETIP_NATIVE(sub_822A7F20, ILogEvent__LogNoise);

// ILogEvent::LogDebug(self, flags, text): logged at level 1.
uint32_t ILogEvent__LogDebug(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 0, 1, flags, text);
}
DETIP_NATIVE(sub_822A7F40, ILogEvent__LogDebug);

// ILogEvent::LogInfo(self, flags, text): logged at level 2.
uint32_t ILogEvent__LogInfo(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 0, 2, flags, text);
}
DETIP_NATIVE(sub_822A7F60, ILogEvent__LogInfo);

// ILogEvent::LogInfoAlways(self, flags, text): logged at level 2, always.
uint32_t ILogEvent__LogInfoAlways(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 1, 2, flags, text);
}
DETIP_NATIVE(sub_822A7F80, ILogEvent__LogInfoAlways);

// ILogEvent::LogWarning(self, flags, text): logged at level 3.
uint32_t ILogEvent__LogWarning(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 0, 3, flags, text);
}
DETIP_NATIVE(sub_822A7FA0, ILogEvent__LogWarning);

// ILogEvent::LogError(self, flags, text): logged at level 4.
uint32_t ILogEvent__LogError(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 0, 4, flags, text);
}
DETIP_NATIVE(sub_822A7FC0, ILogEvent__LogError);

// ILogEvent::LogRelease(self, flags, text): logged at level 5.
uint32_t ILogEvent__LogRelease(xenontvLogger_s* self, uint32_t flags, const char* text) {
  return LogAt(self, 0, 5, flags, text);
}
DETIP_NATIVE(sub_822A7FE0, ILogEvent__LogRelease);

// xenontvConsoleTick(console): the console's tasks ticked by mode. Logging on (2) moves to running (3) once its task is
// done; running ticks both tasks and, when the second is done, goes on to active (4) or idles (1); mode 4 ticks the
// first task. A task error other than pending is logged. (The guest returns the last tick's result, which no caller
// reads.)
void xenontvConsoleTick(app::xenontvConsole_s* console) {
  const int32_t mode = console->mode;
  if (mode == kModeLogon) {
    const uint32_t result = TickTask(TaskOf(console));
    if (result == kTaskPending) {
      return;
    }
    if (result != 0) {
      LogTickError(console);
      return;
    }
    meXenontvConsoleSetMode(console, kModeRunning);
    return;
  }
  if (mode == kModeRunning) {
    const uint32_t first = TickTask(TaskOf(console));
    if (first != kTaskPending && first != 0) {
      LogTickError(console);
    }
    const uint32_t result = TickTask(SecondTaskOf(console));
    if (result != 0) {
      return;
    }
    meXenontvConsoleSetMode(console, console->permissions != 0 ? kModeSecondTask : kModeIdle);
    return;
  }
  if (mode == kModeSecondTask) {
    const uint32_t result = TickTask(TaskOf(console));
    if (result == kTaskPending || result == 0) {
      return;
    }
    LogTickError(console);
  }
}
DETIP_NATIVE(sub_822A8000, xenontvConsoleTick);

// xenontvConsoleSendToLog(console, level, format, ...): the line formatted into the log buffer (at most 1022
// characters) and given to the console's logger.
void xenontvConsoleSendToLog(app::xenontvConsole_s* console, uint32_t level, const char* format, ...) {
  char* const buffer = LogBuffer();
  va_list arguments;
  va_start(arguments, format);
  libcmt::_vsnprintf_s(buffer, kLogBufferSize, kLogBufferSize - 1, format, arguments);  // some of its lines hold wide text
  va_end(arguments);
  xenontvLogger_s* const logger = LoggerOf(console);
  logger->vtable->log(logger, level, 0, buffer);
}
DETIP_NATIVE(sub_822A8180, xenontvConsoleSendToLog);

// meXenontvConsoleRunLogon(console): XTS initialised for the console's logger (an already initialised system moves to
// mode 4) and its network event handler set; 0 with the failure logged, else 1.
int32_t meXenontvConsoleRunLogon(app::xenontvConsole_s* console) {
  xenontvConsoleSendToLog(console, kLevelConsole, "*** INITIALISING XTS ***");
  const uint32_t result = platform::online::XtsInitialize(console->log, "profile", "pintranlog", &TaskOf(console)->xts);
  if (result == kAlreadyInitialised) {
    xenontvConsoleSendToLog(console, kLevelConsole, "Attempting to reinitialise the system. Skipping this.");
    meXenontvConsoleSetMode(console, kModeSecondTask);
  } else if (static_cast<int32_t>(result) < 0) {
    xenontvConsoleSendToLog(console, kLevelConsole, "Failure with XTS_Initialize (%d - 0x%08x). Is serverinfo.txt available in the root?", result, result);
    return 0;
  }
  xenontvLogger_s* const logger = LoggerOf(console);
  void* const handler = logger != nullptr ? reinterpret_cast<uint8_t*>(logger) + offsetof(xenontvLogger_s, logEventVtable) : nullptr;
  const uint32_t set = platform::online::XtsSetNetworkEventHandler(handler);
  if (static_cast<int32_t>(set) < 0) {
    xenontvConsoleSendToLog(console, kLevelConsole, "Failure with XTS_SetNetworkEventHandler (%d - 0x%08x)", set, set);
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_822A8490, meXenontvConsoleRunLogon);

// meXenontvConsoleSetMode(console, mode): the console moved to `mode` (nothing when it is in it already). Leaving NULL
// (0) starts the console first; a failed logon or permission check falls back to inactive (1), unless the attempt
// already left the console there.
void meXenontvConsoleSetMode(app::xenontvConsole_s* console, int32_t mode) {
  if (console->mode == mode) {
    return;
  }
  for (;;) {
    if (console->mode == 0) {
      StartConsole(console);
    }
    console->mode = mode;
    if (!EnterMode(console, mode) || console->mode == kModeIdle) {
      return;
    }
    mode = kModeIdle;
  }
}
DETIP_NATIVE(sub_822A8200, meXenontvConsoleSetMode);

// RefCounted<xenontvLogger>::AddRef(self, name): the reference count raised atomically (name is not read).
void RefCounted_xenontvLogger___AddRef(xenontvLogger_s* self, [[maybe_unused]] const char* name) {
  std::atomic_ref<uint32_t>(self->refCount).fetch_add(1, std::memory_order_acq_rel);
}
DETIP_NATIVE(sub_822A85A8, RefCounted_xenontvLogger___AddRef);

// RefCounted<xenontvLogger>::Release(self): the reference count lowered atomically; at zero the logger destroys itself
// (its vtable's destructor with flag 1). The guest leaves self in r3 otherwise, or the destructor's result: natively 0
// and 1.
uint32_t RefCounted_xenontvLogger___Release(xenontvLogger_s* self) {
  const uint32_t left = std::atomic_ref<uint32_t>(self->refCount).fetch_sub(1, std::memory_order_acq_rel) - 1;
  if (left != 0 || self == nullptr) {
    return 0;
  }
  self->vtable->destruct(self, 1);
  return 1;
}
DETIP_NATIVE(sub_822A85D0, RefCounted_xenontvLogger___Release);

// The logger's destructor (self, flags) (name proposed: xenontvLogger::~xenontvLogger): its vtables put back, and the
// logger freed for flag 1; self.
xenontvLogger_s* xenontvLogger__Destruct(xenontvLogger_s* self, uint32_t flags) {
  self->vtable = &kLoggerVtable;
  self->logEventVtable = kLoggerLogEventVtable;
  if ((flags & 1) != 0) {
    libcmt::operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_822A8620, xenontvLogger__Destruct);

}  // namespace detip::native::xenontv
