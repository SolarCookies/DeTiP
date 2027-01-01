// movie_check: the installed movies (content/movie/<asset>.mp4, docs/native_install.md 2.7; the converter is
// install/converters/movie.cpp) against the game's own (Beta/movie/<aid>, ASF of WMV3 and WMA), both decoded by
// the platform's movie decoder (platform/platform_movie.h), the one the game plays them with.
//
// For every movie of the install's index.csv, the two are decoded side by side, picture for picture:
//
// * the picture size, and the frame count;
// * each picture's time against the original's, within a millisecond, and the length (the last picture's end, within a
//   frame: the original may give its last picture less than a frame, an mp4 gives every picture one);
// * the pictures themselves: the luma PSNR of every 30th frame, at least kMinimumPsnr dB (a re-encode loses a little;
//   a wrong or shifted movie loses everything);
// * the sound: its channel count, its rate (the original's, or 48 kHz where AAC cannot take the original's: the
//   ratings screens' 32 kHz) and its length, within kSoundTolerance seconds (AAC's first and last blocks).
//
// Usage: movie_check <game folder holding Beta> <install content folder> [<asset name>]. Exits 0 when everything
// matches, 1 when anything differs, 77 (skipped, for ctest) when the game folder or the install has no movies.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

#include "assets/asset_index.h"
#include "platform/platform_movie.h"
#include "tests/pack_reader.h"

namespace {

namespace fs = std::filesystem;
namespace movie = detip::native::platform::movie;
namespace assets = detip::native::assets;
namespace tests = detip::tests;

constexpr int kSkipped = 77;
constexpr uint32_t kPsnrEvery = 30;
constexpr double kMinimumPsnr = 30.0;
constexpr int64_t kTimeTolerance = movie::kTicksPerSecond / 1000;  // a millisecond
constexpr double kSoundTolerance = 0.1;
constexpr uint32_t kResampledRate = 48000;

// A decoder walked picture by picture, the sound between counted.
class Walk {
 public:
  explicit Walk(std::unique_ptr<movie::MovieDecoder> decoder) : decoder_(std::move(decoder)) {}

  const movie::MovieInfo& Info() const { return decoder_->Info(); }

  // The next picture; false at the end (or an error, then failed() is true).
  bool Next(movie::Picture* picture) {
    for (;;) {
      switch (decoder_->Read(picture, &sound_)) {
        case movie::MovieDecoder::Next::kPicture:
          end_ = std::max(end_, picture->time + picture->duration);
          return true;
        case movie::MovieDecoder::Next::kSound:
          soundFrames_ += Info().audioChannels != 0 ? sound_.samples.size() / Info().audioChannels : 0;
          break;
        case movie::MovieDecoder::Next::kEnd:
          return false;
        case movie::MovieDecoder::Next::kError:
          failed_ = true;
          return false;
      }
    }
  }

  // The rest read, for the sound after the last picture.
  void Finish() {
    movie::Picture picture;
    while (Next(&picture)) {
    }
  }

  bool failed() const { return failed_; }
  int64_t end() const { return end_; }
  double SoundSeconds() const { return Info().audioRate != 0 ? static_cast<double>(soundFrames_) / Info().audioRate : 0.0; }

