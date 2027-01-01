// The movie transcode (movie_transcode.h) on Linux and on a Mac: there is none. The game has its own decoder for the original
// movies there (platform/platform_movie_ffmpeg.cpp), so they are installed as they are.

#include "install/movie/movie_transcode.h"

namespace detip::install::movie {

const std::string_view kInstalledEnding = ".wmv";

bool TranscodeMovie(std::span<const uint8_t> original, std::vector<uint8_t>* installed, MovieFacts* facts, std::string*) {
  installed->assign(original.begin(), original.end());
  *facts = {.original = true};
  return true;
}

}  // namespace detip::install::movie
