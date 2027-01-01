#pragma once

// The game's own files as the windows have them (docs/native_fabric_ui.md, Game files): the program's Library
// (program.h), read once on a thread of its own the first time it's asked for, and looked up by name and by folder. What
// uses a file isn't written down anywhere, so it is found by reading every file that has text, once, when first asked.

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "fabric/ui/program.h"

namespace detip::native::fabric::ui {

// Something worked out on a thread of its own. Letting go of it waits for that thread.
template <typename T>
class Job {
 public:
  template <typename Work>
  void Start(Work work) { future_ = std::async(std::launch::async, std::move(work)); }
  bool Running() const { return future_.valid(); }
  // What it came to, once, when it's done.
  std::optional<T> Take() {
    if (!future_.valid() || future_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
    return future_.get();
  }

 private:
  std::future<T> future_;
};

class LibraryFiles {
 public:
  explicit LibraryFiles(std::shared_ptr<Library> library) : library_(std::move(library)) {}
  ~LibraryFiles();

  bool There() const { return library_ != nullptr; }
  Library* source() const { return library_.get(); }

  // Starts reading both lists when it wasn't yet. True once the files are here; until then there are none below.
  bool Ready();
  // The same for the things, which take longer: each has files of its own to read.
  bool ThingsReady();

  const std::vector<LibraryItem>& items() const { return items_; }
  const std::vector<Thing>& things() const { return things_; }
  // The folders of each, sorted.
  const std::vector<std::string>& item_folders() const { return item_folders_; }
  const std::vector<std::string>& thing_folders() const { return thing_folders_; }
  // By the game's name, ignoring case; null for none.
  const LibraryItem* Find(std::string_view name) const;
  const Thing* FindThing(std::string_view path) const;
  // The things a file is a part of.
  std::vector<const Thing*> ThingsWith(std::string_view item) const;

  // The names of the files naming one, once every file has been looked through; FindUses starts that.
  void FindUses();
  bool FindingUses() const { return uses_job_.Running(); }
  bool KnowsUses() const { return uses_ != nullptr; }
  float UsesProgress() const;
  const std::vector<uint32_t>* UsesOf(std::string_view name) const;  // places in items()

 private:
  using Uses = std::unordered_map<std::string, std::vector<uint32_t>>;

  void Start();
  std::unique_ptr<Uses> LookThrough();

  std::shared_ptr<Library> library_;
  bool started_ = false;
  bool ready_ = false;
  bool things_ready_ = false;
  std::vector<LibraryItem> items_;
  std::vector<Thing> things_;
  std::vector<std::string> item_folders_;
  std::vector<std::string> thing_folders_;
  std::unordered_map<std::string, uint32_t> by_name_;      // lower case
  std::unordered_map<std::string, uint32_t> thing_by_path_;
  std::unordered_map<std::string, std::vector<uint32_t>> things_with_;
  std::unique_ptr<Uses> uses_;
  std::atomic<uint32_t> looked_at_ = 0;
  std::atomic<bool> stopping_ = false;
  // Last, so their threads are done before what they read goes.
  Job<std::vector<LibraryItem>> items_job_;
  Job<std::vector<Thing>> things_job_;
  Job<std::unique_ptr<Uses>> uses_job_;
};

}  // namespace detip::native::fabric::ui
