// The xenontv converter (docs/native_install.md 2.4 and 10.4, Xenontv): the save thumbnails, aid_xenontv_pinata_<name>,
// each to content/xenontv/<name>.json and its image beside it, content/xenontv/<name>.png. They are not in the pack:
// each is a PNG file at the root of the game's folder, which the save code read by path (GAME:\gardensave.png) and
// handed the save content as the image the dashboard shows beside a save:
//
//   aid_xenontv_pinata_gardensavethumbnail      gardensave.png     a garden's save
//   aid_xenontv_pinata_gardensavethumbnailjfun  gardensavejff.png  a just for fun garden's save
//   aid_xenontv_pinata_photosavethumbnail       photosave.png      a photo's save
//   aid_xenontv_pinata_settingssavethumbnail    settingssave.png   the profile's save
//
// The index's fifth xenontv asset, aid_xenontv_pinata_testeof, has no file in the game (a test the tools left in the
// index); it is left out and the run's summary says so.
//
// The images are PNG files already, so each is written as it is; the json names it and gives its size:
//
//   {"asset": "aid_xenontv_pinata_gardensavethumbnail", "aid": "...", "width": 64, "height": 64,
//    "image": "aid_xenontv_pinata_gardensavethumbnail.png"}
//
// Refused: an image that does not decode as a PNG.

#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"
#include "install/png.h"

namespace detip::install {

extern const Converter kXenonTvConverter;

namespace {

using Clock = std::chrono::steady_clock;
using fields::Json;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"xenontv"};
constexpr TypeNumber kTypeNumbers[] = {{"xenontv", 56}};  // "XenonTV", index 56 of the Types table (game/asset/asset_type.cpp)
constexpr std::string_view kFolder = "xenontv/";

// Each thumbnail asset's file at the root of the game's folder (the paths the save slots name, 0x8213F14C and on).
struct Thumbnail {
  std::string_view asset;
  std::string_view file;
};
constexpr Thumbnail kThumbnails[] = {
    {"aid_xenontv_pinata_gardensavethumbnail", "gardensave.png"},
    {"aid_xenontv_pinata_gardensavethumbnailjfun", "gardensavejff.png"},
    {"aid_xenontv_pinata_photosavethumbnail", "photosave.png"},
    {"aid_xenontv_pinata_settingssavethumbnail", "settingssave.png"},
};

std::optional<std::string_view> FileOf(std::string_view asset) {
  for (const Thumbnail& thumbnail : kThumbnails) {
    if (thumbnail.asset == asset) return thumbnail.file;
  }
  return std::nullopt;
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kXenonTvConverter);
    return result;
  }
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("xenontv: could not open the journal");
    return result;
  }
  uint32_t converted = 0, current = 0;
  std::vector<std::string> leftOut;
  for (const GameName& name : work.index.names()) {
    if (name.type != kTypes[0]) continue;
    const std::optional<std::string_view> input = FileOf(name.name);
    if (!input) {
      leftOut.push_back(name.name);
      continue;
    }
    const std::optional<std::vector<uint8_t>> bytes = work.source.ReadAll(*input);
    if (!bytes) {
      result.problems.push_back(std::format("{}: {} is not in the source", name.name, *input));
      continue;
    }
    OutputRecord record;
    record.path = std::format("{}{}.json", kFolder, name.name);
    record.asset = name.name;
    record.input_file = std::string(*input);
    record.input_size = bytes->size();
    record.input_hash = HashText(bytes->data(), bytes->size());
    if (WholeOutputCurrent(work, kXenonTvConverter, record)) {
      result.outputs[record.path] = work.previous.at(record.path);
      ++current;
      continue;
    }
    std::string why;
    const std::optional<PngImage> image = DecodePng(*bytes, &why);
    if (!image) {
      result.problems.push_back(std::format("{}: {} is not a PNG this reads: {}", name.name, *input, why));
      continue;
    }
    const std::optional<uint64_t> aid = work.index.AidOf(name);
    const CaffOwner owner{name.name, name.type, aid ? std::format("{:016x}", *aid) : std::string()};
    const std::string imageFile = name.name + ".png";
    const std::vector<uint8_t> json = fields::Document(owner, {{"width", image->width}, {"height", image->height}, {"image", imageFile}}, {});
    const CompanionFile companion{std::format("{}{}", kFolder, imageFile), *bytes};
    record.facts = {{"asset", name.name}, {"file", *input}, {"width", image->width}, {"height", image->height}};
    if (!WriteWholeOutput(work, kXenonTvConverter, record, json, journal, &why, std::span(&companion, 1))) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    result.outputs[record.path] = record;
    ++converted;
  }
  journal.Close();
  std::string notes;
  for (const std::string& name : leftOut) notes += std::format("{}{}", notes.empty() ? "" : ", ", name);
  result.summary.push_back(std::format("Xenontv: {} save thumbnails installed, {} converted now, {} current from before, in {:.1f} s{}", result.outputs.size(), converted, current, std::chrono::duration<double>(Clock::now() - start).count(), notes.empty() ? "" : std::format("; left out, no file in the game: {}", notes)));
  return result;
}

std::vector<std::string> Columns() { return {"asset", "file", "width", "height"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("file", ""), std::to_string(facts.value("width", 0)), std::to_string(facts.value("height", 0))}; }

}  // namespace

const Converter kXenonTvConverter{
    .name = "xenontv",
    .option = "xenontv",
    .version = kVersion,
    .types = kTypes,
    .type_numbers = kTypeNumbers,
    .run = Run,
    .facts_table = {"xenontv.csv", Columns, Row},
};

}  // namespace detip::install
