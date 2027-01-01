#pragma once

// The movie transcode (docs/native_install.md 2.7): one of the game's movies, an ASF file of WMV3 video (Windows Media
// Video 9) with WMA 2 or WMA Pro sound, made into what the game plays on this system.
//
// On Windows that is an mp4 of H.264 video and AAC sound, which Windows decodes everywhere, made by Media Foundation
// (movie_transcode_mf.cpp): its WMV3 and WMA decoders read the original, its H.264 and AAC encoders write the new file, and
// its mp4 sink puts the two in their container. On Linux and on a Mac it is the original as it is (movie_transcode_keep.cpp),
// as the game brings its own decoder there. Either system's game plays the other's files.
//
// What the mp4 keeps: the picture's size, every frame with its own time stamp (so the frame rate, also a variable one, and
// the frame count are the original's), the sound's channel count (5.1 stays 5.1) and the length. The video is coded at
// the original's bit rate in the High profile with no B frames (which would shift the times); the sound as AAC LC at
// 96 kbit/s a channel.
// AAC takes 44.1 and 48 kHz only, so a movie at another rate (the ratings screens' 32 kHz) is resampled to 48 kHz;
// the check allows for that.
//
// Threads: any thread.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::install::movie {

// The ending of the installed files' names, with its dot.
extern const std::string_view kInstalledEnding;

// What a movie was and became, for the manifest's facts and the summary.
struct MovieFacts {
  bool original = false;  // installed as it was; nothing else is known of it then
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t frame_rate_numerator = 0;  // the original's nominal rate (its stream header)
  uint32_t frame_rate_denominator = 1;
  uint32_t frames = 0;                // video frames written, each one of the original's
  double seconds = 0.0;               // the end of the last frame or sound block
  uint32_t video_bitrate = 0;         // bits a second asked of the H.264 encoder
  std::string source_audio;           // the original's sound codec: "wma2", "wmapro" or "none"
  uint32_t source_audio_rate = 0;
  uint32_t audio_channels = 0;
  uint32_t audio_rate = 0;            // the AAC sound's rate
  uint32_t audio_bitrate = 0;         // bits a second of the AAC sound
  uint64_t audio_frames = 0;          // PCM frames handed to the AAC encoder
};

// Makes the original's bytes into the installed file's. False, with *why, when it cannot be read or written.
bool TranscodeMovie(std::span<const uint8_t> original, std::vector<uint8_t>* installed, MovieFacts* facts, std::string* why);

}  // namespace detip::install::movie
