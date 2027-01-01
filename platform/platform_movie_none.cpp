// platform_movie on a system with no movie decoder backend yet (platform_movie.h): every movie is refused, so the players
// go through the states of a movie without pictures and the game goes on.

#include "platform/platform_movie.h"

namespace detip::native::platform::movie {

std::unique_ptr<MovieDecoder> OpenMovieFile([[maybe_unused]] const std::filesystem::path& path, std::string* why) {
  *why = "this system has no movie decoder yet";
  return nullptr;
}

std::unique_ptr<MovieDecoder> OpenMovieBytes([[maybe_unused]] std::vector<uint8_t> bytes, std::string* why) {
  *why = "this system has no movie decoder yet";
  return nullptr;
}

}  // namespace detip::native::platform::movie
