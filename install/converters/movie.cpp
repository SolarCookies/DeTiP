// The movie converter (docs/native_install.md 2.7): every movie the index names, a loose ASF file under Beta/movie
// named by its aid (WMV3 video, WMA 2 or WMA Pro sound), to content/movie/<asset name>, as what this system's game plays
// (install/movie/movie_transcode.h): an mp4 on Windows, the original elsewhere. A whole converter: the movies are not in
// the pack.
//
// The game finds a movie by its tag, the asset's name (meGetFileNameForMovie), and through index.csv's row for it the
// installed file, so the file's name is free to be the asset's. Every language's ratings screen is installed, whichever
// languages the player ticked: together they are 6 MiB.

#include <chrono>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "install/converters/converter.h"
#include "install/movie/movie_transcode.h"

namespace detip::install {

extern const Converter kMovieConverter;

namespace {

using Clock = std::chrono::steady_clock;

// 1: H.264 High at the original's bit rate, AAC LC at 96 kbit/s a channel, 32 kHz sound resampled to 48 kHz.
// 2: no B frames, so every frame keeps the original's time (1 shifted them by a frame).
constexpr uint32_t kVersion = 2;
constexpr std::string_view kTypes[] = {"movie"};
constexpr std::string_view kMovieFolder = "Beta/movie/";
constexpr std::string_view kInstalledFolder = "movie/";

double Mib(uint64_t bytes) {
  return static_cast<double>(bytes) / (1024.0 * 1024.0);
}

nlohmann::json FactsJson(const movie::MovieFacts& facts) {
  if (facts.original) return {{"original", true}};
  return {
      {"width", facts.width},
      {"height", facts.height},
      {"frame_rate", std::format("{}/{}", facts.frame_rate_numerator, facts.frame_rate_denominator)},
      {"frames", facts.frames},
      {"seconds", facts.seconds},
      {"video", "h264"},
      {"video_bitrate", facts.video_bitrate},
      {"source_audio", facts.source_audio},
      {"source_audio_rate", facts.source_audio_rate},
      {"audio", facts.audio_channels != 0 ? "aac" : "none"},
      {"audio_channels", facts.audio_channels},
      {"audio_rate", facts.audio_rate},
      {"audio_bitrate", facts.audio_bitrate},
      {"audio_frames", facts.audio_frames},
  };
}

// Removes the file an earlier install made of the same movie under another name, as another system's installer does.
void RemoveOlder(const WholeWork& work, const OutputRecord& written) {
  for (const auto& [path, older] : work.previous) {
    std::error_code error;
    if (older.converter == kMovieConverter.name && older.asset == written.asset && path != written.path) std::filesystem::remove(work.content / path, error);
  }
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kMovieConverter);
    return result;
  }
  const auto start = Clock::now();
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("movies: could not open the journal");
    return result;
  }
  uint32_t movies = 0, converted = 0, current = 0;
  uint64_t source_bytes = 0, installed_bytes = 0;
  for (const GameName& name : work.index.names()) {
    if (name.type != kTypes[0]) continue;
    if (work.options.Stopped()) break;
    ++movies;
    const std::optional<uint64_t> aid = work.index.AidOf(name);
    if (!aid) {
      result.problems.push_back(name.name + ": the index gives the movie no aid");
      continue;
    }
    const std::string input = std::string(kMovieFolder) + AidText(*aid);
    const std::optional<std::vector<uint8_t>> bytes = work.source.ReadAll(input);
    if (!bytes) {
      result.problems.push_back(std::format("{}: {} is not in the source", name.name, input));
      continue;
    }
    OutputRecord record;
    record.path = std::string(kInstalledFolder) + name.name + std::string(movie::kInstalledEnding);
    record.asset = name.name;
    record.input_file = input;
    record.input_size = bytes->size();
    record.input_hash = HashText(bytes->data(), bytes->size());
    source_bytes += bytes->size();
    if (WholeOutputCurrent(work, kMovieConverter, record)) {
      const OutputRecord& kept = work.previous.at(record.path);
      result.outputs[record.path] = kept;
      installed_bytes += kept.size;
      ++current;
      continue;
    }
    std::vector<uint8_t> installed;
    movie::MovieFacts facts;
    std::string why;
    if (!movie::TranscodeMovie(*bytes, &installed, &facts, &why)) {
      result.problems.push_back(std::format("{}: {}", name.name, why));
      continue;
    }
    record.facts = FactsJson(facts);
    if (!WriteWholeOutput(work, kMovieConverter, record, installed, journal, &why)) {
      result.problems.push_back(std::format("{}: {}", name.name, why));
      continue;
    }
    RemoveOlder(work, record);
    result.outputs[record.path] = record;
    installed_bytes += installed.size();
    ++converted;
  }
  journal.Close();
  result.summary.push_back(std::format("Movies: {} of {} installed, {} written now, {} current from before; {:.1f} MiB from {:.1f} MiB, in {:.1f} s", result.outputs.size(), movies, converted, current, Mib(installed_bytes), Mib(source_bytes), std::chrono::duration<double>(Clock::now() - start).count()));
  return result;
}

}  // namespace

const Converter kMovieConverter{
    .name = "movie",
    .option = "movies",
    .version = kVersion,
    .types = kTypes,
    .run = Run,
};

}  // namespace detip::install
