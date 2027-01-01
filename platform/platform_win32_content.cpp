// platform_win32: save content (the console's XContent) as folders of the save root, and the async states the game
// polls (XGetOverlappedResult and its kin).
//
// A content is the folder platform_files.h's ContentFolder names for the profile, its type and its file name, with a
// header beside it (ContentHeaderPath) laid out as the current game writes it, so either game reads the other's saves:
//
//   +0x000  XCONTENT_DATA, big endian: device id, content type, the display name (128 UTF-16 characters), the file name
//           (42 bytes), 2 bytes of padding
//   +0x134  4 bytes of padding, then the creator's profile id (+0x138, 8 bytes, left 0 as the current game does)
//   +0x140  the title id, then 4 bytes of padding: 328 bytes in all

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"
#include "platform/platform_save_file.h"
#include "platform/platform_win32_internal.h"

namespace detip::native::platform {

namespace {

using detail::HandleObject;

// The one save device: the save root.
constexpr char16_t kSaveDeviceName[] = u"Hard Drive";

// XContentCreate's creation, the low four bits of its flags (the bits above are the transfer and signing flags, such as
// XCONTENTFLAG_NOPROFILE_TRANSFER 0x10 and XCONTENTFLAG_NODEVICE_TRANSFER 0x800, which the save root has no use for);
// and its dispositions.
constexpr uint32_t kContentCreationMask = 0x0F;
constexpr uint32_t kContentCreateNew = 1;
constexpr uint32_t kContentCreateAlways = 2;
constexpr uint32_t kContentOpenExisting = 3;
constexpr uint32_t kContentOpenAlways = 4;
constexpr uint32_t kContentTruncateExisting = 5;
constexpr uint32_t kContentCreated = 1;
constexpr uint32_t kContentOpened = 2;

constexpr size_t kHeaderSize = 328;
constexpr size_t kHeaderTitleOffset = 0x140;
constexpr const char* kThumbnailName = "__thumbnail.png";

void StoreBe16(uint8_t* at, uint16_t value) {
  at[0] = static_cast<uint8_t>(value >> 8);
  at[1] = static_cast<uint8_t>(value);
}

void StoreBe32(uint8_t* at, uint32_t value) {
  StoreBe16(at, static_cast<uint16_t>(value >> 16));
  StoreBe16(at + 2, static_cast<uint16_t>(value));
}

uint16_t LoadBe16(const uint8_t* at) {
  return static_cast<uint16_t>((at[0] << 8) | at[1]);
}

// A content's file name, the name of its folder: nothing for one that is empty or could name another folder.
std::optional<std::string> ContentName(const ContentData_s& content) {
  const std::string name(content.fileName, strnlen(content.fileName, sizeof(content.fileName)));
  if (name.empty() || name == "." || name == ".." || name.find_first_of("\\/:") != std::string::npos) {
    return std::nullopt;
  }
  return name;
}

std::vector<uint8_t> MakeHeader(const ContentData_s& content) {
  std::vector<uint8_t> header(kHeaderSize, 0);
  StoreBe32(&header[0x000], content.deviceId != 0 ? content.deviceId : kSaveDeviceId);
  StoreBe32(&header[0x004], content.contentType);
  for (size_t i = 0; i < std::size(content.displayName); ++i) {
    StoreBe16(&header[0x008 + i * 2], static_cast<uint16_t>(content.displayName[i]));
  }
  std::memcpy(&header[0x108], content.fileName, sizeof(content.fileName));
  StoreBe32(&header[kHeaderTitleOffset], kTitleId);
  return header;
}

// The display name a content's header holds, or its file name when it has no header.
void ReadDisplayName(uint64_t xuid, uint32_t contentType, const std::string& name, char16_t (&displayName)[128]) {
  std::fill(std::begin(displayName), std::end(displayName), u'\0');
  std::vector<uint8_t> header;
  if (ReadWholeFile(ContentHeaderPath(xuid, contentType, name), header) && header.size() >= 0x108) {
    for (size_t i = 0; i + 1 < std::size(displayName); ++i) {
      displayName[i] = static_cast<char16_t>(LoadBe16(&header[0x008 + i * 2]));
    }
    return;
  }
  for (size_t i = 0; i < name.size() && i + 1 < std::size(displayName); ++i) {
    displayName[i] = static_cast<char16_t>(static_cast<unsigned char>(name[i]));
  }
}

// Whether a file in a content's folder holds its save: neither the thumbnail nor one that is only beside the save.
bool IsSave(const std::filesystem::directory_entry& entry) {
  std::error_code error;
  return entry.is_regular_file(error) && entry.path().filename() != kThumbnailName && !SaveIsPrevious(entry.path()) && !SaveIsUnfinished(entry.path());
}

// Whether a content's folder holds a save. One that does not is left by a program that died before the first save of a
// garden was written: there is nothing in it to load.
bool HoldsSave(const std::filesystem::path& folder) {
  std::error_code error;
  for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
    std::error_code sizeError;
    if (IsSave(*it) && it->file_size(sizeError) != 0 && !sizeError) {
      return true;
    }
  }
  return false;
}

// A content's folder emptied for a new save, the folder kept. Its save stays until the new one takes its place, and so
// does the one before it. Only ever inside the save root.
bool EmptyFolder(const std::filesystem::path& folder) {
  SaveFilesWaitAll();
  std::error_code error;
  std::vector<std::filesystem::path> children;
  for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
    if (!IsSave(*it) && !SaveIsPrevious(it->path())) {
      children.push_back(it->path());
    }
  }
  for (const std::filesystem::path& child : children) {
    std::filesystem::remove_all(child, error);
    if (error) {
      return false;
    }
  }
  return !error;
}

