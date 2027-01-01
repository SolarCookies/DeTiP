// DeTiP native: a self test of the saves that are written whole or not at all (platform/platform_save_file.h,
// docs/detip_native.md, Saves on the disk), through the file and content calls the game makes: a save replaced, every way
// a save can fail, a program that ends at each step of the exchange (this program, started again), and what the list of
// saves shows.
//
// It prints every failed check and exits 1 when any failed. Its files are in a folder of its own.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include "platform/platform_files.h"
#include "platform/platform_online.h"
#include "platform/platform_save_file.h"
#include "platform/platform_win32.h"

namespace {

namespace platform = detip::native::platform;

using Bytes = std::vector<uint8_t>;

constexpr uint32_t kReadWrite = 0xD0000000;
constexpr uint32_t kOpenAlways = 4;
constexpr uint32_t kCreateAlways = 2;
constexpr uint32_t kOverlapped = 0x40000000;
constexpr uint32_t kSize = 300'000;
constexpr uint32_t kChunk = 70'000;
constexpr int kDied = 9;

// Windows neither replaces nor renames a file another program has open. The other systems do: that program keeps the old one.
#if defined(_WIN32)
constexpr bool kOpenFilesStay = true;
#else
constexpr bool kOpenFilesStay = false;
#endif

int failures = 0;

void Check(bool ok, std::string_view what) {
  if (!ok) {
    std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
    ++failures;
  }
}

// A save's bytes, told apart by `letter`.
Bytes Save(char letter, uint32_t size = kSize) {
  Bytes bytes(size);
  for (uint32_t i = 0; i < size; ++i) {
    bytes[i] = static_cast<uint8_t>(letter + i % 7);
  }
  return bytes;
}

Bytes Read(const std::filesystem::path& path) {
  Bytes bytes;
  platform::ReadWholeFile(path, bytes);
  return bytes;
}

std::filesystem::path Writing(std::filesystem::path path) {
  path += platform::kWritingSuffix;
  return path;
}

platform::ContentData_s Content(std::string_view name) {
  platform::ContentData_s content = {};
  content.deviceId = platform::kSaveDeviceId;
  content.contentType = platform::kContentTypeSaveGame;
  name.copy(content.fileName, sizeof(content.fileName) - 1);
  return content;
}

// One garden's save content, mounted as the game mounts it.
class Garden {
 public:
  explicit Garden(std::string_view name, uint32_t creation = kOpenAlways) : content_(Content(name)) {
    Check(platform::SaveContentCreate(0, "Garden", &content_, creation, nullptr, nullptr, 0, 0, nullptr) == 0, "the content opens");
  }
  ~Garden() { platform::SaveContentClose("Garden", nullptr); }

  std::filesystem::path File() const { return platform::ContentFolder(platform::online::GetOfflineXuid(0), platform::kContentTypeSaveGame, content_.fileName) / "save.txt"; }

