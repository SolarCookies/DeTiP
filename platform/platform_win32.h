#pragma once

// The console's system calls the game makes, in the shape it made them: threads, thread local slots, events and
// waits, the clocks, the last error, files by handle, save content (the console's XContent), notifications, launch
// data, the movie player and a few more. The game's modules call these so their code stays line for line with
// stage 1; underneath they are our own, on the rest of the platform layer (platform_thread.h, platform_files.h,
// platform_time.h) and SDL3, never the Windows SDK, so the layer stays portable.
//
// * A Handle is a 32 bit number this layer hands out for a thread, an event, an open file, a save content enumerator or
//   a notification listener, as a HANDLE was on the console: never 0, kInvalidHandle (-1) for none. Numbers, not
//   pointers, so a handle fits the guest layouts in both pointer modes. HandleClose closes any of them; HandleWait
//   waits on a thread (until it ends), an event (until it is set) or a listener (until it holds a notification).
// * Errors are Win32 numbers, as the game compares them: 2 file not found, 3 path not found, 5 access denied, 6 invalid
//   handle, 18 no more files, 38 end of file, 87 invalid parameter, 183 already exists, 996 an IO still incomplete, 997
//   an IO pending, 1167 a device not connected, 1168 not found, 1317 no such user, 1627 function failed. A call that
//   answers with a flag leaves its error for GetLastError (LastError is the same), per thread.
// * Paths are the game's: a drive, a colon and a backslash separated path. "GAME:" is the installed content root
//   (platform_files.h), read only; its "beta" folder is the content root itself, as the disc's Beta folder is what an
//   install converts. The root name a save content is mounted under (SaveContentCreate) is that content's folder in the
//   save root. Nothing is ever written outside the save root: a write anywhere else fails with 5.
// * Everything finishes at once. A file IO or a save content call given an overlapped or async state does its work
//   before it returns, fills the state as the console did when the work ended (never pending), sets its event and
//   answers as a call that completed at once. The game polls the state as it did on the console and finds it done.
// * ReadFileEx's completion is the console's APC: it runs on the thread that started the read, the next time that
//   thread sleeps alertably (SleepEx with alertable set).

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::platform {

using Handle = uint32_t;
inline constexpr Handle kInvalidHandle = 0xFFFFFFFFu;

// ---------------------------------------------------------------------------------------------------------------------
// The console's structures, laid out as the game keeps them
// ---------------------------------------------------------------------------------------------------------------------

// The state of one asynchronous file IO (the OVERLAPPED a file object embeds): its status (259 while it runs, then 0 or
// the failure), the bytes it moved, where it starts in the file and the event set when it ends.
struct Overlapped_s {
  uint32_t internal;
  uint32_t internalHigh;
  uint32_t offset;
  uint32_t offsetHigh;
  Handle event;
};

// The state of one asynchronous save content or system call (the console's XOVERLAPPED, 28 bytes on the guest):
// internalLow is 997 while it runs, then its result (a Win32 error; 1627 with the HRESULT in extendedError for a
// failure the console reported that way), internalHigh what it produced (an item count, a disposition).
struct AsyncResult_s {
  uint32_t internalLow;
  uint32_t internalHigh;
  uint32_t internalContext;
  Handle event;
  Ptr<void> completionRoutine;
  Ptr<void> completionContext;
  uint32_t extendedError;
};

// The same XOVERLAPPED as the achievements check keeps it, by word: the guest's 28 bytes in both pointer modes.
struct XOverlapped_s {
  uint32_t internalLow;
  uint32_t internalHigh;
  uint32_t internalContext;
  uint32_t event;
  uint32_t completionRoutine;
  uint32_t completionContext;
  uint32_t extendedError;
};

// The same XOVERLAPPED as the camera reads and the leaderboard calls keep it: its status (997 while pending), its event
// (a handle as EventCreate() gives it) and the extended error of a failure.
struct overlapped_s {
  uint32_t status;
  uint32_t internalHigh;
  uint32_t internalContext;
  Ptr<void> event;
  Ptr<void> completionRoutine;
  uint32_t completionContext;
  uint32_t extendedError;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AsyncResult_s) == 28 && sizeof(overlapped_s) == 28);
#endif
static_assert(sizeof(XOverlapped_s) == 28);

// A file time: 100 nanosecond ticks since 1601, in two words.
struct FileTime_s {
  uint32_t lowDateTime;
  uint32_t highDateTime;
};

