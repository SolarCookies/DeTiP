// The spa converter (docs/native_install.md): the title's SPA to content/live/spa.xdbf. The SPA is the stats and
// achievements schema the game's XLAST was compiled to: an XDBF the console's Live services read, holding the stats
// views (which property feeds which column of which leaderboard, and how it adds up, the XVC2 table), the
// achievements, the contexts and properties, and their strings in every language. It is not in the pack: it is the
// executable's resource named after the title id (4D53085F), which xex.h reads out of default.xex (decrypted and
// rebuilt from its blocks). The native program gives it to RexLiveless when it signs in to Live
// (platform_guide.cpp), so the leaderboards are written and read as the console's were.
//
// The file is the resource as it is. A source without default.xex installs none (decision 6.2.8). Refused: an
// executable this does not read, or a resource that is no XDBF.

#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "install/converters/converter.h"
#include "install/xex.h"

namespace detip::install {

extern const Converter kSpaConverter;

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kExecutable = "default.xex";
constexpr std::string_view kTitleResource = "4D53085F";  // the title id, which the SPA resource is named after
constexpr std::string_view kOutput = "live/spa.xdbf";
constexpr std::string_view kAsset = "spa_4D53085F";

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kSpaConverter);
    return result;
  }
  // Decided (docs/native_install.md 6.2.8): read when the source has the executable, else go without (the
  // leaderboards then have no views).
  const std::optional<std::vector<uint8_t>> xex = work.source.ReadAll(kExecutable);
  if (!xex) {
    result.summary.push_back(std::format("Spa: no {} in the source, so no SPA (the leaderboards have no views)", kExecutable));
    return result;
  }
  OutputRecord record;
  record.path = std::string(kOutput);
  record.asset = std::string(kAsset);
  record.input_file = std::string(kExecutable);
  record.input_size = xex->size();
  record.input_hash = HashText(xex->data(), xex->size());
  if (WholeOutputCurrent(work, kSpaConverter, record)) {
    result.outputs[record.path] = work.previous.at(record.path);
    result.summary.push_back("Spa: the title's SPA is current from before");
    return result;
  }
  std::string why;
  const std::optional<std::vector<uint8_t>> spa = XexResource(*xex, kTitleResource, &why);
  if (!spa) {
    result.problems.push_back(std::format("spa: {} could not be read: {}", kExecutable, why));
    return result;
  }
  if (spa->size() < 4 || std::string_view(reinterpret_cast<const char*>(spa->data()), 4) != "XDBF") {
    result.problems.push_back(std::format("spa: {}'s resource {} is no XDBF", kExecutable, kTitleResource));
    return result;
  }
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("spa: could not open the journal");
    return result;
  }
  record.facts = {{"asset", kAsset}, {"file", kExecutable}, {"resource", kTitleResource}, {"size", spa->size()}};
  if (!WriteWholeOutput(work, kSpaConverter, record, *spa, journal, &why)) {
    result.problems.push_back("spa: " + why);
    journal.Close();
    return result;
  }
  journal.Close();
  result.outputs[record.path] = record;
  result.summary.push_back(std::format("Spa: the title's SPA ({} bytes) installed from {}, in {:.1f} s", spa->size(), kExecutable, std::chrono::duration<double>(Clock::now() - start).count()));
  return result;
}

std::vector<std::string> Columns() { return {"asset", "file", "resource", "size"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("file", ""), facts.value("resource", ""), std::to_string(facts.value("size", 0))}; }

}  // namespace

const Converter kSpaConverter{
    .name = "spa",
    .option = "spa",
    .version = kVersion,
    .run = Run,
    .facts_table = {"spa.csv", Columns, Row},
};

}  // namespace detip::install
