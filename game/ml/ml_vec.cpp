// ml_vec, native: the movie player code the linker placed among the vector code (its source is game/movie): a new
// player and a movie's file name.

#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/app/app_main/app_main_digitalobjects_ida.h"
#include "game/asset/asset.h"
#include "game/asset/asset_pending.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rest.h"
#include "game/ml/ml_rest_pending.h"
#include "game/video/video.h"

namespace detip::native::movie {

namespace {

// The three movie descriptions (0x82BF1550, 132 bytes each): a label and a float at +128.
struct MovieSource {
  const char* label;
  float value;
};
constexpr MovieSource kMovieSources[kMovieCount] = {
    {"aid_movie_pinata_intro_4kids", 0.4f},
    {"aid_movie_pinata_intro_rare_logohedgehog", 0.9f},
    {"aid_movie_pinata_intro_rare_logohorse", 0.9f},
};

constexpr uint32_t kErrorDirectory = 267;       // ERROR_DIRECTORY
constexpr uint32_t kAttributeDirectory = 0x10;  // FILE_ATTRIBUTE_DIRECTORY

bool& MoviesReady() {
  static bool ready = false;
  return ready;
}

// The movie path (0x83EDBD40, 259 characters) and the asset id text (0x83EA0600, 17).
char* MoviePath() {
  static char path[260];
  return path;
}

char* MovieAidText() {
  static char text[17];
  return text;
}

// The movie path for a tag: on the console its asset id printed in hex after the root and the movie folder, the name
// the disc gave each movie. Natively the movie is the installed file index.csv lists for that aid (movie/<asset>.mp4,
// docs/native_install.md 2.7); a movie the install has no file for keeps the console's name, which names no file, so
// the missing file is reported as the console reported it.
void PrintMoviePath(const char* tag, uint8_t* aid) {
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  const uint64_t value = asset::LoadAid(aid);
  std::snprintf(MovieAidText(), 17, "%016llx", static_cast<unsigned long long>(value));
  const int32_t row = assets::IndexFindAid(value);
  if (row >= 0 && assets::IndexHasFile(static_cast<uint32_t>(row)) != 0) {
    std::snprintf(MoviePath(), 259, "%s%s", platform::ContentRootText(), assets::IndexGetFile(static_cast<uint32_t>(row)));
    return;
  }
  std::snprintf(MoviePath(), 259, "%s%s%s", platform::ContentRootText(), "movie\\", MovieAidText());
}

}  // namespace

moviePlayerWmvMovie_s* moviePlayerWmvGetMovieTable() {
  static moviePlayerWmvMovie_s table[kMovieCount] = {};
  return table;
}

bool moviePlayerWmvMovieTableReady() {
  return MoviesReady();
}

// moviePlayerWmvInit(windowed): a new movie player (cleared) keeping the windowed flag, set to full screen unless
// windowed; the movie table is filled on the first call.
moviePlayerWmv_s* moviePlayerWmvInit(uint32_t windowed) {
  if (!MoviesReady()) {
    moviePlayerWmvMovie_s* entry = moviePlayerWmvGetMovieTable();
    for (uint32_t i = 0; i < kMovieCount; ++i) {
      asset::statsCommonGetStatsAidFromTag(kMovieSources[i].label, entry[i].aid);
      entry[i].value = kMovieSources[i].value;
      entry[i].flag = 1;
    }
    MoviesReady() = true;
  }
  moviePlayerWmv_s* const movie = static_cast<moviePlayerWmv_s*>(gl::glMemAllocCleared(moviePlayerWmvGetSize()));
  moviePlayerWmvSetWindowed(movie, windowed);
  if (windowed == 0) {
    moviePlayerWmvSetFullscreen(movie);
  }
  return movie;
}
DETIP_NATIVE(sub_8224C7F8, moviePlayerWmvInit);

// meGetFileNameForMovie(tag): the movie file's path for the tag: in a 50 Hz video mode the "<tag>pal" movie when it
// exists, else the tag's own. A missing file or a directory is reported as a file error. The original then raised the
// dirty disc screen, which never returns; natively a movie the install lacks is only logged and the boot goes on (the
// load of it fails and the movie player plays nothing), so a partial install still starts.
const char* meGetFileNameForMovie(const char* tag) {
  uint8_t aid[8];
  char palTag[144];
  bool havePath = false;
  const uint32_t* const standard = video::videoMainGetModeFlags();
  if (standard[0] != 0 && standard[1] == 0) {
    std::snprintf(palTag, sizeof(palTag), "%spal", tag);
    PrintMoviePath(palTag, aid);
    havePath = fs::fsCheckFileExists(MoviePath()) == 0;
  }
  if (!havePath) {
    PrintMoviePath(tag, aid);
  }
  const uint32_t attributes = platform::GetFileAttributes(MoviePath());
  uint32_t error = 0;
  if (attributes == 0xFFFFFFFFu) {
    error = platform::GetLastError();
  } else if ((attributes & kAttributeDirectory) != 0) {
    error = kErrorDirectory;
  }
  if (error != 0) {
    fs::fsErrorTrapEx("meHandleFileError", MoviePath(), static_cast<int32_t>(error));
  }
  return MoviePath();
}
DETIP_NATIVE(sub_8224C890, meGetFileNameForMovie);

}  // namespace detip::native::movie