// A call that ended: its result kept as the thread's extended error, and the async state (when given) filled as the
// console fills it when the call ends, its event set. The result again.
uint32_t Finish(AsyncResult_s* async, uint32_t result, uint32_t produced = 0, uint32_t extendedError = 0) {
  const uint32_t extended = extendedError != 0 ? extendedError : detail::HresultFromWin32(result);
  if (async == nullptr) {
    detail::SetLastExtendedError(extended);
    return result;
  }
  if (async->completionRoutine != nullptr) {
    LogWarn("platform: an async call asked for a completion routine, which is not called");
  }
  async->internalLow = result;
  async->internalHigh = produced;
  async->extendedError = extended;
  detail::SignalEvent(async->event);
  return result;
}

// What XGetOverlappedResult answers for a state: 996 while it is pending (here only a state no call was given, which
// never ends), else its result and what it produced.
uint32_t OverlappedResult(uint32_t internalLow, uint32_t internalHigh, uint32_t* result) {
  if (internalLow == detail::kErrorIoPending) {
    return detail::kErrorIoIncomplete;
  }
  if (result != nullptr) {
    *result = internalHigh;
  }
  return internalLow;
}

uint32_t OverlappedExtendedError(uint32_t internalLow, uint32_t extendedError) {
  return internalLow == detail::kErrorIoPending ? detail::HresultFromWin32(detail::kErrorIoIncomplete) : extendedError;
}

// A content enumerator behind a handle: the items found when it was made, handed out maxItems at a time.
class EnumeratorObject final : public HandleObject {
 public:
  EnumeratorObject(std::vector<ContentData_s> items, uint32_t maxItems) : items_(std::move(items)), maxItems_(maxItems) {}

  // The next items into `buffer`, at most as many as it holds; how many.
  uint32_t Next(void* buffer, uint32_t bufferSize) {
    std::lock_guard lock(mutex_);
    const size_t fits = std::min<size_t>(maxItems_, bufferSize / sizeof(ContentData_s));
    const size_t count = std::min(fits, items_.size() - next_);
    if (count != 0) {
      std::memcpy(buffer, &items_[next_], count * sizeof(ContentData_s));
    }
    next_ += count;
    return static_cast<uint32_t>(count);
  }

 private:
  std::mutex mutex_;
  std::vector<ContentData_s> items_;
  size_t next_ = 0;
  const uint32_t maxItems_;
};

}  // namespace

uint32_t SaveContentCreate(uint32_t userIndex, const char* rootName, const ContentData_s* content, uint32_t flags, uint32_t* disposition, uint32_t* licenseMask, uint32_t cacheSize, uint64_t contentSize, AsyncResult_s* async) {
  if (content == nullptr || rootName == nullptr) {
    return Finish(async, detail::kErrorInvalidParameter);
  }
  const uint64_t xuid = online::GetOfflineXuid(userIndex);
  if (xuid == 0) {
    return Finish(async, detail::kErrorNoSuchUser);
  }
  const std::optional<std::string> name = ContentName(*content);
  if (!name) {
    return Finish(async, detail::kErrorInvalidName);
  }
  const std::filesystem::path folder = ContentFolder(xuid, content->contentType, *name);
  const bool exists = IsDirectory(folder);
  const uint32_t creation = flags & kContentCreationMask;
  uint32_t result = detail::kErrorSuccess;
  uint32_t made = kContentOpened;
  switch (creation) {
    case kContentCreateNew:
      result = exists ? detail::kErrorAlreadyExists : detail::kErrorSuccess;
      made = kContentCreated;
      break;
    case kContentCreateAlways:
      result = !exists || EmptyFolder(folder) ? detail::kErrorSuccess : detail::kErrorAccessDenied;
      made = kContentCreated;
      break;
    case kContentOpenExisting:
      result = exists ? detail::kErrorSuccess : detail::kErrorPathNotFound;
      break;
    case kContentOpenAlways:
      made = exists ? kContentOpened : kContentCreated;
      break;
    case kContentTruncateExisting:
      result = !exists ? detail::kErrorPathNotFound : (EmptyFolder(folder) ? detail::kErrorSuccess : detail::kErrorAccessDenied);
      made = kContentCreated;
      break;
    default:
      result = detail::kErrorInvalidParameter;
      break;
  }
  if (result != detail::kErrorSuccess) {
    return Finish(async, result);
  }
  if (!exists && !CreateDirectories(folder)) {
    return Finish(async, detail::kErrorAccessDenied);
  }
  const std::filesystem::path header = ContentHeaderPath(xuid, content->contentType, *name);
  if (made == kContentCreated || !Exists(header)) {
    WriteWholeFile(header, MakeHeader(*content));
  }
  detail::MountSet(rootName, folder);
  if (disposition != nullptr) {
    *disposition = made;
  }
  if (licenseMask != nullptr) {
    *licenseMask = 0;
  }
  return Finish(async, detail::kErrorSuccess, made);
}