// The console's SYSTEMTIME: a date and a time of day in eight half words.
struct SystemTime_s {
  uint16_t year;
  uint16_t month;
  uint16_t dayOfWeek;  // 0 Sunday
  uint16_t day;
  uint16_t hour;
  uint16_t minute;
  uint16_t second;
  uint16_t milliseconds;
};

static_assert(sizeof(SystemTime_s) == 16);

// What names one save content (the console's XCONTENT_DATA, 308 bytes): its device, its type (1 for a saved game), the
// name the player sees and the file name that is its folder.
struct ContentData_s {
  uint32_t deviceId;
  uint32_t contentType;
  char16_t displayName[128];
  char fileName[42];
  uint8_t unknown_12E[2];
};

static_assert(sizeof(ContentData_s) == 308);

// The console's display mode (XVIDEO_MODE), what GetVideoMode fills.
struct VideoMode_s {
  uint32_t displayWidth;   // +0x00
  uint32_t displayHeight;  // +0x04
  int32_t isInterlaced;    // +0x08
  int32_t isWideScreen;    // +0x0C
  int32_t isHiDef;         // +0x10
  float refreshRate;       // +0x14
  uint32_t videoStandard;  // +0x18 1 NTSC M, 2 NTSC J, 3 PAL I
  uint32_t reserved[5];    // +0x1C
};

static_assert(sizeof(VideoMode_s) == 0x30);

// What a movie player is made from (XMEDIA_XMV_CREATE_PARAMETERS): the source kind (1 a file, 3 memory), the file name
// or the memory, and its size. The console's other words (its buffer counts) have no meaning for our player.
struct XmvCreateParams_s {
  uint32_t kind;
  const void* source;
  uint32_t size;
};

// A movie being played (the console's IXMediaXmvPlayer). Its insides are the platform's.
struct XmvPlayer_s;

// ---------------------------------------------------------------------------------------------------------------------
// Handles, the last error
// ---------------------------------------------------------------------------------------------------------------------

// CloseHandle(handle): any handle closed. A thread runs on when its handle closes. Nonzero on success.
int32_t HandleClose(Handle handle);

// WaitForSingleObject(handle, timeout): waits until the thread ends, the event is set (an auto reset event is reset by
// the wait it releases) or the listener holds a notification; the timeout in milliseconds, 0xFFFFFFFF for none. 0 when
// it was signalled, 258 when the time ran out, 0xFFFFFFFF for a handle that cannot be waited on.
uint32_t HandleWait(Handle handle, uint32_t timeout);

// GetLastError() and SetLastError(error): the calling thread's last error. LastError is GetLastError.
uint32_t GetLastError();
uint32_t LastError();
void SetLastError(uint32_t error);

// ---------------------------------------------------------------------------------------------------------------------
// Threads and thread local slots
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kThreadCreateSuspended = 4;
inline constexpr uint32_t kThreadStillActive = 259;
using ThreadEntry = uint32_t (*)(void* parameter);

// CreateThread(security, stackSize, entry, parameter, flags, threadId): a thread that runs entry(parameter), held until
// ResumeThread when flags has kThreadCreateSuspended; its id into *threadId when given. The stack is the host's (at
// least as big as any the game asks for). kInvalidHandle when it cannot be made.
Handle ThreadCreate(uint32_t stackSize, ThreadEntry entry, void* parameter, uint32_t flags, uint32_t* threadId);

// ResumeThread(handle): the thread's suspend count taken down by one; at zero it runs.
void ResumeThread(uint32_t handle);

// XSetThreadProcessor(handle, processor): the console's hardware thread (0 to 5) the thread runs on. Kept, but the
// host's scheduler places threads itself.
void ThreadSetProcessor(Handle thread, uint32_t processor);

// GetExitCodeThread(handle): the thread's exit code, kThreadStillActive while it runs.
uint32_t ThreadGetExitCode(Handle thread);

// GetCurrentThreadId(): the calling thread's id, never 0 or -1. CurrentThreadHandle is DuplicateHandle of the current
// thread's pseudo handle: a new handle to the calling thread that other threads can use.
uint32_t CurrentThreadId();
Handle CurrentThreadHandle();

// KeTlsAlloc(), KeTlsSetValue(index, value) and KeTlsGetValue(index): a thread local slot made (0xFFFFFFFF once the 64
// slots are taken), and the calling thread's value in it (0 until set).
uint32_t TlsAlloc();
void TlsSetValue(uint32_t index, uint32_t value);
uint32_t TlsGetValue(uint32_t index);

