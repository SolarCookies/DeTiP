// The animation loader: an animation asset (aid_anim_<name>), installed as anim/<name>.glb by the installer's animation
// converter (install/animations.cpp, docs/native_install.md 2.5 and 10.4, Anim), given to the game as the anim
// library's native record anim::animBase (lib/anim/anim_types.h) and everything it points at, filled by name from the
// glb's DETIP_animation extension (version 2) and the accessors it and the clip name:
//
//   animBase         "animation", the version the anim library checks, duration, numJoints, numFrames, the floats a
//                    joint record (10), the blend shape count, the frame step; the joints' and the extra channels'
//                    streams, the root motion, the scale inheritance bits, the four symbol tables, the pose and the
//                    LOD table
//   frameDataPtr     QUAT_UNCOMPRESSED: a frame's joints one after the other, each its rotation's x, y, z and w (the
//                    clip's rotation keys; the decoder rebuilds w from x, y and z), its translation offset (the
//                    extension's translation_offsets: the bitstream codec's decoded offsets, which the skeleton adds to
//                    the bind position) and its scale (the clip's scale keys); a channel of one key holds every frame.
//                    The joints the stream animates are its animated bits (animated_joints), so blends see what the
//                    bitstream decoder showed them
//   extraChannelDataPtr  UNCOMPRESSED: the blend shape weights a frame, their animated bits (the extension's
//                    blend_shapes); no data without blend shapes
//   moveDataPtr      the root motion as stored (move_data), when the animation has one
//   pose             "pose": the joints (skeletonJoint: the node's translation as the bind position, the extension's
//                    world position, parent, child, sibling, mirror and LOD byte, its own index), the joint and blend
//                    shape names as symbol tables (the pose's own blend shapes, pose_blend_shapes, where they are not
//                    the animation's)
//   symbols          the joint names, the blend shape names (each symbol's data its index) and two empty tables
//
// The installed glb holds the bitstream codecs' values at each frame; the streams here are the anim library's
// uncompressed codecs, whose decoders interpolate those values (docs/native_install.md 2.5). What the converter checks
// is alike for every retail animation (no custom channels, texanim drivers or reference poses, plain symbol tables) is
// built so. A joint's orientation, which the data leaves unset and no reader reads, is zero.

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/anim_glb.h"
#include "assets/loaders/glb_reader.h"
#include "assets/loaders/json_flat.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "lib/anim/anim_types.h"
#include "lib/skeleton/skeleton_types.h"
#include "lib/symboltable/symboltable_types.h"

namespace detip::native::assets {

namespace {

using json_flat::Value;

constexpr const char* kExtension = "DETIP_animation";
constexpr uint32_t kExtensionVersion = 2;

constexpr char kAnimIdentifier[] = "animation";
constexpr char kPoseIdentifier[] = "pose";
constexpr char kVersion[] = "19.12.06.0036";  // what animInitCallback accepts
constexpr char kJointFormat[] = "QUAT_UNCOMPRESSED";
constexpr char kExtraFormat[] = "UNCOMPRESSED";

constexpr uint32_t kFloatsPerJoint = 10;  // rotation x, y, z, w, translation offset x, y, z, scale x, y, z
constexpr uint32_t kRotation = 0, kTranslation = 4, kScale = 7;
constexpr uint32_t kSymbolTables = 4, kSymbolsJoints = 0, kSymbolsBlendShapes = 1;
constexpr uint32_t kMoveChannels = 10;
constexpr uint16_t kNone16 = 0xFFFF;

// One block holding the record and everything it points at, laid out first (Reserve gives each part its offset) and
// then allocated cleared, so every Ptr points into the native allocator's memory.
class Block {
 public:
  template <typename T>
  size_t Reserve(size_t count) {
    size_ = (size_ + alignof(T) - 1) / alignof(T) * alignof(T);
    const size_t at = size_;
    size_ += sizeof(T) * count;
    return at;
  }
  bool Allocate() {
    base_ = static_cast<uint8_t*>(AllocateCleared(size_ == 0 ? 1 : size_));
    return base_ != nullptr;
  }
  template <typename T>
  T* At(size_t offset) const {
    return reinterpret_cast<T*>(base_ + offset);
  }
  uint8_t* base() const { return base_; }
  size_t size() const { return size_; }

