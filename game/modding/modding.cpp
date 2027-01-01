#include "game/modding/modding.h"

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "assets/asset_made.h"
#include "core/profile.h"
#include "fabric/fabric.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "game/modding/modding_features.h"
#include "game/modding/modding_world.h"
#include "game/replay/replay.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_process.h"

namespace detip::native::modding {

namespace {

constexpr std::string_view kOff = "off";
constexpr const char* kDefaultFolder = "mods";

// What the fabric says, in the program's log.
void LogProblem(const fabric::Problem& problem) {
  const std::string text = "mods: " + fabric::Describe(problem);
  switch (problem.severity) {
    case fabric::Severity::kDebug: platform::LogDebug("{}", text); break;
    case fabric::Severity::kInfo: platform::LogInfo("{}", text); break;
    case fabric::Severity::kWarning: platform::LogWarn("{}", text); break;
    case fabric::Severity::kError: platform::LogError("{}", text); break;
  }
}

// What the command line says of the mods' folder; empty when it says nothing.
std::string AskedFolder() {
  const std::vector<std::string> arguments = platform::CommandLine();
  std::string asked;
  for (size_t i = 1; i + 1 < arguments.size(); ++i) {
    if (arguments[i] == kModsOption) {
      asked = arguments[i + 1];
    }
  }
  return asked;
}

// The folder to load mods from; none for `--mods off` and when there is no such folder.
std::optional<std::filesystem::path> FolderToLoad() {
  const std::string asked = AskedFolder();
  if (asked == kOff) {
    return std::nullopt;
  }
  const std::filesystem::path folder = ModsFolder();
  std::error_code error;
  if (std::filesystem::is_directory(folder, error)) {
    return folder;
  }
  if (!asked.empty()) {
    platform::LogWarn("mods: there is no folder {}, so no mod is loaded", fabric::Utf8(folder));
  }
  return std::nullopt;
}

// The tags the mods add, taken in all at once: their ids depend on every one of them.
void AddTags() {
  std::vector<tags::ModTag> added;
  for (const feature_s& feature : Features()) {
    if (feature.tags != nullptr) {
      feature.tags(added);
    }
  }
  std::string error;
  if (!added.empty() && !tags::Freeze(added, &error)) {
    platform::LogError("mods: none of the {} tags the mods add is there: {}", added.size(), error);
  }
}

// The game's class table in the order its search needs. The game's own start sorts it (meInitSundry), but only after the mods
// are read, and what they name has to be classified before. No two classes end at one tag, so the later sort changes nothing.
void SortTagClasses() {
  support::meQuickSortTagClassData(support::supportPinataTagClassGetTables()->data, 0, support::kTagClassCount - 1);
}

// Loads the mods, if there are any, and takes every feature through its steps (modding_features.h).
void Load() {
  for (const feature_s& feature : Features()) {
    if (feature.declare != nullptr) {
      feature.declare();
    }
  }
  const std::optional<std::filesystem::path> folder = FolderToLoad();
  if (folder) {
    SortTagClasses();
  }
  if (!folder || !fabric::Start({.mods_dir = *folder, .game_version = {}})) {
    return;
  }
  AddTags();
  for (const feature_s& feature : Features()) {
    if (feature.makeAssets != nullptr) {
      feature.makeAssets();
    }
  }
  for (const feature_s& feature : Features()) {
    if (feature.ready != nullptr) {
      feature.ready();
    }
  }
}

// The mods that can change the game, for the recording this run makes or plays.
void TellReplay() {
  replay::replayMods_s told{.identity = Identity(), .mods = {}};
  for (const fabric::ModSetEntry& mod : fabric::LoadedModSet().mods) {
    if (mod.hash != 0) {
      told.mods.push_back({mod.folder, mod.version, fabric::HashText(mod.hash)});
    }
  }
  replay::replaySetMods(told);
}

}  // namespace

void Start() {
  DETIP_ZONE("modding::Start");
  fabric::SetReportSink(LogProblem);
  Load();
  assets::CloseMade();
  TellReplay();
}

void Stop() {
  fabric::Stop();
}

std::filesystem::path ModsFolder() {
  const std::string asked = AskedFolder();
  return asked.empty() || asked == kOff ? platform::PlayerFolder() / kDefaultFolder : fabric::PathOf(asked);
}

bool Active() {
  return fabric::Running();
}

void Tick(float seconds) {
  if (!fabric::Running()) {
    return;
  }
  DETIP_ZONE("modding::Tick");
  WorldTick();
  for (const feature_s& feature : Features()) {
    if (feature.tick != nullptr) {
      feature.tick(seconds);
    }
  }
  fabric::Tick(static_cast<double>(seconds));
}

std::string Identity() {
  const fabric::ModSet& set = fabric::LoadedModSet();
  return set.hash != 0 ? fabric::HashText(set.hash) : std::string();
}

}  // namespace detip::native::modding
