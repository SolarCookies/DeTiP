#include "assets/authored/authored_rig.h"

#include <algorithm>
#include <format>
#include <numbers>
#include <utility>

namespace detip::native::assets::authored {

namespace {

constexpr std::string_view kOnlyJoint = "base";  // of a model without a skeleton, or whose bones have no one bone above them
constexpr double kHeldBy = 1e-4;                 // the least weight that is more than a rounding
constexpr double kSameBind = 1e-3;               // how far two skins' binds of a bone may be apart, in shares of their size

bool SamePlace(const Transform& a, const Transform& b) {
  const double size = 1.0 + Length(a.origin);
  return Length(a.origin - b.origin) < kSameBind * size && Length(a.axis[0] - b.axis[0]) < kSameBind * size && Length(a.axis[1] - b.axis[1]) < kSameBind * size && Length(a.axis[2] - b.axis[2]) < kSameBind * size;
}

// The nodes some vertex is held by.
std::vector<bool> HoldingNodes(const GltfFile& file) {
  std::vector<bool> holding(file.nodes.size(), false);
  for (const GltfNode& node : file.nodes) {
    if (node.mesh == kNone || node.skin == kNone) {
      continue;
    }
    const std::vector<uint32_t>& joints = file.skins[node.skin].joints;
    for (const GltfPart& part : file.meshes[node.mesh].parts) {
      for (size_t v = 0; v < part.joints.size(); ++v) {
        for (size_t i = 0; i < kInfluences; ++i) {
          if (part.weights[v][i] > kHeldBy && part.joints[v][i] < joints.size()) {
            holding[joints[part.joints[v][i]]] = true;
          }
        }
      }
    }
  }
  return holding;
}

std::string Listed(const std::vector<std::string>& names) {
  std::string list;
  for (const std::string& name : names) {
    list += std::format("{}\"{}\"", list.empty() ? "" : ", ", name);
  }
  return list;
}

}  // namespace

std::string MirrorName(std::string_view name) {
  constexpr std::pair<std::string_view, std::string_view> kEnds[] = {{".L", ".R"}, {"_L", "_R"}, {"-L", "-R"}, {".l", ".r"}, {"_l", "_r"}, {"-l", "-r"}};
  constexpr std::pair<std::string_view, std::string_view> kWords[] = {{"Left", "Right"}, {"left", "right"}, {"LEFT", "RIGHT"}, {"LF_", "RT_"}, {"L_", "R_"}, {"l_", "r_"}};
  for (const auto& [left, right] : kEnds) {
    for (const auto& [from, to] : {std::pair(left, right), std::pair(right, left)}) {
      if (name.ends_with(from)) {
        return std::string(name.substr(0, name.size() - from.size())) + std::string(to);
      }
    }
  }
  for (const auto& [left, right] : kWords) {
    for (const auto& [from, to] : {std::pair(left, right), std::pair(right, left)}) {
      if (name.starts_with(from)) {
        return std::string(to) + std::string(name.substr(from.size()));
      }
    }
  }
  return {};
}

std::array<float, 4> KeyAt(const GltfTrack& track, double time) {
  const auto after = std::ranges::upper_bound(track.times, static_cast<float>(time));
  if (after == track.times.begin()) {
    return track.keys.front();
  }
  const size_t next = static_cast<size_t>(after - track.times.begin());
  if (after == track.times.end() || track.step) {
    return track.keys[next - 1];
  }
  const std::array<float, 4>& from = track.keys[next - 1];
  const std::array<float, 4>& to = track.keys[next];
  const double t = (time - track.times[next - 1]) / (track.times[next] - track.times[next - 1]);
  if (track.path == GltfPath::kTurn) {
    const Quat turn = Slerp({from[0], from[1], from[2], from[3]}, {to[0], to[1], to[2], to[3]}, t);
    return {static_cast<float>(turn.x), static_cast<float>(turn.y), static_cast<float>(turn.z), static_cast<float>(turn.w)};
  }
  std::array<float, 4> between{};
  for (size_t part = 0; part < 3; ++part) {
    between[part] = static_cast<float>(from[part] + (to[part] - from[part]) * t);
  }
  return between;
}

bool Rig::Make(const GltfFile& file, const RigSettings& settings, Rig& out, std::vector<std::string>& notes, std::string* why) {
  out = {};
  out.file_ = &file;
  out.toGame_ = FromParts({}, {0.0, std::sin(settings.facing * std::numbers::pi / 360.0), 0.0, std::cos(settings.facing * std::numbers::pi / 360.0)}, {settings.scale, settings.scale, settings.scale});
  out.fromGame_ = Inverse(out.toGame_);
  std::vector<bool> placed(file.nodes.size(), false);
  while (out.nodeOrder_.size() < file.nodes.size()) {
    for (uint32_t i = 0; i < file.nodes.size(); ++i) {
      if (!placed[i] && (file.nodes[i].parent == kNone || placed[file.nodes[i].parent])) {
        placed[i] = true;
        out.nodeOrder_.push_back(i);
      }
    }
  }
  return out.TakeJoints(settings, notes, why);
}

bool Rig::TakeJoints(const RigSettings& settings, std::vector<std::string>& notes, std::string* why) {
  const GltfFile& file = *file_;
  bound_.assign(file.nodes.size(), false);
  toJoint_.resize(file.nodes.size());
  for (const GltfSkin& skin : file.skins) {
    for (size_t j = 0; j < skin.joints.size(); ++j) {
      const uint32_t node = skin.joints[j];
      if (bound_[node] && !SamePlace(toJoint_[node], skin.toJoint[j])) {
        *why = std::format("bone \"{}\" is bound in two ways by two meshes: apply the armature's rest pose to both, or join them", file.nodes[node].name);
        return false;
      }
      bound_[node] = true;
      toJoint_[node] = skin.toJoint[j];
    }
  }

  // A bone stays when it holds a vertex, is asked for, or has one that stays below it.
  std::vector<bool> stays = HoldingNodes(file);
  for (uint32_t i = 0; i < file.nodes.size(); ++i) {
    const std::string& name = file.nodes[i].name;
    stays[i] = bound_[i] && (stays[i] || name == settings.root || std::ranges::find(settings.keep, name) != settings.keep.end());
  }
  for (auto node = nodeOrder_.rbegin(); node != nodeOrder_.rend(); ++node) {
    for (uint32_t up = file.nodes[*node].parent; stays[*node] && up != kNone; up = file.nodes[up].parent) {
      stays[up] = stays[up] || bound_[up];
    }
  }
  std::vector<uint32_t> kept;
  std::vector<std::string> dropped;
  for (const uint32_t node : nodeOrder_) {
    if (stays[node]) {
      kept.push_back(node);
    } else if (bound_[node]) {
      dropped.push_back(file.nodes[node].name);
    }
  }
  if (!dropped.empty()) {
    notes.push_back(std::format("these bones hold no vertex and are left out: {}", Listed(dropped)));
  }
  Order(kept);
  if (joints_.size() > kMostRigJoints) {
    *why = std::format("it has {} bones that hold something, and {} is the most", joints_.size(), kMostRigJoints);
    return false;
  }

  if (!settings.root.empty()) {
    root_ = Find(settings.root);
    if (root_ == kNone) {
      *why = std::format("it has no bone \"{}\", which its movement is said to be on", settings.root);
      return false;
    }
  }
  return true;
}

// The joints by their depth, those of one depth in the file's order, which is how the game's are: it poses a far one's first
// few depths alone.
void Rig::Order(const std::vector<uint32_t>& nodes) {
  const GltfFile& file = *file_;
  std::vector<uint32_t> above(file.nodes.size(), kNone);  // by node: the nearest kept one above it
  std::vector<uint32_t> depth(file.nodes.size(), 0);
  std::vector<bool> kept(file.nodes.size(), false);
  size_t tops = 0;
  for (const uint32_t node : nodes) {
    kept[node] = true;
    for (uint32_t up = file.nodes[node].parent; up != kNone && above[node] == kNone; up = file.nodes[up].parent) {
      above[node] = kept[up] ? up : kNone;
    }
    depth[node] = above[node] == kNone ? 0 : depth[above[node]] + 1;
    tops += above[node] == kNone ? 1 : 0;
  }
  const bool ownTop = tops != 1;
  if (ownTop) {
    joints_.push_back({.name = std::string(kOnlyJoint)});
  }
  std::vector<uint32_t> order = nodes;
  std::ranges::stable_sort(order, {}, [&depth](uint32_t node) { return depth[node]; });
  jointOf_.assign(file.nodes.size(), kNone);
  depths_ = {0};
  if (ownTop) {
    depths_.push_back(1);
  }
  for (size_t i = 0; i < order.size(); ++i) {
    const uint32_t node = order[i];
    jointOf_[node] = static_cast<uint32_t>(joints_.size());
    const Transform bind = toGame_ * Inverse(toJoint_[node]);
    joints_.push_back({.name = file.nodes[node].name, .node = node, .parent = above[node] != kNone ? jointOf_[above[node]] : ownTop ? 0 : kNone, .bind = bind.origin});
    if (i + 1 == order.size() || depth[order[i + 1]] != depth[node]) {
      depths_.push_back(static_cast<uint32_t>(joints_.size()));
    }
  }
  for (const uint32_t node : nodeOrder_) {
    if (jointOf_[node] == kNone) {
      jointOf_[node] = file.nodes[node].parent != kNone ? jointOf_[file.nodes[node].parent] : 0;
    }
  }
  for (uint32_t j = 0; j < joints_.size(); ++j) {
    const std::string other = MirrorName(joints_[j].name);
    const uint32_t mirror = other.empty() ? kNone : Find(other);
    joints_[j].mirror = mirror != kNone && mirror > j ? mirror : kNone;
  }
}

uint32_t Rig::Find(std::string_view name) const {
  const auto found = std::ranges::find(joints_, name, &RigJoint::name);
  return found != joints_.end() ? static_cast<uint32_t>(found - joints_.begin()) : kNone;
}

uint32_t Rig::JointOf(uint32_t node) const {
  return jointOf_[node];
}

std::vector<Transform> Rig::PlacesOf(const GltfClip* clip, double time) const {
  const GltfFile& file = *file_;
  std::vector<GltfNode> moved;
  if (clip != nullptr) {
    moved = file.nodes;
    for (const GltfTrack& track : clip->tracks) {
      const std::array<float, 4> key = KeyAt(track, time);
      GltfNode& node = moved[track.node];
      switch (track.path) {
        case GltfPath::kTranslation: node.translation = {key[0], key[1], key[2]}; break;
        case GltfPath::kTurn: node.turn = Normalised(Quat{key[0], key[1], key[2], key[3]}); break;
        case GltfPath::kScale: node.scale = {key[0], key[1], key[2]}; break;
      }
    }
  }
  const std::vector<GltfNode>& nodes = clip != nullptr ? moved : file.nodes;
  std::vector<Transform> places(nodes.size());
  for (const uint32_t i : nodeOrder_) {
    const Transform local = FromParts(nodes[i].translation, nodes[i].turn, nodes[i].scale);
    places[i] = nodes[i].parent != kNone ? places[nodes[i].parent] * local : local;
  }
  return places;
}

std::vector<Transform> Rig::PoseOf(const GltfClip* clip, double time) const {
  const std::vector<Transform> places = PlacesOf(clip, time);
  std::vector<Transform> pose(joints_.size());
  for (size_t j = 0; j < joints_.size(); ++j) {
    if (const uint32_t node = joints_[j].node; node != kNone) {
      pose[j] = toGame_ * places[node] * toJoint_[node] * fromGame_;
    }
  }
  return pose;
}

Transform Rig::BindOf(uint32_t node) const {
  const std::vector<Transform> places = PlacesOf(nullptr, 0.0);
  const uint32_t joint = joints_[JointOf(node)].node;
  if (joint == kNone) {
    return toGame_ * places[node];
  }
  return toGame_ * Inverse(toJoint_[joint]) * Inverse(places[joint]) * places[node];
}

}  // namespace detip::native::assets::authored