 private:
  size_t size_ = 0;
  uint8_t* base_ = nullptr;
};

// A copy of text into a char array (its zero kept).
template <size_t N>
void Text(char (&out)[N], std::string_view text) {
  std::memcpy(out, text.data(), std::min(text.size(), N - 1));
}

// What the glb gives, read before the block is laid out.
struct Joint {
  std::string name;
  float position[3] = {};
  float world[3] = {};
  uint16_t parent = kNone16, child = kNone16, sibling = kNone16, mirror = kNone16;
  uint8_t lod = 0;
};

struct Move {
  float baseTranslation[3] = {};
  float baseRotation[4] = {};
  uint8_t flags[kMoveChannels] = {};
  bool isQuat = false;
  float inverseFrameSkip = 0.0f;
  uint32_t recordFloats = 0;
  std::vector<float> keys;
};

// A joint's part of the joint stream: its channel's floats a frame and where they go among the joint's floats.
struct JointPart {
  uint32_t width;
  uint32_t at;
  const char* what;
};

constexpr JointPart kJointParts[] = {{4, kRotation, "a rotation channel"}, {3, kTranslation, "a translation offset"}, {3, kScale, "a scale channel"}};
constexpr size_t kJointPartCount = std::size(kJointParts);

struct Source {
  float duration = 0.0f;
  uint32_t frameCount = 0;
  uint32_t frames = 0;  // the joint stream's
  uint32_t floatsPerJoint = 0;
  float inverseFrameSkip = 0.0f;
  std::vector<Joint> joints;
  // Each joint's parts (kJointParts) as their keys' bytes in the glb's binary chunk, one key a frame or one for all;
  // written into the record's stream by Build, so the glb outlives the build.
  std::vector<std::array<std::span<const uint8_t>, kJointPartCount>> jointKeys;
  std::vector<uint32_t> animatedJoints;
  std::vector<uint32_t> noInheritScale;
  std::vector<std::string> blendNames;      // the animation's blend shapes, its weights' order
  std::vector<std::string> poseBlendNames;  // the pose's (pose_blend_shapes when they differ, else the same)
  std::vector<float> weights;  // frames * blend shapes
  std::vector<uint32_t> animatedWeights;
  std::vector<uint16_t> lodTable;
  bool hasMove = false;
  Move move;
};

// Reads the extension's fields, noting the first problem.
class Reader {
 public:
  Reader(const glb::Glb& glb, std::string where) : glb_(glb), where_(std::move(where)) {}

