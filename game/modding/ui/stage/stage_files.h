#pragma once

// The files a stage's model or effect is opened from, read once on a thread of their own: the game thread then finds them in
// the system's memory, where opening them takes a few milliseconds, and not on the disk, where it can take half a second.

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace detip::native::modding::ui {

class FilesAhead {
 public:
  // Reads those of assets of the game's. What is asked for next takes the place of the last.
  void Read(std::vector<std::string> assets);
  // Whether they were read, or could not be.
  bool here() const { return here_ == nullptr || *here_; }

 private:
  std::shared_ptr<std::atomic<bool>> here_;
};

}  // namespace detip::native::modding::ui