// ---------------------------------------------------------------------------------------------------------------------
// Events and sleeping
// ---------------------------------------------------------------------------------------------------------------------

// CreateEventA(security, manualReset, initialState, name): an event, kInvalidHandle on failure. The name is not shared
// between processes. EventSet sets it (nonzero on success): a manual reset event stays set until reset and releases
// every waiter, an auto reset event releases one waiter and resets itself. EventReset clears it.
Handle EventCreate(int32_t manualReset, int32_t initialState, const char* name);
int32_t EventSet(Handle event);
int32_t EventReset(Handle event);

// CreateEventA(0, 0, 0, 0) as the camera reads keep it, in a pointer field: an auto reset event, not set, its handle
// number as the pointer.
void* EventCreate();

// SleepEx(milliseconds, alertable): the calling thread sleeps; when alertable, the completions queued for it run first
// and end the sleep (then 192, WAIT_IO_COMPLETION, else 0).
uint32_t SleepEx(uint32_t milliseconds, int32_t alertable);

// Sleep(milliseconds); 0 gives the rest of the time slice away.
void SleepMilliseconds(uint32_t milliseconds);

// ---------------------------------------------------------------------------------------------------------------------
// Clocks
// ---------------------------------------------------------------------------------------------------------------------

// QueryPerformanceCounter() (sub_82AFD198) and QueryPerformanceFrequency(): the console's time base, 50 MHz, counted
// from before the program started.
uint64_t QueryPerformanceCounter();
int64_t PerformanceFrequency();

// Start up's counter (the guest's 0x83DBCC80), which PerformanceCounterStart sets once at the top of main and
// StartupPerformanceCounter and platformGetBootCounter answer (0 before it is set). PerformanceCounterSinceStart is
// the counter less it.
void PerformanceCounterStart();
uint64_t StartupPerformanceCounter();
uint64_t platformGetBootCounter();
int64_t PerformanceCounterSinceStart();

// GetTickCount(): the milliseconds since the program started.
uint32_t TickCount();

// GetSystemTime(time) (sub_82AFCDD8): the wall clock now, in UTC. SystemTimeToLocalTime: a UTC time in the host's time
// zone.
void SystemTimeGet(SystemTime_s* time);
void SystemTimeToLocalTime(const SystemTime_s* utc, SystemTime_s* local);

// SystemTimeToFileTime(time, fileTime) (sub_82AFCE58): a wall clock time as 100 nanosecond ticks since 1601. Nonzero on
// success, 0 (with 87) for a time that is not a real date.
int32_t SystemTimeToFileTime(const SystemTime_s* time, FileTime_s* fileTime);

// CompareFileTime(first, second): -1, 0 or 1 as first is earlier, the same or later.
int32_t FileTimeCompare(const FileTime_s* first, const FileTime_s* second);

// ---------------------------------------------------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------------------------------------------------

// CreateFileA(path, access, share, security, creation, flags, template): a file of path opened or made. access holds
// 0x80000000 to read and 0x40000000 to write; creation 1 new, 2 always made, 3 existing, 4 opened or made, 5 truncated
// (2 and 4 leave 183 for GetLastError when the file was there); flags 0x40000000 asks for asynchronous IO. A folder
// never opens (5), and nothing outside the save root is made or written (5). kInvalidHandle on failure.
Handle FileCreate(const char* path, uint32_t access, uint32_t share, uint32_t creation, uint32_t flags);

// ReadFile and WriteFile: at the file pointer when overlapped is null, else at overlapped's offset, the overlapped
// state filled and its event set. The bytes moved into *read or *written when given. Nonzero on success; a read that
// starts at or past the end fails with 38.
int32_t FileRead(Handle file, void* buffer, uint32_t size, uint32_t* read, Overlapped_s* overlapped);
int32_t FileWrite(Handle file, const void* buffer, uint32_t size, uint32_t* written, Overlapped_s* overlapped);

// ReadFileEx(file, buffer, size, overlapped, completion): a read at the overlapped block's offset (an Overlapped_s
// shaped block), completion(error, bytes, overlapped) queued for the calling thread's next alertable sleep. Nonzero
// when it started.
using FileReadCompletion = void (*)(uint32_t error, uint32_t bytes, void* overlapped);
int32_t FileReadEx(Handle file, void* buffer, uint32_t size, void* overlapped, FileReadCompletion completion);