  Value Field(Value object, std::string_view name, bool (Value::*is)() const, std::string_view what) {
    const Value found = object.Find(name);
    if (!(found.*is)()) {
      Fail(std::format("\"{}\" is missing or not {}", name, what));
      return {};
    }
    return found;
  }
  float Float(Value object, std::string_view name) {
    return Field(object, name, &Value::IsNumber, "a number").Float();
  }
  uint32_t Unsigned(Value object, std::string_view name) {
    return Field(object, name, &Value::IsUnsigned, "a whole number").U32();
  }
  // A joint index of the extension, -1 for none.
  uint16_t Index16(Value object, std::string_view name) {
    const Value value = Field(object, name, &Value::IsInteger, "a whole number");
    if (value.IsMissing()) {
      return kNone16;
    }
    const int64_t index = value.I64();
    if (index < -1 || index > 0xFFFF) {
      Fail(std::format("\"{}\" is {}, not a joint index or -1", name, index));
      return kNone16;
    }
    return index < 0 ? kNone16 : uint16_t(index);
  }
  template <size_t N>
  void FloatList(Value object, std::string_view name, float (&out)[N]) {
    const Value list = Field(object, name, &Value::IsArray, "a list");
    bool numbers = list.Size() == N;
    for (const Value value : list) {
      numbers = numbers && value.IsNumber();
    }
    if (!numbers) {
      Fail(std::format("\"{}\" is not a list of {} numbers", name, N));
      return;
    }
    for (uint32_t i = 0; i < N; ++i) {
      out[i] = list[i].Float();
    }
  }
  std::vector<uint32_t> UnsignedList(Value object, std::string_view name, uint32_t below) {
    std::vector<uint32_t> out;
    const Value list = Field(object, name, &Value::IsArray, "a list");
    out.reserve(list.Size());
    for (const Value value : list) {
      if (!value.IsUnsigned() || value.U64() >= below) {
        Fail(std::format("\"{}\" holds {}, which is not below {}", name, value.Describe(), below));
        break;
      }
      out.push_back(value.U32());
    }
    return out;
  }
  // An accessor's floats left in the binary chunk, `components` an element, `count` elements or one; `what` (a joint's
  // part) named in the problem.
  bool JointKeys(Value accessor, const JointPart& part, uint32_t count, uint32_t joint, std::span<const uint8_t>* out) {
    uint32_t got = 0;
    if (!glb::FloatBytes(glb_, accessor, part.width, out, &got) || !(got == count || got == 1)) {
      Fail(std::format("joint {}'s {} is not an accessor of {} elements of {} floats", joint, part.what, count, part.width));
      return false;
    }
    return true;
  }
  // An accessor's floats, `components` an element, exactly `count` elements (or, with orOne, one).
  bool Keys(Value accessor, uint32_t components, uint32_t count, bool orOne, std::vector<float>& out, std::string_view what) {
    uint32_t got = 0;
    out.clear();
    if (!glb::Floats(glb_, accessor, components, out, &got) || !(got == count || (orOne && got == 1))) {
      Fail(std::format("{} is not an accessor of {} elements of {} floats", what, count, components));
      return false;
    }
    return true;
  }

  void Fail(std::string why) {
    if (problem_.empty()) {
      problem_ = std::format("{}: {}", where_, why);
    }
  }
  const std::string& problem() const { return problem_; }

