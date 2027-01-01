#include "install/animations.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>

#include "install/anim/bitstream.h"
#include "install/asset_reader.h"
#include "install/gltf.h"

namespace detip::install {

namespace {

constexpr const char* kExtension = "DETIP_animation";
constexpr uint32_t kExtensionVersion = 2;

// animBase (MeExtractModels anim.cpp, the game's Types.h), poseBase and skeletonJoint.
constexpr uint32_t kMagicBytes = 10;
constexpr uint32_t kDuration = 28, kNumJoints = 32, kNumFrames = 34, kFrameData = 36, kMoveData = 40, kParentScaleCompensate = 44, kSymbols = 48, kPose = 64, kLodTable = 68;
constexpr uint32_t kNumFloatsPerJoint = 72, kNumBlendShapes = 74, kNumCustomChannels = 76, kNumTexanimDrivers = 78, kNumReferencePoses = 80, kPad = 82, kInverseFrameSkip = 84, kExtraChannels = 88, kRefPose = 92;
constexpr uint32_t kSymbolTables = 4, kSymbolsJoints = 0, kSymbolsBlendShapes = 1;
constexpr uint32_t kPoseNumJoints = 26, kPoseSymbols = 36, kPoseBlendShapeSymbols = 40, kPoseBindData = 52;
constexpr uint32_t kJointBytes = 52, kJointPosition = 0, kJointWorld = 12, kJointParent = 40, kJointChild = 42, kJointSibling = 44, kJointMirror = 48, kJointLod = 50;
constexpr uint16_t kNone16 = 0xFFFF;
// timeVaryingData { char format[22]; u16 formatIndex; void* data }.
constexpr uint32_t kTvdFormatBytes = 22, kTvdData = 24;
// A symbol table { count, symbols* } of 12 byte symbols { longName*, shortName*, data* }.
constexpr uint32_t kSymbolBytes = 12;
// movedataHeader: a base translation and rotation, a flag per channel, whether the rotation is a quaternion, the stream.
constexpr uint32_t kMoveBaseTranslation = 0, kMoveBaseRotation = 12, kMoveFlags = 28, kMoveIsQuat = 38, kMoveStream = 40, kMoveInverseFrameSkip = 44, kMoveChannels = 10;

// The joint record of QUAT_BITSTREAM32: rotation x, y, z, translation offset x, y, z, scale x, y, z.
constexpr uint32_t kRotation = 0, kTranslation = 3, kScale = 6;

std::string FixedString(const AssetReader& r, uint32_t at, uint32_t bytes) {
  std::string text;
  for (uint32_t i = 0; i < bytes && r.Has(at + i, 1); ++i) {
    const char c = char(r.U8(at + i));
    if (!c) break;
    text += c;
  }
  return text;
}

// The names of a symbol table: each symbol's long name, a pointer into the caff's pool asset.
std::vector<std::string> SymbolNames(const AssetReader& r, uint32_t table_slot) {
  std::vector<std::string> names;
  const std::optional<uint32_t> table = r.DataPointer(table_slot);
  if (!table) return names;
  const uint32_t count = r.U32(*table);
  const std::optional<uint32_t> symbols = r.DataPointer(*table + 4);
  for (uint32_t i = 0; symbols && i < count && i < 65536; ++i) {
    const std::optional<AssetReader::Target> name = r.Pointer(*symbols + i * kSymbolBytes);
    std::string text;
    if (name) {
      const std::span<const uint8_t> section = r.Section(name->section);
      if (name->offset < section.size()) {
        const char* start = reinterpret_cast<const char*>(section.data() + name->offset);
        text.assign(start, strnlen(start, section.size() - name->offset));
      }
    }
    names.push_back(std::move(text));
  }
  return names;
}

// Whether the symbol table at a pointer slot is the plain kind every retail animation has: the names given, each
// symbol's data its index, no short names and no hash indexes (the loader builds its tables so). A null slot is a table
// of no symbols. False with *why naming the first difference.
bool PlainSymbolTable(const AssetReader& r, uint32_t table_slot, const std::vector<std::string>& names, std::string* why) {
  const std::optional<uint32_t> table = r.DataPointer(table_slot);
  const std::vector<std::string> found = SymbolNames(r, table_slot);
  if (found != names) {
    *why = std::format("its symbol table at +{} holds {} names, not the {} its pose gives", table_slot, found.size(), names.size());
    return false;
  }
  if (!table) return true;
  if (r.Pointer(*table + 8) || r.Pointer(*table + 12)) {
    *why = std::format("its symbol table at +{} has a hash index", table_slot);
    return false;
  }
  const std::optional<uint32_t> symbols = r.DataPointer(*table + 4);
  for (uint32_t i = 0; symbols && i < names.size(); ++i) {
    const uint32_t at = *symbols + i * kSymbolBytes;
    if (r.U32(at + 8) != i || r.Pointer(at + 4)) {
      *why = std::format("symbol {} of its table at +{} has data {} or a short name", i, table_slot, r.U32(at + 8));
      return false;
    }
  }
  return true;
}

bool SameBits(const float* a, const float* b, uint32_t count) { return std::memcmp(a, b, count * sizeof(float)) == 0; }

class AnimationConverter {
 public:
  AnimationConverter(const Caff& caff, uint32_t asset, const TextureOwner& owner) : r_(caff, asset), owner_(owner) {}
  ConvertedAnimation Run();

