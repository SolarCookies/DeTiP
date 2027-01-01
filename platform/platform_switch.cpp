// What the Switch needs of the program: its threads, aborts and files.
//
// Threads. libnx starts a thread on the core of the one that made it, where it stays, with a stack of 128 KB, and the kernel
// lets threads share a core by turns at one priority only. Every thread in the program, the C++ library's and SDL's too, is
// made by pthread_create, which the link redirects here (-Wl,--wrap=pthread_create, CMakeLists.txt): each may run on the three
// cores a program has, at the priority that takes turns (SDL_SYS_SetThreadPriority moves it from there when asked), with the
// stack a thread has on a PC. The library has no pthread_detach (it answers that there is none, which the C++ library throws
// as an error and ends the program over), so the link redirects that here as well: a thread let go is kept in a list, and what
// it held is freed, as joining it does, once it has ended and another is made or let go.
//
// Aborts. The library's abort leaves the program without a word. Ours stops it at a trap, which the crash reports see
// (platform_crash_switch.cpp).
//
// Files. The console's file system does not rename a file to the name of another, which POSIX and Windows' own replacing
// rename do and everything that writes a file beside the old one and then swaps them counts on (the saves, the settings, the
// mods' files). The link redirects rename here too: when the name is taken by a file, that file is removed first. The two
// steps are not one, but a save's version before it is on the card by then (platform_save_file.cpp). Nor has a file on the
// card permissions, and the library answers a program that sets them with an error, at which std::filesystem::copy_file, which
// gives a copy the permissions of the file it is made from, gives up before it copies anything. The link redirects fchmod
// here as well, which has nothing to do and says it is done.
//
// What the program ships with is packed into the .nro (cmake/Platform/NintendoSwitch.cmake) and read through the library's romfs
// device, so the player has one file to copy.

#include "platform/platform_switch.h"

#include <cstdio>
#include <memory>
#include <mutex>
#include <new>
#include <vector>

#include <errno.h>
#include <pthread.h>
#include <switch.h>
#include <sys/stat.h>
#include <unistd.h>

#include "platform/platform_log.h"

namespace {

constexpr u32 kAllCores = 0x7;             // 0 to 2; the system has core 3
constexpr s32 kNoPreferredCore = -1;
constexpr u32 kTurnTakingPriority = 0x3B;
constexpr size_t kStackBytes = 1024 * 1024;

struct Start {
  void* (*run)(void*);
  void* argument;
};

void* RunThread(void* argument) {
  const std::unique_ptr<Start> held(static_cast<Start*>(argument));
  const Start start = *held;
  svcSetThreadCoreMask(CUR_THREAD_HANDLE, kNoPreferredCore, kAllCores);
  svcSetThreadPriority(CUR_THREAD_HANDLE, kTurnTakingPriority);
  return start.run(start.argument);
}

// The threads let go of that have not been freed yet.
struct Detached {
  std::mutex mutex;
  std::vector<pthread_t> threads;
};

Detached& DetachedThreads() {
  static Detached detached;
  return detached;
}

bool HasEnded(pthread_t thread) {
  // libnx's pthread_t points at its Thread, and a thread's handle is signalled once the thread has ended.
  return R_SUCCEEDED(waitSingleHandle(reinterpret_cast<const Thread*>(thread)->handle, 0));
}

void FreeEndedThreads() {
  Detached& detached = DetachedThreads();
  std::lock_guard lock(detached.mutex);
  std::erase_if(detached.threads, [](pthread_t thread) { return HasEnded(thread) && pthread_join(thread, nullptr) == 0; });
}

}  // namespace

namespace detip::native::platform {

std::filesystem::path SwitchPackedFiles() {
  static const Result mounted = [] {
    const Result result = romfsMountSelf("romfs");
    if (R_FAILED(result)) LogError("platform: the files packed into the program cannot be read (0x{:X})", result);
    return result;
  }();
  return R_SUCCEEDED(mounted) ? "romfs:/" : "";
}

void SwitchSetAutoSleep(bool allowed) {
  appletSetAutoSleepDisabled(!allowed);
}

}  // namespace detip::native::platform

extern "C" {

int __real_pthread_create(pthread_t* thread, const pthread_attr_t* attributes, void* (*run)(void*), void* argument);

int __wrap_pthread_create(pthread_t* thread, const pthread_attr_t* attributes, void* (*run)(void*), void* argument) {
  pthread_attr_t own;
  if (attributes) {
    own = *attributes;
  } else if (const int error = pthread_attr_init(&own); error != 0) {
    return error;
  }
  size_t stack = 0;
  pthread_attr_getstacksize(&own, &stack);
  if (stack < kStackBytes) pthread_attr_setstacksize(&own, kStackBytes);
  FreeEndedThreads();
  std::unique_ptr<Start> start(new (std::nothrow) Start{run, argument});
  if (!start) return EAGAIN;
  const int error = __real_pthread_create(thread, &own, RunThread, start.get());
  if (error == 0) start.release();  // the thread's now
  return error;
}

int __wrap_pthread_detach(pthread_t thread) {
  FreeEndedThreads();
  Detached& detached = DetachedThreads();
  std::lock_guard lock(detached.mutex);
  detached.threads.push_back(thread);
  return 0;
}

[[noreturn]] void __wrap_abort() {
  __builtin_trap();
}

int __real_rename(const char* from, const char* to);

int __wrap_rename(const char* from, const char* to) {
  if (__real_rename(from, to) == 0) return 0;
  const int error = errno;
  struct stat source;
  struct stat target;
  if (stat(from, &source) != 0 || stat(to, &target) != 0 || !S_ISREG(source.st_mode) || !S_ISREG(target.st_mode)) {
    errno = error;
    return -1;
  }
  return unlink(to) == 0 ? __real_rename(from, to) : -1;
}

int __wrap_fchmod(int, mode_t) {
  return 0;
}

}  // extern "C"
