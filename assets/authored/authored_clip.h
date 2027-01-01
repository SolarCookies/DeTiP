#pragma once

// An author's clip as an animation of the game's (docs/native_fabric_models.md, 5): each bone's turn, place and size a frame,
// and what the clip moves the whole model by, which the game keeps apart from the pose and moves the pinata with.

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/authored/authored_rig.h"
#include "assets/authored/authored_shape.h"

namespace detip::native::assets::authored {

// What is done with how high a clip carries the model. The game flies a pinata at a height of its own, so a clip made from the
// ground up has to give that up, or it would be there twice.
enum class ClipHeight : uint8_t {
  kKeep,   // it is part of the pose
  kLevel,  // the clip is in the air all through: its middle height is taken out
  kMove,   // it goes up or comes down: the way there is movement, and a crouch before it or a bounce after it part of the pose
};

// What is done with the way a clip's root goes over the ground.
enum class ClipWay : uint8_t {
  kActs,     // it is acting, and stays in the pose
  kTravels,  // it is movement: the game moves the pinata by it
  kStays,    // it is left out: the clip is played on the spot
};

struct ClipSettings {
  ClipWay way = ClipWay::kActs;
  double heading = 0.0;       // degrees its movement is turned by, counter clockwise from above: a walk ahead as one to a side
  double turn = 0.0;          // degrees it turns the pinata by from its start to its end, counter clockwise from above
  ClipHeight height = ClipHeight::kKeep;
  std::string lift = {};      // the bone whose height is the model's, beside the root
  bool backwards = false;     // played from its end to its start
  double speed = 1.0;         // how many times as fast as it was made
  double least = 0.0;         // the least a clip that comes down or goes up covers, in the game's units; one of less is stretched to it
  double lead = 0.0;          // seconds its first pose is held for before it starts, going on over the ground as it does then
};

// The rate a clip is sampled at. Every clip of the game's is 60 a second; a slower one is the same between its frames.
inline constexpr double kFrameRate = 30.0;
inline constexpr uint32_t kMostFrames = 1800;

struct JointFrame {
  Quat turn;
  Vec3 moved;  // from where it is bound, in its parent
  Vec3 scale = {1.0, 1.0, 1.0};
};

struct SampledClip {
  double seconds = 0.0;
  uint32_t frames = 0;
  std::vector<double> at;          // the time in the author's clip that each frame is of
  std::vector<JointFrame> joints;  // every joint of a frame, then those of the next
  std::vector<Vec3> way;           // where the model has gone to by each frame; empty for a clip that does not move it
  std::vector<double> turned;      // and how far it has turned, in radians; empty for one that does not turn it
  double skew = 0.0;               // the most a bone is out of square, which the game cannot show, and which it is
  std::string skewed;
  std::vector<std::string> shapes;  // every blend shape of the model, also those the clip leaves alone, or one would stay as the clip before left it
  std::vector<float> weights;       // each of them for a frame, then those of the next

  // Where a frame moves each joint's vertices to from where they are bound, without the clip's movement.
  std::vector<Transform> PoseAt(const Rig& rig, uint32_t frame) const;
};

// The part of a clip's heights that is movement when it goes up or comes down: from the first straight to the last, never
// back and never past either, so a crouch or a bounce is not in it. All one height for a clip that ends as high as it starts.
std::vector<double> CarriedHeights(std::span<const double> heights);

// False with *why for a clip the game cannot have.
bool SampleClip(const GltfClip& clip, const Rig& rig, const ClipSettings& settings, SampledClip& out, std::string* why);

// What a clip does with its model's shape keys.
enum class ShapesMoved : uint8_t {
  kNone,     // nothing
  kMoved,    // it has them go where it says
  kCarried,  // it has all of them go the same way at once: what drives them in the author's tool was carried along with the model, and it is left out
};
// Fills in the blend shapes of a sampled clip from the author's.
ShapesMoved SampleShapes(const GltfClip& clip, const ShapePlan& plan, SampledClip& out);

// The clip as the animation asset called `name`; empty with *why when its numbers are none.
std::vector<uint8_t> ClipFile(const SampledClip& clip, const Rig& rig, std::string_view name, std::string* why);

// How far an animation asset, the game's or one made here, goes over the ground in a second, in its own units; 0 for one that
// stays where it is or is no animation.
double GroundSpeedOf(std::span<const uint8_t> animation);

}  // namespace detip::native::assets::authored