 private:
  struct Joint {
    std::string name;
    float position[3] = {};
    float world[3] = {};
    int32_t parent = -1;
    uint16_t child = kNone16, sibling = kNone16, mirror = kNone16;
    uint8_t lod = 0;
  };

  bool ReadPose(uint32_t pose, std::string* why);
  void JointClip(nlohmann::json& ext, nlohmann::json& clip);
  void BlendWeights(nlohmann::json& ext);
  void MoveData(nlohmann::json& ext);
  bool Header(uint32_t pose, nlohmann::json& ext, std::string* why);
  std::optional<anim::BitstreamHeader> Stream(uint32_t tvd_slot, std::string* format);
  uint32_t Times(uint32_t frames);

  AssetReader r_;
  const TextureOwner& owner_;
  GlbWriter glb_;
  ConvertedAnimation out_;
  std::vector<Joint> joints_;
  std::vector<std::string> blend_names_;       // the animation's blend shapes, its weights' order (the pose's alone for a pose)
  std::vector<std::string> pose_blend_names_;  // the pose's, the skeleton it was made on
  std::optional<uint32_t> single_time_;
};

bool AnimationConverter::ReadPose(uint32_t pose, std::string* why) {
  if (FixedString(r_, pose, kMagicBytes) != "pose") {
    *why = "its pose pointer does not land on a pose block";
    return false;
  }
  const uint32_t count = r_.U16(pose + kPoseNumJoints);
  const std::optional<uint32_t> bind = r_.DataPointer(pose + kPoseBindData);
  if (count == 0 || !bind || !r_.Has(*bind, uint64_t(count) * kJointBytes)) {
    *why = "its bind pose is missing or runs past the asset";
    return false;
  }
  const std::vector<std::string> names = SymbolNames(r_, pose + kPoseSymbols);
  pose_blend_names_ = SymbolNames(r_, pose + kPoseBlendShapeSymbols);
  blend_names_ = pose_blend_names_;
  joints_.resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t at = *bind + i * kJointBytes;
    Joint& j = joints_[i];
    for (int k = 0; k < 3; ++k) {
      j.position[k] = r_.F32(at + kJointPosition + k * 4);
      j.world[k] = r_.F32(at + kJointWorld + k * 4);
    }
    const uint16_t parent = r_.U16(at + kJointParent);
    j.parent = parent == kNone16 || parent >= count || parent == i ? -1 : int32_t(parent);
    j.child = r_.U16(at + kJointChild);
    j.sibling = r_.U16(at + kJointSibling);
    j.mirror = r_.U16(at + kJointMirror);
    j.lod = r_.U8(at + kJointLod);
    j.name = i < names.size() && !names[i].empty() ? names[i] : std::format("joint_{:03}", i);
  }
  // A joint's parent must come before it, or the node tree could loop.
  for (uint32_t i = 0; i < count; ++i) {
    if (joints_[i].parent >= int32_t(i)) {
      *why = std::format("joint {} names a parent after it", i);
      return false;
    }
  }
  return true;
}

std::optional<anim::BitstreamHeader> AnimationConverter::Stream(uint32_t tvd_slot, std::string* format) {
  const std::optional<uint32_t> tvd = r_.DataPointer(tvd_slot);
  if (!tvd) return std::nullopt;
  *format = FixedString(r_, *tvd, kTvdFormatBytes);
  const std::optional<uint32_t> data = r_.DataPointer(*tvd + kTvdData);
  if (!data) return std::nullopt;
  std::string why;
  std::optional<anim::BitstreamHeader> header = anim::BitstreamHeader::Read(r_, *data, &why);
  if (!header) out_.facts.problem = why;
  return header;
}

uint32_t AnimationConverter::Times(uint32_t frames) {
  // Frame k at k times the frame interval the duration gives (30 a second when it gives none).
  const float duration = r_.F32(kDuration);
  const float interval = frames > 1 && duration > 0.0f ? duration / float(frames - 1) : 1.0f / 30.0f;
  std::vector<float> times(frames);
  for (uint32_t k = 0; k < frames; ++k) times[k] = float(k) * interval;
  return glb_.Floats(times, 1, 0, true);
}

void AnimationConverter::JointClip(nlohmann::json& ext, nlohmann::json& clip) {
  std::string format;
  const std::optional<anim::BitstreamHeader> header = Stream(kFrameData, &format);
  out_.facts.format = format;
  ext["format"] = format;
  if (!header) return;
  if (!format.starts_with("QUAT_BITSTREAM")) {
    out_.facts.problem = format + " is not a joint codec this converts";
    return;
  }
  const uint32_t frames = header->frames;
  const uint32_t components = header->components;
  const uint32_t records = uint32_t(joints_.size());
  if (header->records != records) {
    out_.facts.problem = std::format("the stream has {} records, the pose {} joints", header->records, records);
    return;
  }
  if (frames == 0 || components < 3) return;

  // Every frame decoded, and its bits written back to check the read.
  std::vector<float> values;
  std::vector<uint8_t> present;
  values.reserve(size_t(frames) * records * components);
  for (uint32_t f = 0; f < frames; ++f) {
    const anim::DecodedFrame decoded = anim::DecodeFrame(r_, *header, records, f);
    values.insert(values.end(), decoded.values.begin(), decoded.values.end());
    if (f == 0) present = decoded.present;
    if (!decoded.complete) out_.facts.problem = "the joint stream holds a component and has no base values";
    ++out_.facts.frames_checked;
    if (anim::Reencode(r_, decoded, &out_.facts.bits_checked)) ++out_.facts.frames_reencoded;
  }
  out_.facts.frames = frames;
  auto value = [&](uint32_t f, uint32_t j, uint32_t c) { return c < components ? values[(size_t(f) * records + j) * components + c] : (c >= kScale ? 1.0f : 0.0f); };

  const uint32_t times = Times(frames);
  nlohmann::json samplers = nlohmann::json::array();
  nlohmann::json channels = nlohmann::json::array();
  nlohmann::json offsets = nlohmann::json::object();
  nlohmann::json animated = nlohmann::json::array();
  auto add_channel = [&](uint32_t joint, const char* path, std::vector<float> keys, uint32_t width, bool constant) {
    if (constant) keys.resize(width);
    if (!single_time_ && constant) single_time_ = glb_.Floats(std::vector<float>{0.0f}, 1, 0, true);
    const uint32_t output = glb_.Floats(keys, width, 0, false);
    samplers.push_back({{"input", constant ? *single_time_ : times}, {"output", output}, {"interpolation", "LINEAR"}});
    channels.push_back({{"sampler", samplers.size() - 1}, {"target", {{"node", joint}, {"path", path}}}});
    ++out_.facts.channels;
    out_.facts.keys += constant ? 1 : frames;
    out_.facts.keys_uncollapsed += frames;
    if (constant) ++out_.facts.constant_channels;
  };
  for (uint32_t j = 0; j < records; ++j) {
    // A channel is constant when every frame's components are the same bits as the first frame's.
    bool constant[3] = {true, true, true};
    float first[9];
    for (uint32_t c = 0; c < 9; ++c) first[c] = value(0, j, c);
    for (uint32_t f = 1; f < frames; ++f) {
      float now[9];
      for (uint32_t c = 0; c < 9; ++c) now[c] = value(f, j, c);
      for (uint32_t g = 0; g < 3; ++g) constant[g] = constant[g] && SameBits(first + g * 3, now + g * 3, 3);
    }
    std::vector<float> rotation, translation, scale, offset;
    for (uint32_t f = 0; f < frames; ++f) {
      const float x = value(f, j, kRotation), y = value(f, j, kRotation + 1), z = value(f, j, kRotation + 2);
      rotation.insert(rotation.end(), {x, y, z, std::sqrt(std::max(0.0f, 1.0f - (x * x + y * y + z * z)))});
      const float ox = value(f, j, kTranslation), oy = value(f, j, kTranslation + 1), oz = value(f, j, kTranslation + 2);
      translation.insert(translation.end(), {ox + joints_[j].position[0], joints_[j].position[1] + oy, joints_[j].position[2] + oz});
      offset.insert(offset.end(), {ox, oy, oz});
      scale.insert(scale.end(), {value(f, j, kScale), value(f, j, kScale + 1), value(f, j, kScale + 2)});
    }
    add_channel(j, "rotation", std::move(rotation), 4, constant[0]);
    add_channel(j, "translation", std::move(translation), 3, constant[1]);
    add_channel(j, "scale", std::move(scale), 3, constant[2]);
    if (constant[1]) offset.resize(3);
    offsets[std::to_string(j)] = glb_.Floats(offset, 3, 0, false);
    // The joint is animated (the stream holds a component of it) or left at the identity the codec defaults to.
    if (std::any_of(present.begin() + size_t(j) * components, present.begin() + size_t(j + 1) * components, [](uint8_t held) { return held != 0; })) animated.push_back(j);
  }
  clip = {{"name", owner_.name}, {"samplers", std::move(samplers)}, {"channels", std::move(channels)}};
  ext["translation_offsets"] = std::move(offsets);
  ext["animated_joints"] = std::move(animated);
  ext["frames"] = frames;
  ext["components"] = components;
  ext["hi_precision"] = header->hi_precision;
}

void AnimationConverter::BlendWeights(nlohmann::json& ext) {
  const uint32_t count = r_.U16(kNumBlendShapes);
  std::string format;
  const std::optional<anim::BitstreamHeader> header = count ? Stream(kExtraChannels, &format) : std::nullopt;
  if (!header || !format.starts_with("BITSTREAM") || header->records != 1 || header->frames == 0) {
    if (count) ext["blend_shapes"] = {{"names", blend_names_}, {"format", format}, {"converted", false}};
    return;
  }
  std::vector<float> weights;
  std::vector<uint32_t> animated;
  for (uint32_t f = 0; f < header->frames; ++f) {
    const anim::DecodedFrame decoded = anim::DecodeFrame(r_, *header, 1, f);
    weights.insert(weights.end(), decoded.values.begin(), decoded.values.end());
    for (uint32_t c = 0; f == 0 && c < decoded.present.size(); ++c) {
      if (decoded.present[c] != 0) animated.push_back(c);
    }
    if (!decoded.complete) out_.facts.problem = "the blend shape stream holds a weight and has no base values";
    ++out_.facts.frames_checked;
    if (anim::Reencode(r_, decoded, &out_.facts.bits_checked)) ++out_.facts.frames_reencoded;
  }
  out_.facts.blend_shapes = count;
  ext["blend_shapes"] = {{"names", blend_names_}, {"format", format}, {"frames", header->frames}, {"weights_per_frame", header->components}, {"accessor", glb_.Floats(weights, 1, 0, false)}, {"animated", animated}, {"converted", true}};
}

void AnimationConverter::MoveData(nlohmann::json& ext) {
  const std::optional<uint32_t> at = r_.DataPointer(kMoveData);
  if (!at) return;
  std::vector<uint8_t> flags;
  uint32_t record = 0;
  const bool is_quat = r_.U8(*at + kMoveIsQuat) != 0;
  bool rotation = false;
  for (uint32_t c = 0; c < kMoveChannels; ++c) flags.push_back(r_.U8(*at + kMoveFlags + c));
  for (uint32_t c : {0u, 1u, 2u, 7u, 8u, 9u}) record += flags[c] ? 1 : 0;
  rotation = flags[3] || flags[4] || flags[5];
  record += is_quat ? (rotation ? 4 : 0) : uint32_t(flags[3] != 0) + uint32_t(flags[4] != 0) + uint32_t(flags[5] != 0);
  nlohmann::json move = {{"base_translation", {r_.F32(*at + kMoveBaseTranslation), r_.F32(*at + kMoveBaseTranslation + 4), r_.F32(*at + kMoveBaseTranslation + 8)}}, {"base_rotation", {r_.F32(*at + kMoveBaseRotation), r_.F32(*at + kMoveBaseRotation + 4), r_.F32(*at + kMoveBaseRotation + 8), r_.F32(*at + kMoveBaseRotation + 12)}}, {"flags", flags}, {"is_quaternion", is_quat}, {"record_floats", record}, {"inverse_frame_skip", r_.F32(*at + kMoveInverseFrameSkip)}};
  const std::optional<uint32_t> stream = r_.DataPointer(*at + kMoveStream);
  const uint32_t frames = r_.U16(kNumFrames);
  if (stream && record && frames && r_.Has(*stream, uint64_t(frames) * record * 4)) {
    std::vector<float> keys(size_t(frames) * record);
    for (size_t i = 0; i < keys.size(); ++i) keys[i] = r_.F32(*stream + uint32_t(i) * 4);
    move["accessor"] = glb_.Floats(keys, 1, 0, false);
    move["frames"] = frames;
  }
  out_.facts.move_data = true;
  ext["move_data"] = std::move(move);
}

// The animation's header beyond its streams: the floats a joint record of the stream, the frame step and the LOD table
// (the joint counts of its levels, up to the level of every joint). What the loader builds alike for every animation is
// checked instead: no custom channels, texanim drivers or reference poses, and plain symbol tables (the joint names, the
// blend shape names and two empty ones, each symbol's data its index), the pose's two the same and no others. The
// pose's blend shapes may differ from the animation's (some cutscene objects' animations were made on a skeleton whose
// shapes are named or ordered otherwise): then they are kept as "pose_blend_shapes". False with *why for an animation
// that is not so.
bool AnimationConverter::Header(uint32_t pose, nlohmann::json& ext, std::string* why) {
  if (r_.U16(kNumJoints) != joints_.size()) {
    *why = std::format("it has {} joints, its pose {}", r_.U16(kNumJoints), joints_.size());
    return false;
  }
  if (r_.U16(kNumCustomChannels) != 0 || r_.U16(kNumTexanimDrivers) != 0 || r_.U16(kNumReferencePoses) != 0 || r_.U16(kPad) != 0 || r_.Pointer(kRefPose)) {
    *why = "it has custom channels, texanim drivers or reference poses";
    return false;
  }
  const std::vector<std::string> joint_names = SymbolNames(r_, pose + kPoseSymbols);
  if (joint_names.size() != joints_.size() || std::any_of(joint_names.begin(), joint_names.end(), [](const std::string& name) { return name.empty(); })) {
    *why = "its pose does not name every joint (the glb's node names are the symbols' names)";
    return false;
  }
  const std::vector<std::string> none;
  blend_names_ = SymbolNames(r_, kSymbols + 4 * kSymbolsBlendShapes);
  if (r_.U16(kNumBlendShapes) != blend_names_.size()) {
    *why = std::format("it has {} blend shapes and names {}", r_.U16(kNumBlendShapes), blend_names_.size());
    return false;
  }
  if (!PlainSymbolTable(r_, kSymbols + 4 * kSymbolsJoints, joint_names, why) || !PlainSymbolTable(r_, kSymbols + 4 * kSymbolsBlendShapes, blend_names_, why)) return false;
  if (!PlainSymbolTable(r_, pose + kPoseSymbols, joint_names, why) || !PlainSymbolTable(r_, pose + kPoseBlendShapeSymbols, pose_blend_names_, why)) return false;
  if (pose_blend_names_.empty() && r_.Pointer(pose + kPoseBlendShapeSymbols)) {
    *why = "its pose has an empty blend shape table";
    return false;
  }
  for (uint32_t table = kSymbolsBlendShapes + 1; table < kSymbolTables; ++table) {
    if (!PlainSymbolTable(r_, kSymbols + 4 * table, none, why)) return false;
    if (r_.Pointer(pose + kPoseSymbols + 4 * table)) {
      *why = std::format("its pose has symbol table {}", table);
      return false;
    }
  }
  if (pose_blend_names_ != blend_names_) ext["pose_blend_shapes"] = pose_blend_names_;
  ext["floats_per_joint"] = r_.U16(kNumFloatsPerJoint);
  ext["inverse_frame_skip"] = r_.F32(kInverseFrameSkip);
  if (const std::optional<uint32_t> table = r_.DataPointer(kLodTable)) {
    std::vector<uint16_t> levels;
    for (uint32_t at = *table; r_.Has(at, 2) && levels.size() < 256; at += 2) {
      levels.push_back(r_.U16(at));
      if (levels.back() == joints_.size()) break;
    }
    if (levels.empty() || levels.back() != joints_.size()) {
      *why = "its LOD table never reaches its joint count";
      return false;
    }
    ext["lod_table"] = levels;
  }
  return true;
}

ConvertedAnimation AnimationConverter::Run() {
  out_.facts.name = owner_.name;
  out_.facts.aid = owner_.aid;
  out_.facts.file = AnimationFile(owner_);
  const std::string magic = FixedString(r_, 0, kMagicBytes);
  uint32_t pose = 0;
  if (magic == "animation") {
    const std::optional<uint32_t> at = r_.DataPointer(kPose);
    if (!at) {
      out_.problem = "it has no pose block";
      return std::move(out_);
    }
    pose = *at;
  } else if (magic != "pose") {
    out_.problem = "it is neither an animation nor a pose";
    return std::move(out_);
  }
  std::string why;
  if (!ReadPose(pose, &why)) {
    out_.problem = why;
    return std::move(out_);
  }
  out_.facts.joints = uint32_t(joints_.size());
  out_.facts.duration = r_.F32(kDuration);

  nlohmann::json ext = {{"version", kExtensionVersion}, {"asset", owner_.name}, {"aid", owner_.aid}, {"kind", magic}, {"duration", out_.facts.duration}, {"frame_count", r_.U16(kNumFrames)}};
  nlohmann::json joints = nlohmann::json::array();
  nlohmann::json nodes = nlohmann::json::array();
  std::vector<std::vector<uint32_t>> children(joints_.size());
  std::vector<uint32_t> roots;
  for (uint32_t i = 0; i < joints_.size(); ++i) (joints_[i].parent < 0 ? roots : children[joints_[i].parent]).push_back(i);
  for (uint32_t i = 0; i < joints_.size(); ++i) {
    const Joint& j = joints_[i];
    nlohmann::json node = {{"name", j.name}, {"translation", {j.position[0], j.position[1], j.position[2]}}};
    if (!children[i].empty()) node["children"] = children[i];
    nodes.push_back(std::move(node));
    joints.push_back({{"parent", j.parent}, {"child", j.child == kNone16 ? -1 : int32_t(j.child)}, {"sibling", j.sibling == kNone16 ? -1 : int32_t(j.sibling)}, {"mirror", j.mirror == kNone16 ? -1 : int32_t(j.mirror)}, {"lod", j.lod}, {"world", {j.world[0], j.world[1], j.world[2]}}});
  }
  ext["joints"] = std::move(joints);

  // Which joints refuse their parent's scale: a bit each, most significant first.
  if (const std::optional<uint32_t> bits = r_.DataPointer(kParentScaleCompensate)) {
    std::vector<uint32_t> list;
    for (uint32_t j = 0; j < joints_.size(); ++j) {
      if (r_.U8(*bits + (j >> 3)) & (0x80u >> (j & 7))) list.push_back(j);
    }
    ext["no_inherit_scale"] = list;
  }

  nlohmann::json clip;
  if (magic == "animation") {
    if (!Header(pose, ext, &why)) {
      out_.problem = why;
      return std::move(out_);
    }
    JointClip(ext, clip);
    BlendWeights(ext);
    MoveData(ext);
  }
  ext["rotation_w"] = "sqrt(max(0, 1 - (x*x + y*y + z*z))) for other tools; the codec's own is rebuilt from x, y and z at run time";

  nlohmann::json& json = glb_.json();
  json["nodes"] = std::move(nodes);
  json["scenes"] = nlohmann::json::array({{{"name", owner_.name}, {"nodes", roots}}});
  json["scene"] = 0;
  if (!clip.is_null() && !clip["channels"].empty()) json["animations"] = nlohmann::json::array({std::move(clip)});
  json["extensionsUsed"] = {kExtension};
  json["extensions"] = {{kExtension, std::move(ext)}};
  if (json["accessors"].empty()) json.erase("accessors");
  if (json["bufferViews"].empty()) json.erase("bufferViews");
  out_.glb = glb_.Finish();
  return std::move(out_);
}

}  // namespace