 private:
  platform::ContentData_s content_;
};

platform::Handle Open(uint32_t size) {
  const platform::Handle file = platform::FileCreate("Garden:\\save.txt", kReadWrite, 0, kOpenAlways, kOverlapped);
  if (file != platform::kInvalidHandle && size != 0) {
    if (platform::FileReplaceBegin(file) == 0) {
      platform::HandleClose(file);
      return platform::kInvalidHandle;
    }
    platform::FileSetPointer(file, static_cast<int32_t>(size), nullptr, 0);
    platform::FileSetEnd(file);
  }
  return file;
}

bool WriteAt(platform::Handle file, const Bytes& bytes, uint32_t from, uint32_t to) {
  for (uint32_t at = from; at < to; at += kChunk) {
    platform::Overlapped_s overlapped = {};
    overlapped.offset = at;
    if (platform::FileWrite(file, bytes.data() + at, std::min(kChunk, to - at), nullptr, &overlapped) == 0) {
      return false;
    }
  }
  return true;
}

// The whole of a save written and closed, as the game does it.
void WriteSave(const Bytes& bytes) {
  const auto size = static_cast<uint32_t>(bytes.size());
  const platform::Handle file = Open(size);
  Check(file != platform::kInvalidHandle, "the save opens for writing");
  Check(WriteAt(file, bytes, 0, size) && platform::FileReplaceComplete(file, size) != 0, "the save is written whole");
  platform::HandleClose(file);
}

std::vector<std::string> Listed() {
  std::vector<std::string> names;
  uint32_t bufferSize = 0;
  platform::Handle enumerator = platform::kInvalidHandle;
  Check(platform::SaveContentEnumeratorCreate(0, platform::kSaveDeviceId, platform::kContentTypeSaveGame, 0, 32, &bufferSize, &enumerator) == 0, "the saves are listed");
  std::vector<platform::ContentData_s> items(32);
  uint32_t count = 0;
  platform::SaveContentEnumerate(enumerator, items.data(), bufferSize, &count, nullptr);
  platform::HandleClose(enumerator);
  for (uint32_t i = 0; i < count; ++i) {
    names.emplace_back(items[i].fileName);
  }
  return names;
}

bool IsListed(std::string_view name) {
  return std::ranges::contains(Listed(), name);
}

void ChecksOfAGoodSave() {
  const Garden garden("good");
  const std::filesystem::path save = garden.File();
  Check(!IsListed("good"), "a garden without a save is not listed");
  WriteSave(Save('a'));
  Check(IsListed("good"), "a garden just saved is listed");
  Check(Read(save) == Save('a') && !platform::Exists(platform::SavePreviousPath(save)), "a first save is there and has none before it");

  WriteSave(Save('b'));
  {
    // Opened again at once: it is the new one.
    const platform::Handle file = Open(kSize + 2000);
    Bytes header(1000);
    platform::Overlapped_s overlapped = {};
    Check(platform::FileRead(file, header.data(), 1000, nullptr, &overlapped) != 0 && header == Save('b', 1000), "the header read before the first write is the old save's");
    overlapped = {};
    overlapped.offset = kSize + 500;
    Check(platform::FileRead(file, header.data(), 1000, nullptr, &overlapped) != 0 && header == Bytes(1000), "past the old save's end are zeroes");
    platform::HandleClose(file);
  }
  Check(Read(save) == Save('b') && Read(platform::SavePreviousPath(save)) == Save('a'), "the save before is kept");
  Check(!platform::Exists(Writing(save)), "nothing unfinished is left");

  // The game leaves the end of its file alone.
  const platform::Handle file = Open(kSize);
  Check(WriteAt(file, Save('c'), 0, kSize - 512) && platform::FileReplaceComplete(file, kSize - 512) != 0, "a save shorter than its file is whole");
  platform::HandleClose(file);
  platform::SaveFilesWait(save);
  Bytes expected = Save('b');
  std::ranges::copy(Save('c', kSize - 512), expected.begin());
  Check(Read(save) == expected && Read(platform::SavePreviousPath(save)) == Save('b'), "what the game does not write stays, and the kept save is the last one");
}

void ChecksOfFailedSaves() {
  const Garden garden("failed");
  const std::filesystem::path save = garden.File();
  WriteSave(Save('a'));
  const auto stays = [&save](std::string_view what) {
    platform::SaveFilesWaitAll();
    Check(Read(save) == Save('a') && !platform::Exists(Writing(save)), what);
  };

  platform::Handle file = Open(kSize);
  Check(WriteAt(file, Save('b'), 0, kSize / 2), "half a save is written");
  platform::HandleClose(file);
  stays("a save closed halfway leaves the old one");

  file = Open(kSize);
  Check(WriteAt(file, Save('b'), 0, kSize / 2) && platform::FileReplaceComplete(file, kSize) == 0, "half a save is not whole");
  platform::HandleClose(file);
  stays("half a save said to be whole leaves the old one");

  file = Open(kSize);
  WriteAt(file, Save('b'), 0, kSize / 3);
  WriteAt(file, Save('b'), kSize / 2, kSize);
  Check(platform::FileReplaceComplete(file, kSize) == 0, "a save with a hole is not whole");
  platform::HandleClose(file);
  stays("a save with a hole leaves the old one");

  file = Open(kSize);
  WriteAt(file, Save('b'), 0, kSize);
  platform::HandleClose(file);
  stays("a save nobody said to be whole leaves the old one");

  {
    const std::unique_ptr<platform::SaveReplacement> full = platform::SaveReplacement::Begin(save, platform::File::Open(save, platform::FileMode::kReadWrite));
    full->Wrote(0, 1000, 1000);
    full->Wrote(1000, 1000, 400);
    full->Wrote(1000, 1000, 1000);
    Check(!full->Complete(2000), "a save with a write that failed is not whole");
  }
  stays("a full disk leaves the old one");

  std::filesystem::create_directory(Writing(save));
  Check(Open(kSize) == platform::kInvalidHandle, "a save that cannot be made beside the old one does not open");
  std::filesystem::remove(Writing(save));
  stays("a folder that takes no new file leaves the old one");

  constexpr std::filesystem::perms kWrite = std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write;
  std::filesystem::permissions(save, kWrite, std::filesystem::perm_options::remove);
  if (platform::File::Open(save, platform::FileMode::kReadWrite)) {
    std::printf("the user may write every file (root): a save that may not be written is not checked\n");
  } else {
    Check(Open(kSize) == platform::kInvalidHandle && platform::GetLastError() == 5, "a save that may not be written does not open");
  }
  std::filesystem::permissions(save, kWrite, std::filesystem::perm_options::add);
  stays("a save that may not be written stays");

  // Another program has the save open for a moment (a virus scanner), and for good.
  platform::File held = platform::File::Open(save, platform::FileMode::kRead);
  file = Open(kSize);
  const bool shared = file != platform::kInvalidHandle;
  if (shared) {
    WriteAt(file, Save('b'), 0, kSize);
    platform::FileReplaceComplete(file, kSize);
    platform::HandleClose(file);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
  }
  held.Close();
  platform::SaveFilesWaitAll();
  Check(Read(save) == Save(shared ? 'b' : 'a'), "a save read by another program for a moment is replaced once it is free");
}

void ChecksOfTheExchange(const std::filesystem::path& folder) {
  const std::filesystem::path save = folder / "exchange" / "save.txt";
  const std::filesystem::path previous = platform::SavePreviousPath(save);
  const auto start = [&] {
    platform::WriteWholeFile(previous, Save('a'));
    platform::WriteWholeFile(save, Save('b'));
    platform::WriteWholeFile(Writing(save), Save('c'));
  };

  start();
  Check(platform::SaveExchange(save, Writing(save)) && Read(save) == Save('c') && Read(previous) == Save('b'), "a save is exchanged and the old one kept");

  start();
  std::filesystem::remove(previous);
  std::filesystem::create_directories(previous / "in the way");
  Check(platform::SaveExchange(save, Writing(save)) && Read(save) == Save('c'), "a save is exchanged although the old one cannot be kept");
  std::filesystem::remove_all(previous);

  start();
  std::filesystem::remove(Writing(save));
  Check(!platform::SaveExchange(save, Writing(save)) && Read(save) == Save('b'), "without the new file the old one stays");

  if (!kOpenFilesStay) return;
  start();
  {
    const platform::File held = platform::File::Open(save, platform::FileMode::kReadWrite);
    Check(!platform::SaveExchange(save, Writing(save)), "a save another program never lets go of is not exchanged");
  }
  Check(Read(save) == Save('b') && Read(Writing(save)) == Save('c'), "and both files are as they were");
}

// What this program returns, started again to end at a step.
int RunToDie(const std::filesystem::path& program, int step, const std::filesystem::path& save) {
  const std::string command = std::format("\"{}\" --die {} \"{}\"", program.string(), step, save.string());
#if defined(_WIN32)
  return std::system(std::format("\"{}\"", command).c_str());  // cmd takes the outer quotes off
#else
  return WEXITSTATUS(std::system(command.c_str()));
#endif
}

// This program, started again to end at a step of the exchange of the files in a folder.
void DieAt(int step, const std::filesystem::path& save) {
  platform::SaveExchange(save, Writing(save), [step](platform::SaveExchangeStep reached) {
    if (static_cast<int>(reached) == step) {
      std::_Exit(kDied);
    }
  });
}

void ChecksOfAProgramThatDies(const std::filesystem::path& program) {
  const Garden garden("died");
  const std::filesystem::path save = garden.File();
  const std::filesystem::path previous = platform::SavePreviousPath(save);
  for (int step = 0; step <= static_cast<int>(platform::SaveExchangeStep::kExchanged); ++step) {
    platform::WriteWholeFile(previous, Save('a'));
    platform::WriteWholeFile(save, Save('b'));
    platform::WriteWholeFile(Writing(save), Save('c'));
    Check(RunToDie(program, step, save) == kDied, std::format("the program ends at step {}", step));
    const bool exchanged = step == static_cast<int>(platform::SaveExchangeStep::kExchanged);
    Check(Read(save) == Save(exchanged ? 'c' : 'b'), std::format("a program that ends at step {} leaves a whole save", step));
    const Bytes kept = Read(previous);
    Check(kept == Save('a') || kept == Save('b'), std::format("a program that ends at step {} leaves a whole save before it", step));

    platform::SaveFilesRemoveUnfinished();
    platform::SaveFilesWaitAll();
    Check(!platform::Exists(Writing(save)) && !platform::Exists(Writing(previous)), std::format("the next start removes what step {} left", step));
    WriteSave(Save('d'));
    platform::SaveFilesWaitAll();
    Check(Read(save) == Save('d') && Read(previous) == Save(exchanged ? 'c' : 'b'), std::format("the next save after step {} is as any other", step));
  }
}

void ChecksOfTheContents() {
  std::filesystem::path save;
  {
    const Garden garden("again");
    save = garden.File();
    WriteSave(Save('a'));
    WriteSave(Save('b'));
    platform::WriteWholeFile(save.parent_path() / "__thumbnail.png", Save('t', 100));
  }
  const Garden garden("again", kCreateAlways);
  Check(!platform::Exists(save.parent_path() / "__thumbnail.png") && Read(save) == Save('b') && Read(platform::SavePreviousPath(save)) == Save('a'), "a content made again keeps its saves until the new one is written");
  Check(IsListed("again"), "and it is listed");
  WriteSave(Save('c'));
  platform::ContentData_s content = Content("again");
  Check(platform::SaveContentDelete(0, &content, nullptr) == 0 && !platform::Exists(save.parent_path()), "a deleted content is gone, with a save on its way");
}

// The last checks: the worker is over after them.
void ChecksOfTheEnd() {
  const Garden garden("end");
  const std::filesystem::path save = garden.File();
  WriteSave(Save('a'));
  platform::Handle file = Open(kSize);
  WriteAt(file, Save('b'), 0, kSize);
  platform::FileReplaceComplete(file, kSize);
  platform::SaveFilesShutdown();
  Check(Read(save) == Save('b'), "a whole save not closed yet is in place at the program's end");
  platform::HandleClose(file);
  WriteSave(Save('c'));
  Check(Read(save) == Save('c') && Read(platform::SavePreviousPath(save)) == Save('b'), "a save after the end is in place at once");
}

// The player's saves are in Documents\detip when no other folder is asked for. Nothing is written there.
void ChecksOfTheFolder(const std::filesystem::path& content) {
  platform::FilesSetRoots({.contentRoot = content});
  const std::filesystem::path documents = platform::DocumentsFolder();
  Check(platform::SaveRoot() == (documents.empty() ? platform::PlayerFolder() : documents) / "detip", "saves go to detip under Documents");
}

}  // namespace

int main(int count, char** arguments) {
  if (count == 4 && std::string_view(arguments[1]) == "--die") {
    DieAt(std::atoi(arguments[2]), arguments[3]);
    return 0;
  }
  const std::filesystem::path folder = std::filesystem::temp_directory_path() / std::format("detip_save_file_check_{}", std::chrono::steady_clock::now().time_since_epoch().count());
  std::filesystem::create_directories(folder);
  ChecksOfTheFolder(folder);
  platform::FilesSetRoots({.contentRoot = folder, .saveRoot = folder / "saves"});
  ChecksOfAGoodSave();
  ChecksOfFailedSaves();
  ChecksOfTheExchange(folder);
  ChecksOfAProgramThatDies(std::filesystem::absolute(arguments[0]));
  ChecksOfTheContents();
  ChecksOfTheEnd();
  std::error_code error;
  std::filesystem::remove_all(folder, error);
  if (failures != 0) {
    std::printf("save_file_check: %d failed\n", failures);
    return 1;
  }
  std::printf("save_file_check: all passed\n");
  return 0;
}
