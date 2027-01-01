#pragma once

// Where the parts of a pinata's body are, and how what was made to be worn on one body is put on another
// (docs/native_fabric_models.md, 8). The game has every accessory once for each of its species, bound to that species' joints
// and as large as its head or its feet. A mod's own model wears those of the species it is like: each joint they are bound to
// has one of the model's own in its place, and what hangs on it is moved and sized from the one part to the other.

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "assets/authored/authored_math.h"
#include "assets/authored/authored_mesh.h"
#include "assets/authored/authored_rig.h"

namespace detip::native::assets::authored {

struct Ball {
  Vec3 centre;
  double radius = 0.0;
};

// A body where it is bound, in the game's units, facing z.
struct BodyShape {
  std::vector<Box> joints;  // by joint, the box of what it holds more than any other does
  // Where the same is as the body stands. An author binds a model with its legs or arms stretched out as often as not, the
  // game's stand as they are bound and have none of these.
  std::vector<Box> standing;
  std::vector<Transform> stance;  // what takes each joint's vertices there
  std::vector<uint32_t> parents;
  Ball head;
  Ball body;
  // The joints the game knows by what they are (JointRoles), kNone for one it has not.
  uint32_t headJoint = kNone;
  uint32_t bodyJoint = 0;
  uint32_t jawJoint = kNone;
  uint32_t rightEyeJoint = kNone;
  uint32_t leftEyeJoint = kNone;

  Box Whole() const;
  // The same body as it stands: its joints' boxes and its body are where they are then.
  BodyShape Stood() const;
};

// The box of a model's head, and of its body without the head and without what it has on both sides.
Box HeadBoxOf(std::span<const Piece> pieces, const Rig& rig, const std::map<std::string, uint32_t>& roles);
Box BodyBoxOf(std::span<const Piece> pieces, const Rig& rig, const std::map<std::string, uint32_t>& roles);
// As large as the game's own spheres of a head or a body are.
Ball BallIn(const Box& box);

// The shape of an author's model; `roles` are its joints by JointRole::name, `stance` is its pose as it stands (SampledClip::PoseAt).
BodyShape ShapeOf(std::span<const Piece> pieces, const Rig& rig, const std::map<std::string, uint32_t>& roles, std::vector<Transform> stance);
// The shape of one of the game's models, read from its file. None with *why for a file that has no body in it.
std::optional<BodyShape> ReadShape(std::span<const uint8_t> file, std::string* why);

// The parts of a body that something is worn on.
enum class WornPart { kHead, kBody, kLimb };

// What a thing on the head goes by: the head as a whole as a hat does, or the eyes, as glasses, a nose or a beard do.
enum class WornBy { kHead, kEyes };

// What holds what one joint of the first body holds, on the second.
struct WornJoint {
  WornPart part = WornPart::kBody;
  uint32_t joint = 0;  // the second body's
  double size = 1.0;   // where p was on the first body it is at p * size + move on the second
  Vec3 move;
  Vec3 centre;          // the middle of the second body's part, what is made larger stays around
  Transform held = {};  // from there to where the joint is bound, for a part that is not bound as it stands

  // Larger or smaller around the part's middle, then moved, by an author who knows better.
  void Adjust(double bySize, const Vec3& by);
};
// By the first body's joints.
std::vector<WornJoint> FitWorn(const BodyShape& from, const BodyShape& to, WornBy by);

}  // namespace detip::native::assets::authored
