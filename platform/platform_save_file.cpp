#include "platform/platform_save_file.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "core/frame_stats.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"

namespace detip::native::platform {

namespace {

constexpr std::string_view kPreviousSuffix = ".previous";

// How often and how long after each other a rename is tried: a virus scanner or a backup program that has the file open
// for a moment makes it fail.
constexpr int kRenameTries = 50;
constexpr std::chrono::milliseconds kRenamePause{100};

std::filesystem::path WithSuffix(std::filesystem::path path, std::string_view suffix) {
  path += suffix;
  return path;
}

std::string Text(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

bool RenamePatiently(const std::filesystem::path& from, const std::filesystem::path& to) {
  for (int tries = 1; !RenameFile(from, to); ++tries) {
    if (tries == kRenameTries || !Exists(from)) {
      return false;
    }
    std::this_thread::sleep_for(kRenamePause);
  }
  return true;
}

// The save given a second name, so that it outlives the new one that takes its first. A drive whose file system knows
// no second names gets a copy, of the bytes alone, as a phone's shared storage may refuse a file's permissions.
bool MakePrevious(const std::filesystem::path& save, const std::filesystem::path& to) {
  RemoveFile(to);
  std::error_code error;
  std::filesystem::create_hard_link(save, to, error);
  if (!error) {
    return true;
  }
  std::vector<uint8_t> bytes;
  return ReadWholeFile(save, bytes) && WriteWholeFile(to, bytes);
}

// The bytes the save as it is has past the end of what the game wrote, up to the new file's size: the game leaves the
// last sectors of its file alone, and so they stay what they were.
bool KeepRest(const std::filesystem::path& save, File& written, int64_t end) {
  File current = File::Open(save, FileMode::kRead);
  const int64_t size = std::min(current.Size(), written.Size());
  if (size <= end) {
    return true;
  }
  std::vector<uint8_t> rest(static_cast<size_t>(size - end));
  return current.Seek(end, SeekFrom::kStart) == end && current.Read(rest.data(), rest.size()) == rest.size() && written.Seek(end, SeekFrom::kStart) == end && written.Write(rest.data(), rest.size()) == rest.size();
}

}  // namespace

std::filesystem::path SavePreviousPath(const std::filesystem::path& save) {
  return WithSuffix(save, kPreviousSuffix);
}

bool SaveIsPrevious(const std::filesystem::path& file) {
  return file.extension() == kPreviousSuffix;
}

bool SaveIsUnfinished(const std::filesystem::path& file) {
  return file.extension() == kWritingSuffix;
}

bool SaveExchange(const std::filesystem::path& save, const std::filesystem::path& written, const SaveExchangeReached& reached) {
  const auto at = [&reached](SaveExchangeStep step) {
    if (reached) {
      reached(step);
    }
  };
  at(SaveExchangeStep::kFlushed);
  // The first save of a garden takes the place of an empty file, which is no save to keep.
  if (FileSize(save) > 0) {
    const std::filesystem::path previous = SavePreviousPath(save);
    const std::filesystem::path made = WithSuffix(previous, kWritingSuffix);
    const bool isMade = MakePrevious(save, made);
    at(SaveExchangeStep::kPreviousMade);
    if (!isMade || !RenamePatiently(made, previous)) {
      LogWarn("saves: {} could not be kept as {}", Text(save), Text(previous));
      RemoveFile(made);
    }
    at(SaveExchangeStep::kPreviousNamed);
  }
  if (!RenamePatiently(written, save)) {
    return false;
  }
  at(SaveExchangeStep::kExchanged);
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The worker
// ---------------------------------------------------------------------------------------------------------------------

// The thread the completed saves are flushed and renamed on, one after the other, started by the first job.
class SaveWorker {
 public:
  static SaveWorker& Get() {
    static SaveWorker* const worker = new SaveWorker;  // never destroyed: a file may be closed by a static destructor
    return *worker;
  }

  // The saves being written, known here so that Stop can close them.
  void Add(SaveReplacement* replacement) {
    std::lock_guard lock(mutex_);
    open_.insert(replacement);
  }

  void Remove(SaveReplacement* replacement) {
    std::lock_guard lock(mutex_);
    open_.erase(replacement);
  }

  // A complete save flushed and put in its place. Every byte before `end` is the game's.
  void Exchange(const std::filesystem::path& save, const std::filesystem::path& writtenPath, File written, int64_t end) {
    Submit({.save = save, .writtenPath = writtenPath, .written = std::move(written), .end = end});
  }

  void RemoveUnfinished(const std::filesystem::path& root) {
    Submit({.save = root});
  }

  void Wait(const std::filesystem::path& save) {
    std::unique_lock lock(mutex_);
    done_.wait(lock, [&] { return std::ranges::none_of(jobs_, [&save](const Job& job) { return job.writtenPath.empty() || job.save == save; }); });
  }

  void WaitAll() {
    std::unique_lock lock(mutex_);
    done_.wait(lock, [this] { return jobs_.empty(); });
  }

  // The files the game completed and had no time to close are closed first. A later job runs on the thread that asks.
  void Stop() {
    std::vector<SaveReplacement*> open;
    {
      std::lock_guard lock(mutex_);
      open.assign(open_.begin(), open_.end());
    }
    for (SaveReplacement* const replacement : open) {
      replacement->Close();
    }
    {
      std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_one();
    thread_.Join();
  }

 private:
  // A save to exchange, or without a written file the folder whose unfinished files are removed.
  struct Job {
    std::filesystem::path save;
    std::filesystem::path writtenPath;
    File written;
    int64_t end = 0;
  };

  void Submit(Job job) {
    std::unique_lock lock(mutex_);
    if (stop_) {
      lock.unlock();
      Perform(job);
      return;
    }
    if (!thread_.Joinable()) {
      thread_ = Thread("save writer", ThreadPriority::kNormal, [this] { Run(); });
    }
    jobs_.push_back(std::move(job));
    lock.unlock();
    wake_.notify_one();
  }

  void Run() {
    std::unique_lock lock(mutex_);
    for (;;) {
      wake_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
      if (jobs_.empty()) {
        return;
      }
      // The job stays in the queue while it runs, for those who wait for it; only this thread takes jobs out, and a
      // deque's other elements stay where they are when one is added.
      Job& job = jobs_.front();
      lock.unlock();
      Perform(job);
      lock.lock();
      jobs_.pop_front();
      done_.notify_all();
    }
  }

  static void Perform(Job& job) {
    if (job.writtenPath.empty()) {
      RemoveUnfinishedNow(job.save);
      return;
    }
    const Ticks start = Now();
    const auto size = static_cast<double>(job.written.Size());
    const bool flushed = KeepRest(job.save, job.written, job.end) && job.written.Flush();
    job.written.Close();
    if (flushed && SaveExchange(job.save, job.writtenPath)) {
      LogInfo("saves: {} written, {:.1f} MB, on the disk after {:.0f} ms", Text(job.save), size / (1024.0 * 1024.0), TicksToSeconds(Now() - start) * 1000.0);
      return;
    }
    RemoveFile(job.writtenPath);
    LogError("saves: {} could not be {}; the save from before stays", Text(job.save), flushed ? "put in its place" : "brought to the disk");
  }

  // <root>/<profile>/<title>/<content type>/<content>/<file>
  static void RemoveUnfinishedNow(const std::filesystem::path& root) {
    constexpr int kFileDepth = 4;
    std::vector<std::filesystem::path> unfinished;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
      if (it.depth() == kFileDepth || (it.depth() == 0 && it->path().filename().native().size() != kProfileFolderLetters)) {
        it.disable_recursion_pending();
      }
      if (it.depth() == kFileDepth && SaveIsUnfinished(it->path())) {
        unfinished.push_back(it->path());
      }
    }
    for (const std::filesystem::path& file : unfinished) {
      LogWarn("saves: {} was never finished and is removed", Text(file));
      RemoveFile(file);
    }
  }

  // A profile's folder is its id in hex; the save root also holds folders that are no profile's, such as the replays.
  static constexpr size_t kProfileFolderLetters = 16;

  std::mutex mutex_;
  std::condition_variable wake_;
  std::condition_variable done_;
  std::deque<Job> jobs_;
  std::set<SaveReplacement*> open_;
  Thread thread_;
  bool stop_ = false;
};

void SaveFilesWait(const std::filesystem::path& save) {
  const profile::FileTimeScope time;
  SaveWorker::Get().Wait(save);
}

void SaveFilesWaitAll() {
  const profile::FileTimeScope time;
  SaveWorker::Get().WaitAll();
}

void SaveFilesRemoveUnfinished() {
  SaveWorker::Get().RemoveUnfinished(SaveRoot());
}

void SaveFilesShutdown() {
  SaveWorker::Get().Stop();
}

// ---------------------------------------------------------------------------------------------------------------------
// A save being written
// ---------------------------------------------------------------------------------------------------------------------

SaveReplacement::SaveReplacement(const std::filesystem::path& save, File current) : save_(save), writtenPath_(WithSuffix(save, kWritingSuffix)), current_(std::move(current)) {}

std::unique_ptr<SaveReplacement> SaveReplacement::Begin(const std::filesystem::path& save, File current) {
  std::unique_ptr<SaveReplacement> replacement(new SaveReplacement(save, std::move(current)));
  replacement->written_ = File::Open(replacement->writtenPath_, FileMode::kWrite);
  if (!replacement->written_) {
    return nullptr;
  }
  SaveWorker::Get().Add(replacement.get());
  return replacement;
}

SaveReplacement::~SaveReplacement() {
  Close();
}

size_t SaveReplacement::ReadCurrent(int64_t offset, void* buffer, size_t size) {
  const int64_t left = std::max<int64_t>(written_.Size() - offset, 0);
  const size_t bytes = std::min(size, static_cast<size_t>(left));
  std::memset(buffer, 0, bytes);
  if (current_.Seek(offset, SeekFrom::kStart) == offset) {
    current_.Read(buffer, bytes);
  }
  return bytes;
}

void SaveReplacement::Wrote(int64_t offset, size_t asked, size_t written) {
  failed_ |= written != asked;
  if (offset <= end_) {
    end_ = std::max(end_, offset + static_cast<int64_t>(written));
  }
}

bool SaveReplacement::Complete(uint64_t bytes) {
  complete_ = written_.IsOpen() && !failed_ && end_ >= static_cast<int64_t>(bytes);
  return complete_;
}

void SaveReplacement::Close() {
  SaveWorker::Get().Remove(this);
  current_.Close();
  if (!written_) {
    return;
  }
  if (complete_) {
    SaveWorker::Get().Exchange(save_, writtenPath_, std::move(written_), end_);
    return;
  }
  written_.Close();
  RemoveFile(writtenPath_);
  LogWarn("saves: {} was not written to its end; the save from before stays", Text(save_));
}

}  // namespace detip::native::platform
