#pragma once

// What the parts of platform_win32 share, private to the platform layer: the Win32 error numbers, the handle table and
// the objects behind handles, the completions queued for a thread's alertable sleep, the save content mounts and the
// mapping of the game's paths onto the file roots.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "platform/platform_time.h"
#include "platform/platform_win32.h"

namespace detip::native::platform::detail {

// The Win32 errors the calls answer with (platform_win32.h lists what each means to the game).
inline constexpr uint32_t kErrorSuccess = 0;
inline constexpr uint32_t kErrorFileNotFound = 2;
inline constexpr uint32_t kErrorPathNotFound = 3;
inline constexpr uint32_t kErrorAccessDenied = 5;
inline constexpr uint32_t kErrorInvalidHandle = 6;
inline constexpr uint32_t kErrorNotEnoughMemory = 8;
inline constexpr uint32_t kErrorNoMoreFiles = 18;
inline constexpr uint32_t kErrorGenFailure = 31;
inline constexpr uint32_t kErrorHandleEof = 38;
inline constexpr uint32_t kErrorFileExists = 80;
inline constexpr uint32_t kErrorInvalidParameter = 87;
inline constexpr uint32_t kErrorDiskFull = 112;
inline constexpr uint32_t kErrorInsufficientBuffer = 122;
inline constexpr uint32_t kErrorInvalidName = 123;
inline constexpr uint32_t kErrorNegativeSeek = 131;
inline constexpr uint32_t kErrorAlreadyExists = 183;
inline constexpr uint32_t kErrorIoIncomplete = 996;
inline constexpr uint32_t kErrorIoPending = 997;
inline constexpr uint32_t kErrorNotFound = 1168;
inline constexpr uint32_t kErrorCancelled = 1223;
inline constexpr uint32_t kErrorNoSuchUser = 1317;
inline constexpr uint32_t kErrorFunctionFailed = 1627;

// HRESULT_FROM_WIN32: how the console reports a Win32 error as an extended error.
constexpr uint32_t HresultFromWin32(uint32_t error) {
  return error == 0 ? 0u : (error & 0xFFFFu) | 0x80070000u;
}

// The calling thread's extended error of its last call made without an async state (XGetOverlappedExtendedError(0)).
void SetLastExtendedError(uint32_t error);
uint32_t LastExtendedError();

// ---------------------------------------------------------------------------------------------------------------------
// The handle table
// ---------------------------------------------------------------------------------------------------------------------

enum class WaitResult : uint8_t { kSignalled, kTimedOut, kNotWaitable };

// What a handle names. A thread, an event or a listener can be waited on; the rest answer kNotWaitable unless they
// say otherwise.
class HandleObject {
 public:
  virtual ~HandleObject() = default;
  // Waits until the object is signalled, at most `timeout` (none: for ever).
  virtual WaitResult Wait(std::optional<Ticks> timeout) { return WaitResult::kNotWaitable; }
};

// A new handle for `object` (never 0 or kInvalidHandle), or kInvalidHandle for a null object.
Handle HandleAdd(std::shared_ptr<HandleObject> object);
// The object a handle names, null for a handle that is not open. The object stays alive while it is held, so a wait
// outlives a HandleClose on another thread.
std::shared_ptr<HandleObject> HandleFind(Handle handle);

template <typename T>
std::shared_ptr<T> HandleFindAs(Handle handle) {
  return std::dynamic_pointer_cast<T>(HandleFind(handle));
}

// The event a finished IO or call sets, when the state names one (0 names none).
void SignalEvent(Handle event);

// A completion (ReadFileEx's) queued for the calling thread; it runs in the thread's next alertable SleepEx.
void QueueCompletion(std::function<void()> completion);

// ---------------------------------------------------------------------------------------------------------------------
// Paths and save content mounts
// ---------------------------------------------------------------------------------------------------------------------

// A save content's folder mounted under a root name (the game's drive name before the colon, any case), replacing
// what was there; removing it answers whether there was one.
void MountSet(std::string_view rootName, const std::filesystem::path& folder);
bool MountRemove(std::string_view rootName);

// A game path on the host: where it is, and whether it may be written (it is inside the save root).
struct HostPath {
  std::filesystem::path path;
  bool writable = false;
};

// The host path of a game path (platform_win32.h, paths): "GAME:" and a path with no drive are in the content root, a
// mounted root name in its content's folder. Nothing for an unknown drive, or a path that climbs out of its root.
std::optional<HostPath> MapGamePath(const char* path);

// The error a path that is not there answers: 2 when its folder is there, else 3.
uint32_t MissingPathError(const std::filesystem::path& path);

// A host path as UTF-8 text, for SDL and the log.
std::string PathText(const std::filesystem::path& path);

}  // namespace detip::native::platform::detail
