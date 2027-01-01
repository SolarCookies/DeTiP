#include "game/modding/strategies/strategy_effects.h"

#include <algorithm>
#include <format>
#include <map>
#include <optional>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/asset_made.h"
#include "assets/asset_made_store.h"
#include "cue/cue_project.h"
#include "game/modding/things/thing_names.h"
#include "platform/platform_files.h"

namespace detip::native::modding::strategies {

namespace {

using json = nlohmann::json;

constexpr const char* kEffectType = "fxemitter";
constexpr std::string_view kEffectPrefix = "aid_fxemitter_";
constexpr std::string_view kGameEffectPrefix = "aid_fxemitter_pinata_";
constexpr const char* kSoundFolder = "audio";

bool IsEndlessSound(const cue::SoundDef& sound) {
  return std::ranges::any_of(sound.tracks, [](const cue::Track& track) { return std::ranges::any_of(track.events, [](const cue::PlayEvent& event) { return event.loopCount == cue::kLoopForever; }); });
}

// A cue plays one sound, or draws one of several.
bool IsEndlessCue(const cue::SoundBank& bank, const cue::CueDef& cue) {
  if (cue.sound >= 0) {
    return IsEndlessSound(bank.sounds[cue.sound]);
  }
  return std::ranges::any_of(cue.variation, [&bank](const cue::CueVariationEntry& entry) { return IsEndlessSound(bank.sounds[entry.sound]); });
}

// By lower case name.
std::map<std::string, Cue, std::less<>> ReadCues() {
  std::map<std::string, Cue, std::less<>> cues;
  std::string why;
  const std::optional<cue::Project> project = cue::LoadProject(platform::ContentRoot() / kSoundFolder, &why);
  if (project) {
    for (const cue::SoundBank& bank : project->soundBanks) {
      for (const cue::CueDef& cue : bank.cues) {
        cues.try_emplace(things::Lowered(cue.idString), Cue{.name = cue.idString, .endless = IsEndlessCue(bank, cue)});
      }
    }
  }
  return cues;
}

const std::map<std::string, Cue, std::less<>>& Cues() {
  static const std::map<std::string, Cue, std::less<>> cues = ReadCues();
  return cues;
}

}  // namespace

std::string EffectNamed(std::string_view name) {
  const std::string wanted = things::Lowered(name);
  if (wanted.starts_with(kEffectPrefix)) {
    return assets::HasAsset(wanted) ? wanted : std::string();
  }
  for (const std::string_view prefix : {kGameEffectPrefix, kEffectPrefix}) {
    if (std::string asset = std::format("{}{}", prefix, wanted); assets::HasAsset(asset)) {
      return asset;
    }
  }
  return {};
}

const std::vector<std::string>& EffectNames() {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> made;
    const assets::Index& index = assets::ServiceIndex();
    for (uint32_t row = 0; row < index.Count(); ++row) {
      if (index.Row(row).type == kEffectType) {
        const std::string_view name = index.Row(row).name;
        made.emplace_back(name.substr(name.starts_with(kGameEffectPrefix) ? kGameEffectPrefix.size() : kEffectPrefix.size()));
      }
    }
    return made;
  }();
  return names;
}

bool IsEndlessEffect(const std::string& asset) {
  std::string why;
  const json file = json::parse(assets::ReadAsset(asset, &why).Text(), nullptr, false);
  const json codes = file.is_object() ? file.value("opCodes", json::array()) : json::array();
  return std::ranges::any_of(codes, [](const json& code) { return code.is_object() && code.value("forever", 0) != 0; });
}

const Cue* CueNamed(std::string_view name) {
  const auto found = Cues().find(things::Lowered(name));
  return found != Cues().end() ? &found->second : nullptr;
}

const std::vector<std::string>& CueNames() {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> made;
    for (const auto& [lowered, cue] : Cues()) {
      made.push_back(cue.name);
    }
    return made;
  }();
  return names;
}

}  // namespace detip::native::modding::strategies
