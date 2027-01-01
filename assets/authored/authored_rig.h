#pragma once

// An author's skeleton as the game's: the bones that hold something, in the order and with the binds the game's own have
// (docs/native_fabric_models.md, 3).
//
// The game keeps a bone's bind as a place alone, with no turn, and a pose as what each bone does from there. An author's bones
// lie along their limbs, each with a turn of its own. Both say the same of a vertex: how far it is moved from where it was
// bound. So a pose is taken as that, for each bone (PoseOf), and the game's bones are given what comes to the same.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/authored/gltf_file.h"

namespace detip::native::assets::authored {

// The most joints any model of the game's has, the hunter's.
inline constexpr size_t kMostRigJoints = 126;

struct RigSettings {
  double scale = 1.0;                // the game's units in one of the file's
  double facing = 0.0;               // degrees the model is turned about up, counter clockwise from above, to face the game's way (+z)
  std::string root = {};             // the bone a clip's movement is on, the topmost when empty
  std::vector<std::string> keep = {};  // bones to keep though they hold no vertex, for what is put on them
};

struct RigJoint {
  std::string name;
  uint32_t node = kNone;    // kNone for one the file does not have
  uint32_t parent = kNone;  // before it in the list
  uint32_t mirror = kNone;  // the bone of the other side, said by the first of the two alone as the game's are
  Vec3 bind = {};           // in the game's units, in the model
};

class Rig {
 public:
  // False with *why for a skeleton the game cannot have. A file without a skin has one bone, which everything is on.
  static bool Make(const GltfFile& file, const RigSettings& settings, Rig& out, std::vector<std::string>& notes, std::string* why);

  const std::vector<RigJoint>& Joints() const { return joints_; }
  // The joint of that name, kNone for none.
  uint32_t Find(std::string_view name) const;
  // The joint a node is, or the nearest above it; the first for a node under none.
  uint32_t JointOf(uint32_t node) const;
  // The joint a clip's movement is on.
  uint32_t Root() const { return root_; }
  // How many joints are less deep than each depth, the last being all of them: what the game leaves out of a pose from afar.
  const std::vector<uint32_t>& Depths() const { return depths_; }

  // A point of the file, where a skin was bound, in the game's units.
  const Transform& ToGame() const { return toGame_; }
  // Where a mesh that is on a node and has no skin is bound, as if it had one.
  Transform BindOf(uint32_t node) const;

  // Where each joint's vertices are moved to from where they are bound, at a time of a clip; without a clip as the file stands.
  std::vector<Transform> PoseOf(const GltfClip* clip, double time) const;

 private:
  bool TakeJoints(const RigSettings& settings, std::vector<std::string>& notes, std::string* why);
  void Order(const std::vector<uint32_t>& nodes);
  std::vector<Transform> PlacesOf(const GltfClip* clip, double time) const;

  const GltfFile* file_ = nullptr;
  std::vector<uint32_t> nodeOrder_;   // each node after its parent
  std::vector<bool> bound_;           // by node: whether a skin binds it
  std::vector<Transform> toJoint_;    // by node, for the bound ones
  std::vector<RigJoint> joints_;
  std::vector<uint32_t> depths_;
  std::vector<uint32_t> jointOf_;     // by node
  uint32_t root_ = 0;
  Transform toGame_;
  Transform fromGame_;
};

// The name of the bone on the other side, as Blender and most others say it ("Wing.L", "wing_l", "LeftWing"); empty for a name
// with no side.
std::string MirrorName(std::string_view name);

// The key of a track at a time, held before its first and after its last.
std::array<float, 4> KeyAt(const GltfTrack& track, double time);

}  // namespace detip::native::assets::authored
