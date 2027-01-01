#pragma once

// The player's copy of the game where no dialog has to be opened to find it: in the folder the game keeps the player's files in,
// into which a phone's or a tablet's player copies it from a computer, and on a Switch's card.

#include <filesystem>
#include <string>
#include <vector>

namespace detip::native::app::launcher {

struct FoundSource {
  std::filesystem::path path;
  std::string name;  // for the player
};

// The disc images (.iso, or .001 for one cut into parts) and the folders of extracted ones in those places, by name.
std::vector<FoundSource> FindSources();

}  // namespace detip::native::app::launcher