// GetOverlappedResult(file, overlapped, transferred, wait): the bytes an IO moved into *transferred and nonzero when it
// succeeded, else 0 with its error (996 while it runs and wait is 0).
int32_t FileGetOverlappedResult(Handle file, Overlapped_s* overlapped, uint32_t* transferred, int32_t wait);

// SetFilePointerEx(file, distance, newPointer, method) and GetFileSizeEx(file, size): the 64 bit forms. Nonzero on
// success.
int32_t FileSetPointer64(Handle file, uint64_t distance, uint64_t* newPointer, uint32_t method);
int32_t FileGetSize64(Handle file, uint64_t* size);

// SetFilePointer(file, distance, distanceHigh, method): the file pointer moved (method 0 from the start, 1 from where
// it is, 2 from the end), distanceHigh the high word of a 64 bit distance when given (and the new pointer's high word
// after). The new pointer's low word, or 0xFFFFFFFF with the error (0 when that is the real low word).
uint32_t FileSetPointer(Handle file, int32_t distance, int32_t* distanceHigh, uint32_t method);

// GetFileSize(file, high): the file's size, its low word (its high word into *high when given); 0xFFFFFFFF on failure.
uint32_t FileGetSize(Handle file, uint32_t* high);

// SetEndOfFile(file): the file cut or grown to its pointer. Nonzero on success.
int32_t FileSetEnd(Handle file);

// Native only: a save written whole or not at all (platform_save_file.h). From FileReplaceBegin on, what is written to the
// file goes to a new one beside it; the first read still gives what the old one holds. FileReplaceComplete says that all
// `bytes` of it are written, and the new file takes the place of the old one once the handle is closed. Closed without
// that, the old one stays. Zero when no new file can be made (5), or when bytes are missing (112).
int32_t FileReplaceBegin(Handle file);
int32_t FileReplaceComplete(Handle file, uint64_t bytes);

// GetFileTime(file, creation, lastAccess, lastWrite): the file's times, each when asked for. Nonzero on success.
int32_t FileGetTimes(Handle file, FileTime_s* creation, FileTime_s* lastAccess, FileTime_s* lastWrite);

// GetFileAttributesA(path): 0x10 for a folder, 0x80 for a file, 0xFFFFFFFF (with 2 or 3) when it is not there.
// PathGetAttributes is the same call under the fs module's name.
uint32_t GetFileAttributes(const char* path);
uint32_t PathGetAttributes(const char* path);

// CreateDirectoryA(path): a folder made (its parent must be there). Nonzero on success; 183 when it already is.
int32_t DirectoryCreate(const char* path);

// GetVolumeInformationA's file system name of the volume at root ("NTFS" for every volume here: no volume is the disc).
// Nonzero on success.
int32_t VolumeGetFileSystemName(const char* root, char* name, uint32_t nameSize);

// A file call's failure the game reports (its fsErrorReportEx, rex_fsErrorTrapEx_82212240), logged.
void LogFileError(const char* function, const char* path, int32_t error);
// Native only: a save that cannot be read, logged with where the save before it is kept.
void LogPreviousSave(const char* path);

// The installed content's root as the text the game's asset paths start with, ending in a separator: "GAME:\beta\",
// as the guest's data root at 0x82BF1E20 held it.
const char* ContentRootText();

// ---------------------------------------------------------------------------------------------------------------------
// Save content (the console's XContent): a folder per content under the save root (platform_files.h)
// ---------------------------------------------------------------------------------------------------------------------

// Each answers 0 or an error at once and fills async (when given) with the same result, so a later AsyncGetResult
// gives it again.
//
// SaveContentCreate (XContentCreateEx): the content's folder made or opened as flags' low four bits ask (1 new, 2 always
// made, emptied when there, 3 existing, 4 opened or made, 5 existing and emptied; the transfer flags above are ignored),
// its header written when made, and mounted under rootName for paths. *disposition 1 made or 2 opened; 1317 for a user
// with no profile. Emptying leaves the save itself: it goes when the new one is written whole.
uint32_t SaveContentCreate(uint32_t userIndex, const char* rootName, const ContentData_s* content, uint32_t flags, uint32_t* disposition, uint32_t* licenseMask, uint32_t cacheSize, uint64_t contentSize, AsyncResult_s* async);
// XContentClose and XContentFlush of the content mounted under rootName (2 when nothing is). A flush has nothing to do:
// a save goes to the disk before it takes the place of the old one (platform_save_file.h).
uint32_t SaveContentClose(const char* rootName, AsyncResult_s* async);
uint32_t SaveContentFlush(const char* rootName, AsyncResult_s* async);
// XContentSetThumbnail: the image (a png) written as the content's __thumbnail.png.
uint32_t SaveContentSetThumbnail(uint32_t userIndex, const ContentData_s* content, const void* image, uint32_t imageSize, AsyncResult_s* async);
// XContentDelete (j_XamContentDelete): the content's folder and header removed.
uint32_t SaveContentDelete(uint32_t userIndex, const ContentData_s* content, AsyncResult_s* async);