 private:
  std::unique_ptr<movie::MovieDecoder> decoder_;
  movie::SoundBlock sound_;
  uint64_t soundFrames_ = 0;
  int64_t end_ = 0;
  bool failed_ = false;
};

// The luma PSNR of two pictures of the same size, in dB (100 for identical ones).
double LumaPsnr(const movie::Picture& a, const movie::Picture& b) {
  double sum = 0.0;
  for (size_t i = 0; i < a.y.size(); ++i) {
    const double d = static_cast<double>(a.y[i]) - static_cast<double>(b.y[i]);
    sum += d * d;
  }
  const double mse = sum / static_cast<double>(a.y.size());
  return mse == 0.0 ? 100.0 : 10.0 * std::log10(255.0 * 255.0 / mse);
}

double Seconds(int64_t ticks) {
  return static_cast<double>(ticks) / static_cast<double>(movie::kTicksPerSecond);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: movie_check <game folder holding Beta> <install content folder> [<asset name>]\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  const std::string only = argc > 3 ? argv[3] : "";
  assets::Index index;
  std::string why;
  if (!fs::is_directory(game / "Beta" / "movie") || !index.Load(content, &why) || index.CountOfType("movie") == 0) {
    std::printf("movie_check: skipped (no Beta/movie under %s or no movies in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t movies = 0, same = 0;
  uint64_t frames = 0;
  double seconds = 0.0, worstPsnr = 100.0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const assets::IndexRow& row = index.Row(r);
    if (row.type != "movie" || (!only.empty() && row.name != only)) continue;
    ++movies;
    const char* const name = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", name);
      continue;
    }
    const fs::path original = game / "Beta" / "movie" / assets::AidText(row.aid);
    const fs::path installed = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    std::unique_ptr<movie::MovieDecoder> originalDecoder = movie::OpenMovieFile(original, &why);
    if (!originalDecoder) {
      failures.Fail("%s: the original %s does not decode: %s", name, original.string().c_str(), why.c_str());
      continue;
    }
    std::unique_ptr<movie::MovieDecoder> installedDecoder = movie::OpenMovieFile(installed, &why);
    if (!installedDecoder) {
      failures.Fail("%s: %s does not decode: %s", name, installed.string().c_str(), why.c_str());
      continue;
    }
    Walk was(std::move(originalDecoder));
    Walk now(std::move(installedDecoder));
    const int before = failures.Count();
    const movie::MovieInfo& a = was.Info();
    const movie::MovieInfo& b = now.Info();
    if (a.width != b.width || a.height != b.height) failures.Fail("%s: %ux%u, the original %ux%u", name, b.width, b.height, a.width, a.height);

    // Picture for picture.
    movie::Picture pa, pb;
    uint32_t count = 0, extraOriginal = 0, extraInstalled = 0, timesOff = 0;
    double lowest = 100.0;
    for (;;) {
      const bool hasA = was.Next(&pa);
      const bool hasB = now.Next(&pb);
      if (!hasA && !hasB) break;
      if (hasA != hasB) {
        (hasA ? extraOriginal : extraInstalled) += 1;
        continue;
      }
      if (std::llabs(pa.time - pb.time) > kTimeTolerance && timesOff++ == 0) failures.Fail("%s: frame %u at %.4f s, the original's at %.4f s", name, count, Seconds(pb.time), Seconds(pa.time));
      if (count % kPsnrEvery == 0 && pa.y.size() == pb.y.size()) lowest = std::min(lowest, LumaPsnr(pa, pb));
      ++count;
    }
    was.Finish();
    now.Finish();
    if (was.failed() || now.failed()) failures.Fail("%s: decoding failed (%s)", name, was.failed() ? "the original" : "the mp4");
    if (extraOriginal != 0 || extraInstalled != 0) failures.Fail("%s: %u frames, the original %u", name, count + extraInstalled, count + extraOriginal);
    if (timesOff > 1) failures.Fail("%s: %u frames' times differ from the original's", name, timesOff);
    // The last picture's own length may differ: ASF may give it less than a frame, while every mp4 sample has one.
    const int64_t framePeriod = a.frameRateNumerator != 0 ? movie::kTicksPerSecond * a.frameRateDenominator / a.frameRateNumerator : 0;
    if (std::llabs(was.end() - now.end()) > framePeriod + kTimeTolerance) failures.Fail("%s: the pictures end at %.4f s, the original's at %.4f s", name, Seconds(now.end()), Seconds(was.end()));
    if (lowest < kMinimumPsnr) failures.Fail("%s: a frame's luma PSNR is %.1f dB, below %.0f", name, lowest, kMinimumPsnr);

    // The sound.
    const bool rateKept = b.audioRate == a.audioRate || (a.audioRate != 44100 && a.audioRate != 48000 && b.audioRate == kResampledRate);
    if (a.audioChannels != b.audioChannels) failures.Fail("%s: %u sound channels, the original %u", name, b.audioChannels, a.audioChannels);
    if (!rateKept) failures.Fail("%s: sound at %u Hz, the original at %u Hz", name, b.audioRate, a.audioRate);
    if (std::fabs(was.SoundSeconds() - now.SoundSeconds()) > kSoundTolerance) failures.Fail("%s: %.3f s of sound, the original %.3f s", name, now.SoundSeconds(), was.SoundSeconds());

    std::printf("  %s: %ux%u, %u frames, %.3f s (the original %.3f s), sound %u ch %u Hz %.3f s (the original %u Hz %.3f s), lowest luma PSNR %.1f dB\n", name, b.width, b.height, count, Seconds(now.end()), Seconds(was.end()), b.audioChannels, b.audioRate, now.SoundSeconds(), a.audioRate, was.SoundSeconds(), lowest);
    frames += count;
    seconds += Seconds(now.end());
    worstPsnr = std::min(worstPsnr, lowest);
    if (failures.Count() == before) ++same;
  }

  std::printf("movie_check: %u of %u movies match their originals (%llu frames, %.1f s, lowest luma PSNR %.1f dB)\n", same, movies, static_cast<unsigned long long>(frames), seconds, worstPsnr);
  if (failures.Count() != 0) {
    std::printf("movie_check: %d problems\n", failures.Count());
    return 1;
  }
  return 0;
}
