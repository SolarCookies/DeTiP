#pragma once

// The small pictures of the game's models in the content browser (docs/native_fabric_ui.md, Thumbnails). A model has no
// picture of its own, so one is taken of it on a stage (stage.h) the first time its tile is looked at, and kept as a file in
// a folder of the program's (Program::thumbnails) for every later run. The disk is only touched on a thread of its own, and
// a few models are on stages at once, for a short time of each frame, so opening a folder never holds up the game.

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include "fabric/ui/pictures.h"
#include "fabric/ui/program.h"
#include "fabric/ui/stage.h"

namespace detip::native::fabric::ui {

class Thumbnails {
 public:
  Thumbnails(const Program& program, Pictures& pictures);
  ~Thumbnails();
  Thumbnails(const Thumbnails&) = delete;
  Thumbnails& operator=(const Thumbnails&) = delete;

  // Whether files of a kind have one.
  static bool Has(std::string_view kind);

  // An item's, or none until there is one. Asked every frame it is to be seen: what is seen is made first.
  std::optional<Shown> Get(const LibraryItem& item);
  // Taken again, after something it is drawn with changed.
  void MakeAgain(const LibraryItem& item);

  // Once a frame, after everything that is seen was asked for: goes on with those being made.
  void Frame();

 private:
  enum class State : uint8_t { kLookedFor, kMissing, kMaking, kKept, kFailed };
  struct Entry {
    LibraryItem item;
    State state = State::kLookedFor;
    std::filesystem::path file;  // of kKept
    int last_frame = 0;
    int order = 0;  // among those asked for in that frame
  };

  // A picture on its way from the graphics card, which another thread brings.
  struct Taken {
    std::mutex mutex;
    bool here = false;
    std::optional<Image> image;
  };
  // One model on a stage of its own.
  struct Maker {
    std::string name;
    std::unique_ptr<Stage> stage;
    int drawn = 0;      // times since it was ready or a picture of it was not whole
    int tries = 0;
    int aims = 0;     // times it was looked at anew, after a picture showed where it is
    bool far = false;  // it came too near once, and goes back until all of it is there
    std::optional<StageLook> look;
    std::shared_ptr<Taken> taken;
  };

  // What the thread is asked, and what it answers with.
  enum class Task : uint8_t { kLook, kWrite };
  struct Work {
    Task task = Task::kLook;
    LibraryItem item;
    std::optional<Image> image;  // of kWrite
    std::filesystem::path file;  // the answer: empty for one that isn't there or could not be written
  };

  Entry* Find(const std::string& name);
  void Ask(Task task, const LibraryItem& item, std::optional<Image> image = std::nullopt);
  void TakeAnswers();
  // Gives the makers that have nothing to do the first of those seen that have no picture.
  void StartMakers();
  // One step of one that has. False when it is done with its model.
  bool Make(Maker& maker, Entry& entry);
  // What came of the last picture asked for. False when there is no other to take.
  bool TakePicture(Maker& maker, Entry& entry);

  // The thread's.
  void Run();
  void ListKept();
  std::filesystem::path Look(const LibraryItem& item);
  std::filesystem::path Write(const LibraryItem& item, const Image& image);
  std::string FileName(const LibraryItem& item) const;

  const Program& program_;
  Pictures& pictures_;
  std::unordered_map<std::string, Entry> entries_;  // by the item's name
  std::vector<Maker> makers_;
  int asked_ = 0;      // in this frame
  int idle_ = 0;       // frames without anything to make
  size_t turn_ = 0;    // the maker that goes first

  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<Work> work_;
  std::vector<Work> done_;
  bool stopping_ = false;
  std::map<std::string, std::string, std::less<>> kept_;  // the thread's: the file of each name, once the folder is listed
  std::thread thread_;  // started by the first one asked for
};

}  // namespace detip::native::fabric::ui
