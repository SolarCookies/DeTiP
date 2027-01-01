// The animation converter (docs/native_install.md 2.5): an animation caff's first asset to one glb with the
// DETIP_animation extension, with its row of animations.csv. The work is animations.cpp's.

#include <format>

#include "install/animations.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr std::string_view kTypes[] = {"anim"};

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (IsAnimationOwner(owner)) files.push_back({AnimationFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedAnimation animation = ConvertAnimation(work.caff, work.owner);
  files.push_back({animation.facts.file.empty() ? AnimationFile(work.owner) : animation.facts.file, work.owner.name, std::move(animation.glb), AnimationFactsToJson(animation.facts), std::move(animation.problem)});
}

std::vector<std::string> Row(const nlohmann::json& facts) {
  return AnimationCsvRow(AnimationFactsFromJson(facts));
}

// The channels collapsed and the bit for bit check of every frame written back; a frame that did not write back
// identical fails the run.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  uint64_t frames_checked = 0, frames_reencoded = 0, bits_checked = 0, keys = 0, keys_uncollapsed = 0, channels = 0, constant_channels = 0;
  for (const OutputRecord* record : outputs) {
    const AnimationFacts facts = AnimationFactsFromJson(record->facts);
    frames_checked += facts.frames_checked;
    frames_reencoded += facts.frames_reencoded;
    bits_checked += facts.bits_checked;
    keys += facts.keys;
    keys_uncollapsed += facts.keys_uncollapsed;
    channels += facts.channels;
    constant_channels += facts.constant_channels;
  }
  if (outputs.empty()) return;
  summary.lines.push_back(std::format("Animations: {} of {} channels constant, {} keys written of {}, {} of {} frames written back bit for bit ({} bits)", constant_channels, channels, keys, keys_uncollapsed, frames_reencoded, frames_checked, bits_checked));
  summary.failed = frames_reencoded != frames_checked;
}

}  // namespace

extern const Converter kAnimationConverter;
const Converter kAnimationConverter{
    .name = "animation",
    .option = "animations",
    .version = kAnimationConverterVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"animations.csv", AnimationCsvColumns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
