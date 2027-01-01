#include "game/modding/models/model_faces.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

#include "assets/authored/authored_shape.h"

namespace detip::native::modding::models {

using namespace assets::authored;

namespace {

// How far a blend shape goes in a clip: at its start, for most of it, and at its end.
struct Pull {
  std::string_view target;
  float start;
  float held;
  float end;
};

// Measured on the clips of thirteen of the game's species (a mean over those that move the shape at all).
constexpr std::array kAsleep = {Pull{kBlinkTarget, 1.0f, 1.0f, 1.0f}, Pull{kBlinkBottomTarget, 1.0f, 1.0f, 1.0f}};
constexpr std::array kFallsAsleep = {Pull{kBlinkTarget, 0.0f, 1.0f, 1.0f}, Pull{kBlinkBottomTarget, 0.0f, 1.0f, 1.0f}};
constexpr std::array kWakes = {Pull{kBlinkTarget, 1.0f, 0.5f, 0.0f}, Pull{kBlinkBottomTarget, 1.0f, 0.4f, 0.0f}};
constexpr std::array kIll = {Pull{kBlinkTarget, 0.75f, 0.75f, 0.75f}, Pull{kBlinkBottomTarget, 0.65f, 0.65f, 0.65f}, Pull{kSadTarget, 0.4f, 0.4f, 0.4f}, Pull{kSadLidsTarget, 0.25f, 0.25f, 0.25f}, Pull{kSickTarget, 0.65f, 0.7f, 0.65f}};
constexpr std::array kFallsIll = {Pull{kBlinkTarget, 0.0f, 0.4f, 0.75f}, Pull{kBlinkBottomTarget, 0.0f, 0.4f, 0.65f}, Pull{kSadTarget, 0.0f, 0.4f, 0.4f}, Pull{kSadLidsTarget, 0.0f, 0.25f, 0.25f}, Pull{kSickTarget, 0.0f, 0.5f, 0.65f}};
constexpr std::array kGetsWell = {Pull{kBlinkTarget, 0.75f, 0.3f, 0.0f}, Pull{kBlinkBottomTarget, 0.65f, 0.25f, 0.0f}, Pull{kSadTarget, 0.4f, 0.1f, 0.0f}, Pull{kSadLidsTarget, 0.25f, 0.05f, 0.0f}, Pull{kSickTarget, 0.65f, 0.15f, 0.0f}, Pull{kHappyTarget, 0.0f, 0.2f, 0.1f}};
constexpr std::array kDizzy = {Pull{kBlinkTarget, 0.3f, 0.3f, 0.3f}, Pull{kBlinkBottomTarget, 0.3f, 0.3f, 0.3f}, Pull{kSadTarget, 0.2f, 0.2f, 0.2f}, Pull{kSadLidsTarget, 0.25f, 0.25f, 0.25f}};
constexpr std::array kLetDown = {Pull{kSadTarget, 0.0f, 0.8f, 0.1f}, Pull{kSadLidsTarget, 0.1f, 0.6f, 0.1f}, Pull{kBlinkTarget, 0.0f, 0.25f, 0.0f}};
constexpr std::array kCheers = {Pull{kHappyTarget, 0.3f, 0.85f, 0.35f}, Pull{kBlinkBottomTarget, 0.2f, 0.4f, 0.15f}};
constexpr std::array kFlirts = {Pull{kHappyTarget, 0.1f, 0.4f, 0.1f}};
constexpr std::array kScared = {Pull{kSurprisedTarget, 0.1f, 0.6f, 0.1f}, Pull{kSadTarget, 0.1f, 0.4f, 0.1f}};
constexpr std::array kAngry = {Pull{kAngryTarget, 0.9f, 0.85f, 0.9f}};
constexpr std::array kStrikes = {Pull{kAngryTarget, 0.9f, 0.55f, 0.9f}};
constexpr std::array kIsHit = {Pull{kAngryTarget, 0.85f, 0.2f, 0.85f}, Pull{kBlinkTarget, 0.0f, 0.65f, 0.0f}, Pull{kBlinkBottomTarget, 0.15f, 0.6f, 0.15f}};
constexpr std::array kBlocks = {Pull{kBlinkTarget, 0.9f, 0.9f, 0.9f}, Pull{kBlinkBottomTarget, 0.9f, 0.9f, 0.9f}, Pull{kAngryTarget, 0.15f, 0.15f, 0.15f}};
constexpr std::array kStartsToBlock = {Pull{kBlinkTarget, 0.0f, 0.4f, 0.9f}, Pull{kBlinkBottomTarget, 0.2f, 0.5f, 0.9f}, Pull{kAngryTarget, 0.9f, 0.5f, 0.15f}};
constexpr std::array kEndsItsBlock = {Pull{kBlinkTarget, 0.9f, 0.4f, 0.0f}, Pull{kBlinkBottomTarget, 0.9f, 0.5f, 0.2f}, Pull{kAngryTarget, 0.15f, 0.5f, 0.9f}};

struct Face {
  std::string_view clip;
  std::span<const Pull> pulls;
  bool blinks = false;
};
constexpr std::array kFaces = {
    Face{"sleep", kAsleep}, Face{"sleeptwitch1", kAsleep}, Face{"sleepinto", kFallsAsleep}, Face{"sleepoutof", kWakes}, Face{"sleepoutofquick", kWakes},
    Face{"sick", kIll}, Face{"sicktwitch1", kIll}, Face{"sickinto", kFallsIll}, Face{"sickoutof", kGetsWell}, Face{"dizzy", kDizzy},
    Face{"disappoint1", kLetDown}, Face{"cheer1", kCheers}, Face{"flirt1", kFlirts, true}, Face{"scared1", kScared}, Face{"taunt1", kAngry},
    Face{"fight_stand", kAngry}, Face{"fight_chargeup", kAngry}, Face{"fight_attack", kStrikes}, Face{"fight_hitsmall", kIsHit}, Face{"fight_hitmedium", kIsHit}, Face{"fight_hitlarge", kIsHit},
    Face{"fight_block", kBlocks}, Face{"fight_blockinto", kStartsToBlock}, Face{"fight_blockoutof", kEndsItsBlock},
};
constexpr Face kAwake{.clip = {}, .pulls = {}, .blinks = true};  // of every other clip

constexpr double kGoes = 0.25;        // the part of a clip a face comes in, and that it goes in again
constexpr double kBlinkEvery = 3.5;   // seconds, about
constexpr double kBlinkShortest = 1.2;  // a loop shorter than this would have it blink all the time
constexpr double kBlinkShuts = 0.1;   // seconds the lids take to shut
constexpr double kBlinkStays = 0.04;
constexpr double kBlinkOpens = 0.16;

float Eased(double part) {
  const double within = std::clamp(part, 0.0, 1.0);
  return static_cast<float>(within * within * (3.0 - 2.0 * within));
}

float PullAt(const Pull& pull, double share) {
  return share < 1.0 - kGoes ? std::lerp(pull.start, pull.held, Eased(share / kGoes)) : std::lerp(pull.held, pull.end, Eased((share - 1.0 + kGoes) / kGoes));
}

// How far the lids are down at a time of a clip that blinks. Every clip starts and ends with the eyes open.
float BlinkAt(double time, double seconds) {
  const double count = std::max(1.0, std::round(seconds / kBlinkEvery));
  const double each = seconds / count;
  const double since = std::fmod(time, each) - each / 2.0;
  if (since < 0.0) {
    return 0.0f;
  }
  return since < kBlinkShuts + kBlinkStays ? Eased(since / kBlinkShuts) : 1.0f - Eased((since - kBlinkShuts - kBlinkStays) / kBlinkOpens);
}

}  // namespace

void PullFace(std::string_view gameClip, SampledClip& clip) {
  const auto found = std::ranges::find(kFaces, gameClip, &Face::clip);
  const Face& face = found != kFaces.end() ? *found : kAwake;
  const size_t count = clip.shapes.size();
  const auto weigh = [&](std::string_view target, const auto& weightAt) {
    const size_t shape = static_cast<size_t>(std::ranges::find(clip.shapes, target) - clip.shapes.begin());
    for (uint32_t frame = 0; shape < count && frame < clip.frames; ++frame) {
      float& weight = clip.weights[frame * count + shape];
      weight = std::max(weight, weightAt(static_cast<double>(frame) / (clip.frames - 1)));
    }
  };
  for (const Pull& pull : face.pulls) {
    weigh(pull.target, [&pull](double share) { return PullAt(pull, share); });
  }
  if (face.blinks && clip.seconds >= kBlinkShortest) {
    for (const std::string_view lid : {kBlinkTarget, kBlinkBottomTarget}) {
      weigh(lid, [&clip](double share) { return BlinkAt(share * clip.seconds, clip.seconds); });
    }
  }
}

}  // namespace detip::native::modding::models