uint32_t SaveContentClose(const char* rootName, AsyncResult_s* async) {
  if (rootName == nullptr) {
    return Finish(async, detail::kErrorInvalidParameter);
  }
  return Finish(async, detail::MountRemove(rootName) ? detail::kErrorSuccess : detail::kErrorFileNotFound);
}

uint32_t SaveContentFlush(const char* rootName, AsyncResult_s* async) {
  return Finish(async, detail::kErrorSuccess);
}

uint32_t SaveContentSetThumbnail(uint32_t userIndex, const ContentData_s* content, const void* image, uint32_t imageSize, AsyncResult_s* async) {
  if (content == nullptr || (image == nullptr && imageSize != 0)) {
    return Finish(async, detail::kErrorInvalidParameter);
  }
  const uint64_t xuid = online::GetOfflineXuid(userIndex);
  if (xuid == 0) {
    return Finish(async, detail::kErrorNoSuchUser);
  }
  const std::optional<std::string> name = ContentName(*content);
  if (!name) {
    return Finish(async, detail::kErrorInvalidName);
  }
  const std::filesystem::path folder = ContentFolder(xuid, content->contentType, *name);
  if (!IsDirectory(folder)) {
    return Finish(async, detail::kErrorPathNotFound);
  }
  const std::span<const uint8_t> bytes(static_cast<const uint8_t*>(image), imageSize);
  return Finish(async, WriteWholeFile(folder / kThumbnailName, bytes) ? detail::kErrorSuccess : detail::kErrorAccessDenied);
}

uint32_t SaveContentDelete(uint32_t userIndex, const ContentData_s* content, AsyncResult_s* async) {
  if (content == nullptr) {
    return Finish(async, detail::kErrorInvalidParameter);
  }
  const uint64_t xuid = online::GetOfflineXuid(userIndex);
  if (xuid == 0) {
    return Finish(async, detail::kErrorNoSuchUser);
  }
  const std::optional<std::string> name = ContentName(*content);
  if (!name) {
    return Finish(async, detail::kErrorInvalidName);
  }
  const std::filesystem::path folder = ContentFolder(xuid, content->contentType, *name);
  if (!IsDirectory(folder)) {
    return Finish(async, detail::kErrorPathNotFound);
  }
  SaveFilesWaitAll();
  std::error_code error;
  std::filesystem::remove_all(folder, error);
  std::filesystem::remove(ContentHeaderPath(xuid, content->contentType, *name), error);
  LogInfo("saves: content {} deleted", *name);
  return Finish(async, IsDirectory(folder) ? detail::kErrorAccessDenied : detail::kErrorSuccess);
}

uint32_t SaveDeviceGetState(uint32_t deviceId, AsyncResult_s* async) {
  return Finish(async, detail::kErrorSuccess);
}

uint32_t SaveContentEnumeratorCreate(uint32_t userIndex, uint32_t deviceId, uint32_t contentType, uint32_t flags, uint32_t maxItems, uint32_t* bufferSize, Handle* enumerator) {
  if (maxItems == 0 || enumerator == nullptr) {
    return Finish(nullptr, detail::kErrorInvalidParameter);
  }
  const uint64_t xuid = online::GetOfflineXuid(userIndex);
  if (xuid == 0) {
    return Finish(nullptr, detail::kErrorNoSuchUser);
  }
  SaveFilesWaitAll();  // a garden's first save may still be on its way to its name
  std::vector<ContentData_s> items;
  for (const std::string& name : EnumerateContent(xuid, contentType)) {
    if (!HoldsSave(ContentFolder(xuid, contentType, name))) {
      LogWarn("saves: content {} holds no save and is not listed", name);
      continue;
    }
    ContentData_s item = {};
    if (name.size() >= sizeof(item.fileName)) {
      continue;  // a folder no content could have made
    }
    item.deviceId = kSaveDeviceId;
    item.contentType = contentType;
    ReadDisplayName(xuid, contentType, name, item.displayName);
    std::memcpy(item.fileName, name.data(), name.size());
    items.push_back(item);
  }
  *enumerator = detail::HandleAdd(std::make_shared<EnumeratorObject>(std::move(items), maxItems));
  if (bufferSize != nullptr) {
    *bufferSize = maxItems * static_cast<uint32_t>(sizeof(ContentData_s));
  }
  return Finish(nullptr, detail::kErrorSuccess);
}