 private:
  const glb::Glb& glb_;
  std::string where_;
  std::string problem_;
};

// The list `key` of an object, a missing value when it has none (so a loop over it does nothing).
Value List(Value object, std::string_view key) {
  const Value list = object.Find(key);
  return list.IsArray() ? list : Value();
}

// The clip's channels by joint and path: their sampler's output accessor.
struct Channels {
  std::vector<Value> rotation, translation, scale;
};

bool ReadChannels(Value document, uint32_t joints, Channels& out, Reader& read) {
  out.rotation.assign(joints, Value());
  out.translation.assign(joints, Value());
  out.scale.assign(joints, Value());
  const Value animations = List(document, "animations");
  if (animations.Size() != 1) {
    read.Fail("the glb does not hold exactly one clip");
    return false;
  }
  const Value samplers = List(animations[0], "samplers");
  for (const Value channel : List(animations[0], "channels")) {
    const Value target = channel.Find("target");
    const uint64_t node = target.U64Or("node", joints);
    const std::string_view path = target.StringOr("path", "");
    const uint64_t sampler = channel.U64Or("sampler", samplers.Size());
    if (node >= joints || sampler >= samplers.Size()) {
      read.Fail("a channel names a node or sampler the glb lacks");
      return false;
    }
    Value* slot = path == "rotation" ? &out.rotation[node] : path == "translation" ? &out.translation[node] : path == "scale" ? &out.scale[node] : nullptr;
    if (slot == nullptr) {
      read.Fail(std::format("a channel's path \"{}\" is none of rotation, translation and scale", path));
      return false;
    }
    *slot = samplers[uint32_t(sampler)].Find("output");
  }
  return true;
}

// The glb read into the source: the joints, the frames of the joint stream, the weights, the root motion.
bool ReadSource(const glb::Glb& glb, Source& src, Reader& read) {
  const Value root = glb.document.Root();
  const Value ext = root.Find("extensions").Find(kExtension);
  if (!ext.IsObject()) {
    read.Fail(std::format("the glb has no {} extension", kExtension));
    return false;
  }
  if (ext.U32Or("version", 0) != kExtensionVersion) {
    read.Fail(std::format("its {} is version {}, this loader reads {}: install the animations again (--redo animations)", kExtension, ext.U32Or("version", 0), kExtensionVersion));
    return false;
  }
  if (ext.StringOr("kind", "") != kAnimIdentifier) {
    read.Fail("it is not an animation (a pose alone)");
    return false;
  }
  src.duration = read.Float(ext, "duration");
  src.frameCount = read.Unsigned(ext, "frame_count");
  src.frames = read.Unsigned(ext, "frames");
  src.floatsPerJoint = read.Unsigned(ext, "floats_per_joint");
  src.inverseFrameSkip = read.Float(ext, "inverse_frame_skip");
  if (src.floatsPerJoint != kFloatsPerJoint || src.frames != src.frameCount || src.frames == 0) {
    read.Fail(std::format("it has {} floats a joint and {} frames ({} in its stream); this loader builds {} floats a joint and one stream frame a frame", src.floatsPerJoint, src.frameCount, src.frames, kFloatsPerJoint));
    return false;
  }

  // The joints: the glb's nodes (name, bind position) and the extension's joint records.
  const Value nodes = List(root, "nodes");
  const Value joints = read.Field(ext, "joints", &Value::IsArray, "a list");
  if (joints.IsMissing() || joints.Size() != nodes.Size() || nodes.Size() == 0 || nodes.Size() >= kNone16) {
    read.Fail("its joints and its nodes differ in number");
    return false;
  }
  const uint32_t count = nodes.Size();
  src.joints.resize(count);
  for (uint32_t j = 0; j < count; ++j) {
    Joint& joint = src.joints[j];
    joint.name = std::string(nodes[j].StringOr("name", ""));
    read.FloatList(nodes[j], "translation", joint.position);
    const Value record = joints[j];
    read.FloatList(record, "world", joint.world);
    joint.parent = read.Index16(record, "parent");
    joint.child = read.Index16(record, "child");
    joint.sibling = read.Index16(record, "sibling");
    joint.mirror = read.Index16(record, "mirror");
    joint.lod = uint8_t(read.Unsigned(record, "lod"));
  }
  src.noInheritScale = ext.Contains("no_inherit_scale") ? read.UnsignedList(ext, "no_inherit_scale", count) : std::vector<uint32_t>{};
  src.animatedJoints = read.UnsignedList(ext, "animated_joints", count);
  if (ext.Contains("lod_table")) {
    for (const uint32_t level : read.UnsignedList(ext, "lod_table", count + 1)) {
      src.lodTable.push_back(uint16_t(level));
    }
  }

  // The joint stream: a frame's joints, each rotation, translation offset and scale.
  Channels channels;
  if (!ReadChannels(root, count, channels, read)) {
    return false;
  }
  const Value offsets = read.Field(ext, "translation_offsets", &Value::IsObject, "an object");
  if (offsets.IsMissing()) {
    return false;
  }
  // The offsets are keyed by the joint's number written out ("0", "1", ...); a key given twice keeps its last.
  std::vector<Value> offsetOf(count);
  for (const Value offset : offsets) {
    uint32_t joint = 0;
    const std::string_view key = offset.Key();
    const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), joint);
    if (error == std::errc() && end == key.data() + key.size() && joint < count && std::to_string(joint) == key) {
      offsetOf[joint] = offset;
    }
  }
  src.jointKeys.resize(count);
  for (uint32_t j = 0; j < count; ++j) {
    const Value accessors[kJointPartCount] = {channels.rotation[j], offsetOf[j], channels.scale[j]};
    for (size_t p = 0; p < kJointPartCount; ++p) {
      if (!read.JointKeys(accessors[p], kJointParts[p], src.frames, j, &src.jointKeys[j][p])) {
        return false;
      }
    }
  }

