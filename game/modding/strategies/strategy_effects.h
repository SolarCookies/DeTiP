#pragma once

// The game's particle effects and sounds a strategy's step can start (docs/native_fabric_strategies.md 4.2), by the names
// their authors gave them, and which of them go on until they are stopped.

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::modding::strategies {

// The asset of an effect by its whole name or by the part of it after "aid_fxemitter_" or "aid_fxemitter_pinata_"
// ("misc_loveheartfountain"), empty for none; and the short names of all of them.
std::string EffectNamed(std::string_view name);
const std::vector<std::string>& EffectNames();
bool IsEndlessEffect(const std::string& asset);

// The cues of the installed sound project ("blueBottle_cheer"), sorted. Read when first asked for.
struct Cue {
  std::string name;
  bool endless = false;
};
const Cue* CueNamed(std::string_view name);
const std::vector<std::string>& CueNames();

}  // namespace detip::native::modding::strategies