// The one save device's id.
inline constexpr uint32_t kSaveDeviceId = 1;

// XContentGetDeviceState: whether the save device is there. There is one device, the save root, always there: 0.
uint32_t SaveDeviceGetState(uint32_t deviceId, AsyncResult_s* async);

// XContentCreateEnumerator: an enumerator of the user's content of a type, its buffer size for maxItems
// ContentData_s into *bufferSize and its handle into *enumerator. 0, or 1317 for a user with no profile.
uint32_t SaveContentEnumeratorCreate(uint32_t userIndex, uint32_t deviceId, uint32_t contentType, uint32_t flags, uint32_t maxItems, uint32_t* bufferSize, Handle* enumerator);

// XEnumerate: the next ContentData_s items into buffer, their count into *itemCount (or async's internalHigh). Once
// there are none: 18 without async, 1627 with it (the extended error 0x80070012).
uint32_t SaveContentEnumerate(Handle enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async);

// XContentGetDeviceName(device, text, size) (sub_82AFCDD0): the device's name ("Hard Drive") into text, at most size
// characters with the terminator. 0, or 122 when it does not fit.
uint32_t ContentGetDeviceName(uint32_t device, char16_t* text, uint32_t size);

// XContentInstall(userIndex, deviceId, path, async) (sub_82AFCD90): a theme or picture pack the game unlocks installed
// to the dashboard. On the console `path` named the content package; natively the game hands the content's name (the
// completed records theme's display name, from its installed vincedata record). There is no dashboard to install to:
// answered 0 and the name logged.
uint32_t ContentInstall(uint32_t userIndex, uint32_t deviceId, const char* name, AsyncResult_s* async);

// XContentGetCreator(user, content, isCreator, xuid, overlapped) (sub_82AFCDB0): whether the user made the content
// (always: every save here is the local profile's) and the maker's profile id.
uint32_t ContentGetCreator(uint32_t user, const ContentData_s* content, uint32_t* isCreator, uint64_t* xuid, XOverlapped_s* overlapped);

// XGetOverlappedResult(overlapped, result, wait) (sub_82AFC8F0) for each of the three shapes: 996 while it runs and
// wait is 0, else its result, with what it produced into *result when given.
uint32_t AsyncGetResult(AsyncResult_s* async, uint32_t* result, int32_t wait);
uint32_t GetOverlappedResult(XOverlapped_s* overlapped, uint32_t* result, uint32_t wait);
uint32_t OverlappedGetResult(overlapped_s* overlapped, uint32_t* result, uint32_t wait);

// XGetOverlappedExtendedError(overlapped) (sub_82B04A20): the HRESULT of how it ended (0 when it succeeded, 996 as an
// HRESULT while it runs). Null asks for the calling thread's last call made without one.
uint32_t AsyncGetExtendedError(AsyncResult_s* async);
uint32_t OverlappedGetExtendedError(overlapped_s* overlapped);

// XCancelOverlapped(async): a running call stopped. Nothing here is ever still running: 0.
uint32_t AsyncCancel(AsyncResult_s* async);

// ---------------------------------------------------------------------------------------------------------------------
// Notifications
// ---------------------------------------------------------------------------------------------------------------------

// XNotifyCreateListener(areas) (rex_XamNotifyCreateListener_82B06B70): a listener for the system's notifications of the
// areas (1 system, 2 live, 4 friends, 8 custom, 0x20 xmp; a notification's area is its id's top seven bits). The first
// system listener is told at once that the local player is signed in (XN_SYS_SIGNINCHANGED, 0x0000000A, with the signed
// in players' bits), as a console tells a title that has just started. 0 on failure.
Handle NotifyCreateListener(uint64_t areas);

// XNotifyGetNext(listener, filter, id, param): the listener's oldest notification (the oldest with id filter when
// filter is not 0) taken, its id and parameter given. Nonzero when there was one.
uint32_t NotifyGetNext(uint32_t listener, uint32_t filter, uint32_t* id, uint32_t* param);

