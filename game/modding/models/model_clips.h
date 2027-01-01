#pragma once

// The clips the game plays on a pinata and what each means there (docs/native_fabric_models.md, 6): whether it moves the
// pinata, and what is played for one a model does not have. The game leaves a clip that is missing out of the pinata's table,
// and what asks for it then stands in its last pose or waits for an end that never comes.

#include <cstdint>
#include <span>
#include <string_view>

#include "assets/authored/authored_clip.h"

namespace detip::native::modding::models {

using assets::authored::ClipHeight;
using assets::authored::ClipWay;

// One of the game's clips to play in place of another, and what is done to it for that.
struct StandIn {
  std::string_view clip;
  bool backwards = false;
  double heading = 0.0;  // degrees its way is turned by
  bool stays = false;    // without its way
};

struct GameClip {
  std::string_view name;
  ClipWay way = ClipWay::kActs;
  ClipHeight height = ClipHeight::kKeep;
  double turn = 0.0;                  // degrees, counter clockwise from above
  bool flies = false;                 // only a pinata that flies has it
  double lead = 0.0;                  // seconds the clip before it still has a hand in where the pinata goes, for one that has to come down all its way
  std::span<const StandIn> standIns;  // the first the model has is the one; after them comes `stand1`, which every model has
};

inline constexpr std::string_view kStandClip = "stand1";
inline constexpr std::string_view kFlyClip = "fly";

// The clips every pinata of the game's has, or nearly every one, and those of all that fly.
std::span<const GameClip> GameClips();
// What is known of a clip; for one that is not in the list, an act on the spot with nothing in its place.
GameClip GameClipNamed(std::string_view name);

}  // namespace detip::native::modding::models