bool IsAnimationOwner(const TextureOwner& owner) { return owner.type == "anim"; }

std::string AnimationFile(const TextureOwner& owner) { return "anim/" + owner.name + ".glb"; }

ConvertedAnimation ConvertAnimation(const Caff& caff, const TextureOwner& owner) { return ConvertAnimationAsset(caff, 0, owner); }

ConvertedAnimation ConvertAnimationAsset(const Caff& caff, uint32_t asset, const TextureOwner& owner) {
  if (asset >= caff.assets.size() || caff.assets[asset].data.empty()) return {{}, {}, std::format("the caff has no animation asset {}", asset)};
  return AnimationConverter(caff, asset, owner).Run();
}

std::vector<std::string> AnimationCsvColumns() { return {"name", "aid", "file", "format", "joints", "frames", "duration", "channels", "constant_channels", "keys", "keys_uncollapsed", "blend_shapes", "move_data", "frames_reencoded", "frames_checked", "problem"}; }

std::vector<std::string> AnimationCsvRow(const AnimationFacts& f) {
  return {f.name, f.aid, f.file, f.format, std::to_string(f.joints), std::to_string(f.frames), std::format("{}", f.duration), std::to_string(f.channels), std::to_string(f.constant_channels), std::to_string(f.keys), std::to_string(f.keys_uncollapsed), std::to_string(f.blend_shapes), f.move_data ? "1" : "0", std::to_string(f.frames_reencoded), std::to_string(f.frames_checked), f.problem};
}