  // The blend shape weights.
  if (const Value blend = ext.Find("blend_shapes"); !blend.IsMissing()) {
    for (const Value name : List(blend, "names")) {
      src.blendNames.push_back(std::string(name.String()));
    }
    const uint32_t shapes = uint32_t(src.blendNames.size());
    if (!blend.BoolOr("converted", false) || blend.U32Or("weights_per_frame", 0) != shapes || blend.U32Or("frames", 0) != src.frames) {
      read.Fail("its blend shape weights are not installed, one a shape a frame");
      return false;
    }
    if (!read.Keys(blend.Find("accessor"), 1, src.frames * shapes, false, src.weights, "the blend shape weights")) {
      return false;
    }
    src.animatedWeights = read.UnsignedList(blend, "animated", shapes);
  }
  src.poseBlendNames = src.blendNames;
  if (const Value pose = ext.Find("pose_blend_shapes"); !pose.IsMissing()) {
    bool names = pose.IsArray();
    for (const Value name : pose) {
      names = names && name.IsString();
    }
    if (!names) {
      read.Fail("\"pose_blend_shapes\" is not a list of names");
      return false;
    }
    src.poseBlendNames.clear();
    for (const Value name : pose) {
      src.poseBlendNames.push_back(std::string(name.String()));
    }
  }

  // The root motion.
  if (const Value move = ext.Find("move_data"); !move.IsMissing()) {
    src.hasMove = true;
    Move& m = src.move;
    read.FloatList(move, "base_translation", m.baseTranslation);
    read.FloatList(move, "base_rotation", m.baseRotation);
    const std::vector<uint32_t> flags = read.UnsignedList(move, "flags", 256);
    if (flags.size() != kMoveChannels) {
      read.Fail("its root motion's flags are not 10");
      return false;
    }
    std::copy(flags.begin(), flags.end(), m.flags);
    m.isQuat = move.BoolOr("is_quaternion", false);
    m.recordFloats = read.Unsigned(move, "record_floats");
    m.inverseFrameSkip = read.Float(move, "inverse_frame_skip");
    if (move.Contains("accessor") && !read.Keys(move.Find("accessor"), 1, src.frameCount * m.recordFloats, false, m.keys, "the root motion")) {
      return false;
    }
  }
  return read.problem().empty();
}

// A symbol table of the names (each symbol's data its index, no short names, no hash indexes) laid out in the block.
struct TableLayout {
  size_t table = 0;
  size_t symbols = 0;
};

TableLayout ReserveTable(Block& block, size_t names) {
  TableLayout layout;
  layout.table = block.Reserve<symboltable::symboltable>(1);
  layout.symbols = block.Reserve<symboltable::symbol>(names);
  return layout;
}

symboltable::symboltable* FillTable(const Block& block, const TableLayout& layout, const std::vector<std::string>& names, const std::vector<const char*>& texts) {
  auto* table = block.At<symboltable::symboltable>(layout.table);
  auto* symbols = block.At<symboltable::symbol>(layout.symbols);
  table->numSymbols = uint32_t(names.size());
  table->symbols = names.empty() ? nullptr : symbols;
  for (size_t i = 0; i < names.size(); ++i) {
    symbols[i].longName = texts[i];
    symbols[i].data = uint32_t(i);
  }
  return table;
}