// A notification sent to every listener of its area (for the platform's own changes: a player signing in, a device
// going away).
void NotifyPost(uint32_t id, uint32_t param);

// ---------------------------------------------------------------------------------------------------------------------
// The system: language and region, launch data, memory, crashes, the display
// ---------------------------------------------------------------------------------------------------------------------

// XGetLanguage(), XGetLocale() (sub_82AFCF40) and XGetGameRegion(): English (1), the United States (36), and every
// region (0xFFFF).
uint32_t GetLanguage();
uint32_t GetLocale();
uint32_t GetGameRegion();

// XamLoaderGetLaunchDataSize(size) and XamLoaderGetLaunchData(data, size): the data the title that launched the game
// left for it; 1168 when there is none (there never is at start). XamLoaderSetLaunchData(data, size): the data handed
// to the next title.
int32_t LoaderGetLaunchDataSize(uint32_t* size);
int32_t LoaderGetLaunchData(void* data, uint32_t size);
void LoaderSetLaunchData(const void* data, uint32_t size);

// XLaunchNewImage(image, flags): the next title started (an empty image is the dashboard). There is no other title
// here: the program ends, as the game ends on the console when it launches another, and the call never comes back.
void LaunchNewImage(const char* image, uint32_t flags);

// XShowDirtyDiscErrorUI(userIndex): the console's "disc unreadable" screen, which the game shows from a thread of its
// own (appMainGuideRunDirtyDisk) and goes on running behind. Here a file of the installed content could not be read:
// logged as an error, and the game goes on.
void ShowDirtyDiscError(uint32_t userIndex);

// XPhysicalSize(block) and XPhysicalFree(block) (sub_82B04350, sub_82B04368): a physical block's size and the block
// given back. A physical block is a block of the native allocator (core/native_alloc.h).
uint32_t PhysicalAllocationSize(const void* block);
void PhysicalFree(void* block);

// SetUnhandledExceptionFilter(filter): the filter a crash calls; the one it replaces. Kept only: a crash goes to the
// debugger and the platform's crash reports (platform_crash.h), not to the game's filter.
using ExceptionFilter = int32_t (*)(void* exceptionPointers);
ExceptionFilter SetUnhandledExceptionFilter(ExceptionFilter filter);

// XGetVideoMode(mode): the console's display mode: 1280 by 720, progressive, widescreen, high definition, 60 Hz, NTSC
// M.
void GetVideoMode(VideoMode_s* mode);

// ---------------------------------------------------------------------------------------------------------------------
// The movie player
// ---------------------------------------------------------------------------------------------------------------------

// XMediaCreateXmvPlayer(device, params, player) and IXMediaXmvPlayer's calls (GetStatus is sub_82968390), playing the
// installed mp4 (platform_win32_movie.cpp, on platform_movie.h's decoder). A file source is the game's path of the movie,
// a memory source the bytes of one. Its status is 1 (not started) until the first RenderNextFrame, which makes it 3
// (playing) and tells the status callback (kind 2); each RenderNextFrame shows the picture due, draws it through the
// MovieScreen into the player's rectangle and tells the frame callback (kind 1) once a movie frame that came due, and
// answers S_OK. The call that finds the last picture shown and the sound played out makes it 7 (stopped), tells the
// status callback once more and answers S_FALSE (1, nothing more to show). A status callback told of the end may release
// the player. Stop makes it 7 at once, the callback told by the next RenderNextFrame. A movie that cannot be opened goes
// through the same states with no pictures. Create answers 0 (below 0 when it cannot be made), Stop S_OK.
int32_t XmvPlayerCreate(const XmvCreateParams_s* params, XmvPlayer_s** player);
void XmvPlayerSetRectangle(XmvPlayer_s* player, const int32_t* rectangle);
void XmvPlayerSetCallback(XmvPlayer_s* player, uint32_t kind, void (*callback)(void* context), void* context);
uint32_t XmvPlayerRenderNextFrame(XmvPlayer_s* player);
uint32_t XmvPlayerStop(XmvPlayer_s* player, uint32_t flags);
void XmvPlayerRelease(XmvPlayer_s* player);
void XmvPlayerSetVolume(XmvPlayer_s* player, float volume);
int32_t XmvPlayerGetStatus(XmvPlayer_s* player, int32_t* status);

}  // namespace detip::native::platform
