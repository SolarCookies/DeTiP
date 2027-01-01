#include "assets/authored/authored_clip.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <numbers>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/authored/glb_writer.h"
#include "core/byte_text.h"

namespace detip::native::assets::authored {

namespace {

using json = nlohmann::json;

constexpr double kSmallest = 1e-9;    // a determinant that is none
constexpr float kSameKey = 1e-6f;     // how far apart a channel's keys are for it to need more than one
constexpr double kSameHeight = 0.1;   // how far apart a clip's first and last height are for it to go up or come down
constexpr double kSameWay = 1e-3;     // the least a clip moves the model by, in the game's units, that is movement
constexpr uint32_t kFloatsPerJoint = 10;
constexpr size_t kJsonSizeAt = 12;    // where a binary glTF says how long its description is, and where that starts
constexpr size_t kJsonAt = 20;
constexpr size_t kChunkHead = 8;      // what is before the numbers after it
constexpr float kSameShare = 1e-3f;   // how far apart two shares of a shape key are to be told apart
constexpr size_t kFewKeys = 3;        // so many keys that all go the same way are carried along
constexpr size_t kMoveChannels = 10;  // the ways a clip can move the model: along three axes, about three and a rest, and three sizes

// How high the clip holds the model at a time: its root, and the bone that lifts it, over where they are bound.
double HeightOf(const Rig& rig, const std::vector<Transform>& pose, uint32_t lift) {
  const auto raised = [&](uint32_t joint) { return pose[joint].Apply(rig.Joints()[joint].bind).y - rig.Joints()[joint].bind.y; };
  return lift != kNone ? raised(lift) : raised(rig.Root());
}

// A channel's keys, one for all when they are alike.
uint32_t AddChannel(GlbWriter& writer, const std::vector<float>& keys, uint32_t width) {
  bool alike = true;
  for (size_t i = width; i < keys.size() && alike; ++i) {
    alike = std::fabs(keys[i] - keys[i % width]) < kSameKey;
  }
  return writer.AddFloats(std::span(keys).first(alike ? width : keys.size()), width);
}

// Which channels of its movement a clip has, by the game's order, and each frame's numbers for those.
json MoveData(GlbWriter& writer, const SampledClip& clip) {
  std::array<bool, 3> along{};
  for (const Vec3& at : clip.way) {
    for (size_t axis = 0; axis < 3; ++axis) {
      along[axis] = along[axis] || std::fabs(at[axis]) > kSameWay;
    }
  }
  const bool turns = !clip.turned.empty();
  std::vector<float> records;
  for (uint32_t frame = 0; frame < clip.frames; ++frame) {
    for (size_t axis = 0; axis < 3; ++axis) {
      if (along[axis]) {
        records.push_back(static_cast<float>(clip.way[frame][axis]));
      }
    }
    if (turns) {
      records.push_back(static_cast<float>(clip.turned[frame]));
    }
  }
  std::array<int, kMoveChannels> flags{};
  std::ranges::copy(along, flags.begin());
  flags[4] = turns ? 1 : 0;
  const size_t floats = records.size() / clip.frames;
  if (floats == 0) {
    return nullptr;
  }
  return {{"accessor", writer.AddFloats(records, 1)}, {"base_translation", {0.0, 0.0, 0.0}}, {"base_rotation", {0.0, 0.0, 0.0, 0.0}}, {"flags", flags}, {"is_quaternion", false}, {"inverse_frame_skip", 1.0}, {"record_floats", floats}, {"frames", clip.frames}};
}

// How far a clip has gone into a mesh's keys at a time, held before its first and after its last.
std::vector<float> SharesAt(const GltfShapeTrack& track, double time) {
  const size_t count = track.shares.size() / track.times.size();
  const size_t next = static_cast<size_t>(std::ranges::upper_bound(track.times, static_cast<float>(time)) - track.times.begin());
  const size_t from = next == 0 ? 0 : next - 1;
  const size_t to = std::min(next, track.times.size() - 1);
  const float between = track.times[to] - track.times[from];
  const float part = track.step || !(between > 0.0f) ? 0.0f : (static_cast<float>(time) - track.times[from]) / between;
  std::vector<float> shares;
  for (size_t key = 0; key < count; ++key) {
    shares.push_back(std::clamp(std::lerp(track.shares[from * count + key], track.shares[to * count + key], part), 0.0f, 1.0f));
  }
  return shares;
}

// Whether a track has all its keys go the same way, and somewhere.
bool IsCarried(const GltfShapeTrack& track) {
  const size_t count = track.shares.size() / track.times.size();
  bool goes = false;
  for (size_t at = 0; at < track.shares.size(); ++at) {
    const float share = std::clamp(track.shares[at], 0.0f, 1.0f);
    goes = goes || share > kSameShare;
    if (std::fabs(share - std::clamp(track.shares[at / count * count], 0.0f, 1.0f)) > kSameShare) {
      return false;
    }
  }
  return goes && count >= kFewKeys;
}

// The blend shapes in the form of the game's own clips; nothing for a model that has none.
json ShapeData(GlbWriter& writer, const SampledClip& clip) {
  const size_t count = clip.shapes.size();
  if (count == 0) {
    return nullptr;
  }
  std::vector<uint32_t> moved;
  for (uint32_t shape = 0; shape < count; ++shape) {
    for (size_t at = shape; at < clip.weights.size(); at += count) {
      if (clip.weights[at] != 0.0f) {
        moved.push_back(shape);
        break;
      }
    }
  }
  return {{"accessor", writer.AddFloats(clip.weights, 1)}, {"animated", moved}, {"converted", true}, {"format", "BITSTREAM32"}, {"frames", clip.frames}, {"names", clip.shapes}, {"weights_per_frame", count}};
}

int64_t IndexOrNone(uint32_t index) {
  return index != kNone ? static_cast<int64_t>(index) : -1;
}

json JointRecords(const Rig& rig) {
  const std::vector<RigJoint>& joints = rig.Joints();
  std::vector<uint32_t> child(joints.size(), kNone);
  std::vector<uint32_t> sibling(joints.size(), kNone);
  std::vector<uint32_t> last(joints.size(), kNone);
  for (uint32_t j = 0; j < joints.size(); ++j) {
    if (const uint32_t parent = joints[j].parent; parent != kNone) {
      (last[parent] == kNone ? child[parent] : sibling[last[parent]]) = j;
      last[parent] = j;
    }
  }
  json records = json::array();
  for (uint32_t j = 0; j < joints.size(); ++j) {
    const RigJoint& joint = joints[j];
    records.push_back({{"world", {joint.bind.x, joint.bind.y, joint.bind.z}}, {"parent", IndexOrNone(joint.parent)}, {"child", IndexOrNone(child[j])}, {"sibling", IndexOrNone(sibling[j])}, {"mirror", IndexOrNone(joint.mirror)}, {"lod", 0}});
  }
  return records;
}

}  // namespace

std::vector<Transform> SampledClip::PoseAt(const Rig& rig, uint32_t frame) const {
  const std::vector<RigJoint>& all = rig.Joints();
  std::vector<Transform> places(all.size());
  std::vector<Transform> pose(all.size());
  for (size_t j = 0; j < all.size(); ++j) {
    const JointFrame& at = joints[frame * all.size() + j];
    const uint32_t parent = all[j].parent;
    const Vec3 bound = parent != kNone ? all[j].bind - all[parent].bind : all[j].bind;
    const Transform local = FromParts(bound + at.moved, at.turn, at.scale);
    places[j] = parent != kNone ? places[parent] * local : local;
    pose[j] = places[j] * Moved(all[j].bind * -1.0);
  }
  return pose;
}

std::vector<double> CarriedHeights(std::span<const double> heights) {
  const double first = heights.front();
  const double last = heights.back();
  if (std::fabs(last - first) < kSameHeight) {
    return std::vector<double>(heights.size(), first);
  }
  std::vector<double> carried;
  double reached = first;
  for (const double height : heights) {
    reached = last < first ? std::max(last, std::min(reached, height)) : std::min(last, std::max(reached, height));
    carried.push_back(reached);
  }
  return carried;
}

bool SampleClip(const GltfClip& clip, const Rig& rig, const ClipSettings& settings, SampledClip& out, std::string* why) {
  out = {};
  const std::vector<RigJoint>& joints = rig.Joints();
  const double length = clip.end - clip.start;
  out.frames = std::max(2u, static_cast<uint32_t>(std::lround(std::min(length * kFrameRate, 1.0 * kMostFrames))) + 1);
  if (out.frames > kMostFrames) {
    *why = std::format("clip \"{}\" is {:.0f} seconds long, and {:.0f} is the most", clip.name, length, kMostFrames / kFrameRate);
    return false;
  }
  const uint32_t lift = settings.lift.empty() ? kNone : rig.Find(settings.lift);

  std::vector<std::vector<Transform>> poses;
  std::vector<double> heights;
  for (uint32_t frame = 0; frame < out.frames; ++frame) {
    const double share = static_cast<double>(frame) / (out.frames - 1);
    out.at.push_back(clip.start + length * (settings.backwards ? 1.0 - share : share));
    poses.push_back(rig.PoseOf(&clip, out.at.back()));
    heights.push_back(HeightOf(rig, poses.back(), lift));
  }
  // The lead is frames before the clip's own.
  const uint32_t lead = static_cast<uint32_t>(std::lround(settings.lead * settings.speed * kFrameRate));
  poses.insert(poses.begin(), lead, poses.front());
  heights.insert(heights.begin(), lead, heights.front());
  out.at.insert(out.at.begin(), lead, out.at.front());
  out.frames += lead;
  out.seconds = (out.frames - 1) / kFrameRate / settings.speed;
  double middle = 0.0;
  for (const double height : heights) {
    middle += height / out.frames;
  }

  // What the clip moves the model by goes out of the pose and into its movement.
  const Vec3 bind = joints[rig.Root()].bind;
  const Vec3 first = poses.front()[rig.Root()].Apply(bind);
  const Vec3 step = poses[lead + 1][rig.Root()].Apply(bind) - first;
  const std::vector<double> carried = CarriedHeights(heights);
  const double climb = std::fabs(carried.back() - carried.front());
  const double stretch = climb > 0.0 ? std::max(1.0, settings.least / climb) : 1.0;
  const Transform heading = FromParts({}, {0.0, std::sin(settings.heading * std::numbers::pi / 360.0), 0.0, std::cos(settings.heading * std::numbers::pi / 360.0)}, {1.0, 1.0, 1.0});
  const bool moves = settings.way == ClipWay::kTravels || settings.height == ClipHeight::kMove;
  for (uint32_t frame = 0; frame < out.frames; ++frame) {
    const Vec3 gone = poses[frame][rig.Root()].Apply(bind) - first;
    Vec3 taken = settings.way != ClipWay::kActs ? Vec3{gone.x, 0.0, gone.z} : Vec3{};
    const Vec3 led = Vec3{step.x, 0.0, step.z} * std::min(frame, lead);
    Vec3 way = settings.way == ClipWay::kTravels ? heading.Apply(taken + led) : Vec3{};
    if (settings.height == ClipHeight::kMove) {
      way.y = (carried[frame] - carried.front()) * stretch;
      taken.y = carried[frame];
    } else if (settings.height == ClipHeight::kLevel) {
      taken.y = middle;
    }
    for (Transform& joint : poses[frame]) {
      joint = Moved(taken * -1.0) * joint;
    }
    if (moves) {
      out.way.push_back(way);
    }
    if (settings.turn != 0.0) {
      out.turned.push_back(settings.turn * std::numbers::pi / 180.0 * frame / (out.frames - 1));
    }
  }

  // Each joint's own part of the pose, in its parent.
  for (const std::vector<Transform>& pose : poses) {
    std::vector<Transform> places(joints.size());
    for (size_t j = 0; j < joints.size(); ++j) {
      places[j] = pose[j] * Moved(joints[j].bind);
      const uint32_t parent = joints[j].parent;
      if (!(std::fabs(places[j].Determinant()) > kSmallest)) {
        *why = std::format("clip \"{}\" makes bone \"{}\" flat, at a scale of nothing: a small one will do", clip.name, joints[j].name);
        return false;
      }
      const Parts parts = PartsOf(parent != kNone ? Inverse(places[parent]) * places[j] : places[j]);
      const Vec3 bound = parent != kNone ? joints[j].bind - joints[parent].bind : joints[j].bind;
      // The game keeps three of a turn's four numbers and works out the last, which it takes to be above nothing.
      const double side = parts.turn.w < 0.0 ? -1.0 : 1.0;
      out.joints.push_back({.turn = {parts.turn.x * side, parts.turn.y * side, parts.turn.z * side, parts.turn.w * side}, .moved = parts.translation - bound, .scale = parts.scale});
      if (parts.skew > out.skew) {
        out.skew = parts.skew;
        out.skewed = joints[j].name;
      }
    }
  }
  return true;
}

ShapesMoved SampleShapes(const GltfClip& clip, const ShapePlan& plan, SampledClip& out) {
  const size_t count = plan.targets.size();
  out.shapes = plan.targets;
  out.weights.assign(out.frames * count, 0.0f);
  ShapesMoved done = ShapesMoved::kNone;
  for (const GltfShapeTrack& track : clip.shapes) {
    if (IsCarried(track)) {
      done = done == ShapesMoved::kNone ? ShapesMoved::kCarried : done;
      continue;
    }
    for (uint32_t frame = 0; frame < out.frames; ++frame) {
      const std::vector<float> shares = SharesAt(track, out.at[frame]);
      for (size_t key = 0; key < shares.size(); ++key) {
        const uint32_t target = plan.TargetOf(track.mesh, key);
        if (target == kNone || shares[key] < kSameShare) {
          continue;
        }
        // The same key of several meshes is one shape, and a tool may have only one of them move it.
        float& weight = out.weights[frame * count + target];
        weight = std::max(weight, shares[key]);
        done = ShapesMoved::kMoved;
      }
    }
  }
  return done;
}

std::vector<uint8_t> ClipFile(const SampledClip& clip, const Rig& rig, std::string_view name, std::string* why) {
  const std::vector<RigJoint>& joints = rig.Joints();
  GlbWriter writer;
  std::vector<float> times;
  for (uint32_t frame = 0; frame < clip.frames; ++frame) {
    times.push_back(static_cast<float>(clip.seconds * frame / (clip.frames - 1)));
  }
  const uint32_t input = writer.AddFloats(times, 1);
  json nodes = json::array();
  json channels = json::array();
  json samplers = json::array();
  json offsets = json::object();
  std::vector<uint32_t> all;
  const auto add = [&](size_t joint, const char* path, uint32_t output) {
    channels.push_back({{"sampler", samplers.size()}, {"target", {{"node", joint}, {"path", path}}}});
    samplers.push_back({{"input", input}, {"interpolation", "LINEAR"}, {"output", output}});
  };
  for (size_t j = 0; j < joints.size(); ++j) {
    std::vector<float> turns;
    std::vector<float> moved;
    std::vector<float> scales;
    for (uint32_t frame = 0; frame < clip.frames; ++frame) {
      const JointFrame& at = clip.joints[frame * joints.size() + j];
      for (const double part : {at.turn.x, at.turn.y, at.turn.z, at.turn.w}) {
        turns.push_back(static_cast<float>(part));
      }
      for (size_t axis = 0; axis < 3; ++axis) {
        moved.push_back(static_cast<float>(at.moved[axis]));
        scales.push_back(static_cast<float>(at.scale[axis]));
      }
    }
    const uint32_t parent = joints[j].parent;
    const Vec3 bound = parent != kNone ? joints[j].bind - joints[parent].bind : joints[j].bind;
    nodes.push_back({{"name", joints[j].name}, {"translation", {bound.x, bound.y, bound.z}}});
    add(j, "rotation", AddChannel(writer, turns, 4));
    add(j, "scale", AddChannel(writer, scales, 3));
    offsets[std::to_string(j)] = AddChannel(writer, moved, 3);
    all.push_back(static_cast<uint32_t>(j));
  }

  json extension = {
      {"asset", name},
      {"version", 2},
      {"kind", "animation"},
      {"duration", clip.seconds},
      {"frame_count", clip.frames},
      {"frames", clip.frames},
      {"floats_per_joint", kFloatsPerJoint},
      {"inverse_frame_skip", 1.0},
      {"joints", JointRecords(rig)},
      {"animated_joints", all},
      {"no_inherit_scale", json::array()},
      {"lod_table", rig.Depths()},
      {"translation_offsets", std::move(offsets)},
  };
  if (json move = MoveData(writer, clip); !move.is_null()) {
    extension["move_data"] = std::move(move);
  }
  if (json shapes = ShapeData(writer, clip); !shapes.is_null()) {
    extension["blend_shapes"] = std::move(shapes);
  }
  writer.root["nodes"] = std::move(nodes);
  writer.root["animations"] = json::array({{{"name", name}, {"channels", std::move(channels)}, {"samplers", std::move(samplers)}}});
  writer.root["extensionsUsed"] = json::array({"DETIP_animation"});
  writer.root["extensions"]["DETIP_animation"] = std::move(extension);
  if (!writer.Good()) {
    *why = std::format("{} has numbers that are none", name);
    return {};
  }
  return writer.Finish();
}

double GroundSpeedOf(std::span<const uint8_t> animation) {
  const auto word = [animation](size_t at) {
    uint32_t value = 0;
    if (at + sizeof(value) <= animation.size()) {
      std::memcpy(&value, animation.data() + at, sizeof(value));
    }
    return value;
  };
  const size_t jsonSize = word(kJsonSizeAt);
  if (jsonSize == 0 || kJsonAt + jsonSize > animation.size()) {
    return 0.0;
  }
  const auto text = animation.subspan(kJsonAt, jsonSize);
  const json file = json::parse(TextOf(text), nullptr, false);
  if (file.is_discarded() || !file.contains("/extensions/DETIP_animation/move_data"_json_pointer)) {
    return 0.0;
  }
  try {
    const json& extension = file["extensions"]["DETIP_animation"];
    const json& move = extension["move_data"];
    const json& accessor = file.at("accessors").at(move.at("accessor").get<size_t>());
    const json& view = file.at("bufferViews").at(accessor.at("bufferView").get<size_t>());
    const size_t width = move.at("record_floats").get<size_t>();
    const size_t count = accessor.at("count").get<size_t>();
    const size_t start = kJsonAt + jsonSize + kChunkHead + view.value("byteOffset", size_t{0}) + accessor.value("byteOffset", size_t{0});
    const double seconds = extension.at("duration").get<double>();
    if (count < width || !(seconds > 0.0)) {
      return 0.0;
    }
    // A record has a number for each way the clip moves in, in their order: along x, y and z, then the rest.
    std::array<double, 3> gone{};
    size_t at = 0;
    for (size_t axis = 0; axis < gone.size(); ++axis) {
      if (move.at("flags").at(axis).get<int>() != 0) {
        gone[axis] = std::bit_cast<float>(word(start + (count - width + at) * sizeof(float))) - std::bit_cast<float>(word(start + at * sizeof(float)));
        ++at;
      }
    }
    return std::hypot(gone[0], gone[2]) / seconds;
  } catch (const json::exception&) {
    return 0.0;
  }
}

}  // namespace detip::native::assets::authored