// The joint stream written frame by frame, each joint's rotation, translation offset and scale in turn, from the keys
// left in the glb (a part of one key holds it for every frame).
void WriteJointFrames(const Source& src, float* out) {
  const uint32_t joints = uint32_t(src.joints.size());
  for (uint32_t f = 0; f < src.frames; ++f) {
    for (uint32_t j = 0; j < joints; ++j) {
      float* const to = out + (size_t(f) * joints + j) * kFloatsPerJoint;
      for (size_t p = 0; p < kJointPartCount; ++p) {
        const std::span<const uint8_t> keys = src.jointKeys[j][p];
        const size_t bytes = kJointParts[p].width * sizeof(float);
        std::memcpy(to + kJointParts[p].at, keys.data() + (keys.size() == bytes ? 0 : size_t(f) * bytes), bytes);
      }
    }
  }
}

// Bits, most significant first (as math::mathBitSet sets them), for the indices given.
void SetBits(uint8_t* bits, const std::vector<uint32_t>& indices) {
  for (const uint32_t index : indices) {
    bits[index >> 3] = static_cast<uint8_t>(bits[index >> 3] | (0x80u >> (index & 7)));
  }
}

// The record built from the source in one block.
uint8_t* Build(const Source& src, size_t* bytes) {
  const uint32_t joints = uint32_t(src.joints.size());
  const uint32_t shapes = uint32_t(src.blendNames.size());
  std::vector<std::string> jointNames;
  for (const Joint& joint : src.joints) {
    jointNames.push_back(joint.name);
  }
  const std::vector<std::string> none;

  Block block;
  const size_t at_anim = block.Reserve<anim::animBase>(1);
  const size_t at_frame_tvd = block.Reserve<anim::timeVaryingData>(1);
  const size_t at_extra_tvd = block.Reserve<anim::timeVaryingData>(1);
  const size_t at_joint_stream = block.Reserve<anim::UncompressedStream>(1);
  // One float past the last frame: the QUAT_UNCOMPRESSED decoders read a joint's floats 7 to 10, the last joint's 10th
  // being the next joint's first (the guest's codec does the same).
  const size_t jointFloats = size_t(src.frames) * joints * kFloatsPerJoint;
  const size_t at_joint_frames = block.Reserve<float>(jointFloats + 1);
  const size_t at_joint_animated = block.Reserve<uint8_t>((joints + 7) / 8);
  const size_t at_extra_stream = block.Reserve<anim::UncompressedStream>(1);
  const size_t at_weights = block.Reserve<float>(src.weights.size());
  const size_t at_weights_animated = block.Reserve<uint8_t>((shapes + 7) / 8);
  const size_t at_move = block.Reserve<anim::movedataHeader>(1);
  const size_t at_move_keys = block.Reserve<float>(src.move.keys.size());
  const size_t at_scale_bits = block.Reserve<uint8_t>((joints + 7) / 8);
  const size_t at_pose = block.Reserve<skeleton::poseBase>(1);
  const size_t at_bind = block.Reserve<skeleton::skeletonJoint>(joints);
  const size_t at_lod = block.Reserve<uint16_t>(src.lodTable.size());
  TableLayout tables[kSymbolTables];
  for (uint32_t t = 0; t < kSymbolTables; ++t) {
    tables[t] = ReserveTable(block, t == kSymbolsJoints ? joints : t == kSymbolsBlendShapes ? shapes : 0);
  }
  const TableLayout poseJoints = ReserveTable(block, joints);
  const uint32_t poseShapes = uint32_t(src.poseBlendNames.size());
  const TableLayout poseShapesTable = ReserveTable(block, poseShapes);
  size_t textBytes = 0;
  for (const std::string& name : jointNames) textBytes += name.size() + 1;
  for (const std::string& name : src.blendNames) textBytes += name.size() + 1;
  for (const std::string& name : src.poseBlendNames) textBytes += name.size() + 1;
  const size_t at_text = block.Reserve<char>(textBytes);
  if (!block.Allocate()) {
    return nullptr;
  }

  // The names, once each, which every table points at.
  char* text = block.At<char>(at_text);
  std::vector<const char*> jointTexts, shapeTexts, poseShapeTexts;
  for (const std::string& name : jointNames) {
    std::memcpy(text, name.c_str(), name.size() + 1);
    jointTexts.push_back(text);
    text += name.size() + 1;
  }
  for (const std::string& name : src.blendNames) {
    std::memcpy(text, name.c_str(), name.size() + 1);
    shapeTexts.push_back(text);
    text += name.size() + 1;
  }
  for (const std::string& name : src.poseBlendNames) {
    std::memcpy(text, name.c_str(), name.size() + 1);
    poseShapeTexts.push_back(text);
    text += name.size() + 1;
  }

  // The pose.
  auto* pose = block.At<skeleton::poseBase>(at_pose);
  Text(pose->identifier, kPoseIdentifier);
  Text(pose->version, kVersion);
  pose->numJoints = uint16_t(joints);
  pose->numBlendshapes = uint16_t(poseShapes);
  pose->symbols[kSymbolsJoints] = FillTable(block, poseJoints, jointNames, jointTexts);
  pose->symbols[kSymbolsBlendShapes] = poseShapes != 0 ? FillTable(block, poseShapesTable, src.poseBlendNames, poseShapeTexts) : nullptr;
  auto* bind = block.At<skeleton::skeletonJoint>(at_bind);
  for (uint32_t j = 0; j < joints; ++j) {
    const Joint& from = src.joints[j];
    skeleton::skeletonJoint& to = bind[j];
    std::copy(std::begin(from.position), std::end(from.position), to.position);
    std::copy(std::begin(from.world), std::end(from.world), to.worldPosition);
    to.parent = from.parent;
    to.child = from.child;
    to.sibling = from.sibling;
    to.no = uint16_t(j);
    to.mirror = from.mirror;
    to.lod = from.lod;
  }
  pose->bindPoseData = bind;

  // The streams.
  auto* frameTvd = block.At<anim::timeVaryingData>(at_frame_tvd);
  Text(frameTvd->format, kJointFormat);
  auto* jointStream = block.At<anim::UncompressedStream>(at_joint_stream);
  float* jointFrames = block.At<float>(at_joint_frames);
  WriteJointFrames(src, jointFrames);
  uint8_t* jointAnimated = block.At<uint8_t>(at_joint_animated);
  SetBits(jointAnimated, src.animatedJoints);
  jointStream->floatsPerFrame = uint16_t(joints * kFloatsPerJoint);
  jointStream->frames = jointFrames;
  jointStream->animated = jointAnimated;
  frameTvd->data = jointStream;

  auto* extraTvd = block.At<anim::timeVaryingData>(at_extra_tvd);
  Text(extraTvd->format, kExtraFormat);
  if (shapes != 0) {
    auto* extraStream = block.At<anim::UncompressedStream>(at_extra_stream);
    float* weights = block.At<float>(at_weights);
    std::memcpy(weights, src.weights.data(), src.weights.size() * sizeof(float));
    uint8_t* weightsAnimated = block.At<uint8_t>(at_weights_animated);
    SetBits(weightsAnimated, src.animatedWeights);
    extraStream->floatsPerFrame = uint16_t(shapes);
    extraStream->frames = weights;
    extraStream->animated = weightsAnimated;
    extraTvd->data = extraStream;
  }

  // The animation.
  auto* anim = block.At<anim::animBase>(at_anim);
  Text(anim->identifier, kAnimIdentifier);
  Text(anim->version, kVersion);
  anim->duration = src.duration;
  anim->numJoints = uint16_t(joints);
  anim->numFrames = uint16_t(src.frameCount);
  anim->frameDataPtr = frameTvd;
  anim->extraChannelDataPtr = extraTvd;
  if (src.hasMove) {
    auto* move = block.At<anim::movedataHeader>(at_move);
    const Move& m = src.move;
    move->baseTranslateX = m.baseTranslation[0];
    move->baseTranslateY = m.baseTranslation[1];
    move->baseTranslateZ = m.baseTranslation[2];
    move->baseRotateX = m.baseRotation[0];
    move->baseRotateY = m.baseRotation[1];
    move->baseRotateZ = m.baseRotation[2];
    move->baseRotateW = m.baseRotation[3];
    uint8_t* const has[kMoveChannels] = {&move->hasTranslateX, &move->hasTranslateY, &move->hasTranslateZ, &move->hasRotateX, &move->hasRotateY, &move->hasRotateZ, &move->hasRotateW, &move->hasScaleX, &move->hasScaleY, &move->hasScaleZ};
    for (uint32_t c = 0; c < kMoveChannels; ++c) {
      *has[c] = m.flags[c];
    }
    move->isQuat = m.isQuat ? 1 : 0;
    float* keys = block.At<float>(at_move_keys);
    std::memcpy(keys, m.keys.data(), m.keys.size() * sizeof(float));
    move->data = m.keys.empty() ? nullptr : keys;
    move->inverseFrameSkip = m.inverseFrameSkip;
    anim->moveDataPtr = move;
  }
  uint8_t* scaleBits = block.At<uint8_t>(at_scale_bits);
  SetBits(scaleBits, src.noInheritScale);
  anim->parentScaleCompensate = scaleBits;
  for (uint32_t t = 0; t < kSymbolTables; ++t) {
    anim->symbols[t] = FillTable(block, tables[t], t == kSymbolsJoints ? jointNames : t == kSymbolsBlendShapes ? src.blendNames : none, t == kSymbolsJoints ? jointTexts : shapeTexts);
  }
  anim->pose = pose;
  if (!src.lodTable.empty()) {
    uint16_t* lod = block.At<uint16_t>(at_lod);
    std::copy(src.lodTable.begin(), src.lodTable.end(), lod);
    anim->lodTableDataPtr = lod;
  }
  anim->numFloatsPerJoint = uint16_t(kFloatsPerJoint);
  anim->numBlendshapes = uint16_t(shapes);
  anim->inverseFrameSkip = src.inverseFrameSkip;
  *bytes = block.size();
  return block.base();
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  return LoadAnimationGlb(request.file, out, problem);
}