uint32_t SaveContentEnumerate(Handle enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount, AsyncResult_s* async) {
  const std::shared_ptr<EnumeratorObject> object = detail::HandleFindAs<EnumeratorObject>(enumerator);
  if (!object || buffer == nullptr) {
    return Finish(async, object ? detail::kErrorInvalidParameter : detail::kErrorInvalidHandle);
  }
  const uint32_t count = object->Next(buffer, bufferSize);
  if (itemCount != nullptr) {
    *itemCount = count;
  }
  if (count == 0) {
    // The end: the console answers a call with an async state with a failure whose extended error says so.
    if (async != nullptr) {
      return Finish(async, detail::kErrorFunctionFailed, 0, detail::HresultFromWin32(detail::kErrorNoMoreFiles));
    }
    return Finish(nullptr, detail::kErrorNoMoreFiles);
  }
  return Finish(async, detail::kErrorSuccess, count);
}

uint32_t ContentGetDeviceName(uint32_t device, char16_t* text, uint32_t size) {
  constexpr uint32_t kLength = static_cast<uint32_t>(std::size(kSaveDeviceName));  // with the terminator
  if (text == nullptr || size < kLength) {
    return detail::kErrorInsufficientBuffer;
  }
  std::copy(std::begin(kSaveDeviceName), std::end(kSaveDeviceName), text);
  return detail::kErrorSuccess;
}

uint32_t ContentInstall(uint32_t userIndex, uint32_t deviceId, const char* name, AsyncResult_s* async) {
  LogInfo("saves: {} would be installed to the dashboard; there is none, so nothing is", name != nullptr ? name : "?");
  return Finish(async, detail::kErrorSuccess);
}

uint32_t ContentGetCreator(uint32_t user, const ContentData_s* content, uint32_t* isCreator, uint64_t* xuid, XOverlapped_s* overlapped) {
  if (isCreator != nullptr) {
    *isCreator = 1;
  }
  if (xuid != nullptr) {
    *xuid = online::GetOfflineXuid(user) != 0 ? online::GetOfflineXuid(user) : online::kLocalXuid;
  }
  if (overlapped != nullptr) {
    overlapped->internalLow = detail::kErrorSuccess;
    overlapped->internalHigh = 0;
    overlapped->extendedError = 0;
    detail::SignalEvent(overlapped->event);
  }
  return detail::kErrorSuccess;
}

uint32_t AsyncGetResult(AsyncResult_s* async, uint32_t* result, int32_t wait) {
  if (async == nullptr) {
    return detail::kErrorInvalidParameter;
  }
  return OverlappedResult(async->internalLow, async->internalHigh, result);
}

uint32_t GetOverlappedResult(XOverlapped_s* overlapped, uint32_t* result, uint32_t wait) {
  if (overlapped == nullptr) {
    return detail::kErrorInvalidParameter;
  }
  return OverlappedResult(overlapped->internalLow, overlapped->internalHigh, result);
}

uint32_t OverlappedGetResult(overlapped_s* overlapped, uint32_t* result, uint32_t wait) {
  if (overlapped == nullptr) {
    return detail::kErrorInvalidParameter;
  }
  return OverlappedResult(overlapped->status, overlapped->internalHigh, result);
}

uint32_t AsyncGetExtendedError(AsyncResult_s* async) {
  if (async == nullptr) {
    return detail::LastExtendedError();
  }
  return OverlappedExtendedError(async->internalLow, async->extendedError);
}

uint32_t OverlappedGetExtendedError(overlapped_s* overlapped) {
  if (overlapped == nullptr) {
    return detail::LastExtendedError();
  }
  return OverlappedExtendedError(overlapped->status, overlapped->extendedError);
}

uint32_t AsyncCancel(AsyncResult_s* async) {
  // A state left pending (one no call here was given) ends as cancelled, so whoever polls it stops waiting.
  if (async != nullptr && async->internalLow == detail::kErrorIoPending) {
    async->internalLow = detail::kErrorCancelled;
    async->internalHigh = 0;
    async->extendedError = detail::HresultFromWin32(detail::kErrorCancelled);
    detail::SignalEvent(async->event);
  }
  return detail::kErrorSuccess;
}

}  // namespace detip::native::platform
