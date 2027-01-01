#pragma once

// What a pinata of a mod's own model looks at things with (docs/native_fabric_models.md, 3). The game turns the head and the
// eyes of its pinatas to the player's pointer, to food and to each other, over whatever clip is playing. Which bones it turns
// and how far is in an asset beside each of its models, a skeleton asset, which this makes.

#include <map>
#include <string>
#include <string_view>

namespace detip::native::modding::models {

// How far a part turns from where the clip has it, in degrees.
struct Gaze {
  double side = 0.0;   // to the left, and as far to the right
  double up = 0.0;
  double down = 0.0;
  double speed = 0.0;  // how fast, in the game's measure: its own heads are 2 to 5
};

inline constexpr double kMostGaze = 90.0;
inline constexpr double kFastestGaze = 20.0;

// The parts that can turn, by the rig's names for them, each as most of the game's pinatas have it. A head and eyes turn
// without being asked to: what else is on a back or a neck, as wings, would turn with it.
bool CanGaze(std::string_view role);
bool GazesByItself(std::string_view role);
Gaze GazeOf(std::string_view role);

// The skeleton asset's file for the parts that turn, by their roles. Empty for none.
std::string GazeFile(std::string_view asset, const std::map<std::string, Gaze>& parts);

}  // namespace detip::native::modding::models