// The anim type's init (animInitCallback, lib/anim/asset.cpp) writes each stream's codec index, looked up by the codec's
// name; the loader leaves it 0. Put back before the cache keeps the animation (Loader::reset), and written again by the
// init at its next open.
void Reset(void* data) {
  auto* const animation = static_cast<anim::animBase*>(data);
  animation->frameDataPtr->formatIndex = 0;
  animation->extraChannelDataPtr->formatIndex = 0;
}

}  // namespace

bool LoadAnimationGlb(const std::filesystem::path& file, Loaded& out, std::string* problem) {
  glb::Glb glb;
  if (!glb::Read(file, glb, problem)) {
    return false;
  }
  Source src;
  Reader read(glb, file.string());
  if (!ReadSource(glb, src, read)) {
    *problem = read.problem().empty() ? file.string() + ": not read" : read.problem();
    return false;
  }
  size_t bytes = 0;
  uint8_t* data = Build(src, &bytes);
  if (data == nullptr) {
    *problem = "out of memory";
    return false;
  }
  out.kind = kKindRecords;
  out.data = data;  // the animBase, first in the block
  out.dataSize = static_cast<uint32_t>(bytes);
  out.release = [](void* block) { Free(block); };
  out.blocks = OneBlock;
  return true;
}

extern const Loader kLoaderAnim;
const Loader kLoaderAnim{
    .type = "anim",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
    .reset = Reset,
};

}  // namespace detip::native::assets