nlohmann::json AnimationFactsToJson(const AnimationFacts& f) {
  return {{"name", f.name}, {"aid", f.aid}, {"file", f.file}, {"format", f.format}, {"joints", f.joints}, {"frames", f.frames}, {"duration", f.duration}, {"channels", f.channels}, {"constant_channels", f.constant_channels}, {"keys", f.keys}, {"keys_uncollapsed", f.keys_uncollapsed}, {"blend_shapes", f.blend_shapes}, {"move_data", f.move_data}, {"frames_reencoded", f.frames_reencoded}, {"frames_checked", f.frames_checked}, {"bits_checked", f.bits_checked}, {"problem", f.problem}};
}

AnimationFacts AnimationFactsFromJson(const nlohmann::json& j) {
  AnimationFacts f;
  f.name = j.value("name", "");
  f.aid = j.value("aid", "");
  f.file = j.value("file", "");
  f.format = j.value("format", "");
  f.joints = j.value("joints", 0u);
  f.frames = j.value("frames", 0u);
  f.duration = j.value("duration", 0.0f);
  f.channels = j.value("channels", 0u);
  f.constant_channels = j.value("constant_channels", 0u);
  f.keys = j.value("keys", uint64_t(0));
  f.keys_uncollapsed = j.value("keys_uncollapsed", uint64_t(0));
  f.blend_shapes = j.value("blend_shapes", 0u);
  f.move_data = j.value("move_data", false);
  f.frames_reencoded = j.value("frames_reencoded", 0u);
  f.frames_checked = j.value("frames_checked", 0u);
  f.bits_checked = j.value("bits_checked", uint64_t(0));
  f.problem = j.value("problem", "");
  return f;
}

}  // namespace detip::install
