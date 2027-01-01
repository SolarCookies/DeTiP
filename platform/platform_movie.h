#pragma once

// Movies: an installed movie (content/movie/<asset>, an mp4 or the original, docs/native_install.md 2.7) decoded into pictures and sound, and
// the screen the movie players draw on (docs/detip_native.md, The movie player).
//
// The decoder is a small interface with one backend per system: Media Foundation on Windows
// (platform_movie_mf.cpp) and FFmpeg on Linux and on a Mac (platform_movie_ffmpeg.cpp). Both decode the mp4's H.264 and
// AAC, and the original WMV3 and WMA too. Another backend implements the same two calls and the class. A decoder hands out what the
// file holds in its order, a picture or a block of sound at a time, each with its time from the movie's start.
//
// The console's movie player (IXMediaXmvPlayer, platform_win32.h's XmvPlayer calls, platform_win32_movie.cpp) is built on
// it: a thread of its own decodes ahead, the sound goes to the mixer as a Feed (platform_audio.h) and the pictures to the
// MovieScreen the program installs, which draws them with its renderer. The platform layer knows no renderer, so the
// screen is the program's (game/render/render_movie.cpp).

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace detip::native::platform::movie {

// Media Foundation's unit of time: 100 ns.
inline constexpr int64_t kTicksPerSecond = 10'000'000;

struct MovieInfo {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t frameRateNumerator = 0;  // the nominal rate; each picture carries its own time
  uint32_t frameRateDenominator = 1;
  double seconds = 0.0;             // the container's duration
  uint32_t audioChannels = 0;       // 0 for a movie without sound
  uint32_t audioRate = 0;
};

// One picture as three planes of 8 bit samples, studio range YCbCr as the movie holds it (I420): Y at the picture's
// size, then Cb and Cr at half its width and height, each plane packed row after row.
struct Picture {
  int64_t time = 0;      // from the movie's start
  int64_t duration = 0;  // 0 when the file gives none
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> y, cb, cr;
};

// A block of sound: interleaved 16 bit samples of the movie's channels at its rate.
struct SoundBlock {
  int64_t time = 0;
  std::vector<int16_t> samples;
};

class MovieDecoder {
 public:
  virtual ~MovieDecoder() = default;

  virtual const MovieInfo& Info() const = 0;

  enum class Next : uint8_t { kPicture, kSound, kEnd, kError };
  // The next thing in the file: a picture (into *picture) or sound (into *sound); kEnd after the last, kError (logged)
  // when decoding fails.
  virtual Next Read(Picture* picture, SoundBlock* sound) = 0;
};

// A decoder of a file, or of a whole file's bytes in memory. Null, with *why, when the system has no decoder for it.
// Make it on the thread that reads it.
std::unique_ptr<MovieDecoder> OpenMovieFile(const std::filesystem::path& path, std::string* why);
std::unique_ptr<MovieDecoder> OpenMovieBytes(std::vector<uint8_t> bytes, std::string* why);

// Where the players draw: the program's renderer. Draw is called by a player's RenderNextFrame on the thread that drew
// (the game's or the boot movie thread, whichever holds the device), with the picture to show (null before the first
// one is decoded), whether it is new since the last call, and the rectangle in the frame's pixels (left, top, right,
// bottom) the player was given. Forget is called once a player is released, from the thread releasing it.
class MovieScreen {
 public:
  virtual ~MovieScreen() = default;
  virtual void Draw(const void* player, const Picture* picture, bool fresh, const int32_t rectangle[4]) = 0;
  virtual void Forget(const void* player) = 0;
};

// The screen every player draws on; none (the default) draws nothing, and the movies still play through their states.
void SetMovieScreen(MovieScreen* screen);
MovieScreen* GetMovieScreen();

}  // namespace detip::native::platform::movie
