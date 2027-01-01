#pragma once

// What the animation checks share (anim_check.cpp, cutscene_check.cpp): an animation as the anim loader gives it to
// the game (the anim library's native record anim::animBase and what it points at, lib/anim/anim_types.h) compared with
// the animation asset stage 1 reads from the game's own pack: the header's counts, duration and frame step, every joint
// of the pose, every name of the four symbol tables, the LOD table, the scale inheritance bits, the root motion, and
// every frame of both streams as the bitstream codec decodes them (the installer's port of stage 1's decoder,
// install/anim/bitstream.h), with the joints and weights each stream animates. Floats by their bits.

#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "install/anim/bitstream.h"
#include "install/asset_reader.h"
#include "lib/anim/anim_types.h"
#include "lib/skeleton/skeleton_types.h"
#include "lib/symboltable/symboltable_types.h"
#include "tests/pack_reader.h"

namespace detip::tests::anim_compare {

namespace install = detip::install;
namespace an = detip::native::anim;
namespace sk = detip::native::skeleton;
namespace st = detip::native::symboltable;

// animBase, poseBase, skeletonJoint and movedataHeader as the pack lays them out (stage 1 lib/anim, lib/skeleton).
inline constexpr uint32_t kDuration = 28, kNumJoints = 32, kNumFrames = 34, kFrameData = 36, kMoveData = 40, kScaleBits = 44, kSymbols = 48, kPose = 64, kLodTable = 68;
inline constexpr uint32_t kNumFloatsPerJoint = 72, kNumBlendShapes = 74, kInverseFrameSkip = 84, kExtraChannels = 88;
inline constexpr uint32_t kPoseNumJoints = 26, kPoseNumBlendShapes = 28, kPoseSymbols = 36, kPoseBindData = 52;
inline constexpr uint32_t kJointBytes = 52, kJointWorld = 12, kJointParent = 40, kJointChild = 42, kJointSibling = 44, kJointNo = 46, kJointMirror = 48, kJointLod = 50;
inline constexpr uint32_t kMoveFlags = 28, kMoveIsQuat = 38, kMoveStream = 40, kMoveInverseFrameSkip = 44, kMoveChannels = 10;
inline constexpr uint32_t kTvdData = 24, kSymbolBytes = 12;
inline constexpr uint32_t kRecordFloats = 10;  // the loader's joint record: rotation x, y, z, w, offset x, y, z, scale x, y, z
inline constexpr uint32_t kRecordOffset = 4, kRecordScale = 7;

struct Compare {
  Failures& failures;
  const char* asset;
  uint64_t values = 0;

  void Int(const char* name, int64_t got, int64_t wanted) {
    ++values;
    if (got != wanted) failures.Fail("%s: %s is %lld, the pack's %lld", asset, name, static_cast<long long>(got), static_cast<long long>(wanted));
  }
  void Float(const char* name, float got, float wanted) {
    ++values;
    if (std::bit_cast<uint32_t>(got) != std::bit_cast<uint32_t>(wanted)) failures.Fail("%s: %s is %.9g, the pack's %.9g", asset, name, got, wanted);
  }
  void Text(const char* name, const char* got, const std::string& wanted) {
    ++values;
    if (got == nullptr || wanted != got) failures.Fail("%s: %s is \"%s\", the pack's \"%s\"", asset, name, got != nullptr ? got : "(null)", wanted.c_str());
  }
};

// The long names of a symbol table at a pointer slot, from the caff's pool.
inline std::vector<std::string> SymbolNames(const install::AssetReader& r, uint32_t slot) {
  std::vector<std::string> names;
  const std::optional<uint32_t> table = r.DataPointer(slot);
  if (!table) return names;
  const uint32_t count = r.U32(*table);
  const std::optional<uint32_t> symbols = r.DataPointer(*table + 4);
  for (uint32_t i = 0; symbols && i < count; ++i) {
    std::string text;
    if (const std::optional<install::AssetReader::Target> name = r.Pointer(*symbols + i * kSymbolBytes)) {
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

// A record's symbol table against the pack's: every name, each symbol's data its index.
inline void CompareTable(Compare& compare, const char* name, const st::symboltable* table, const std::vector<std::string>& wanted) {
  compare.Int(name, table != nullptr ? table->numSymbols : 0, static_cast<int64_t>(wanted.size()));
  for (uint32_t i = 0; table != nullptr && i < table->numSymbols && i < wanted.size(); ++i) {
    compare.Text(name, table->symbols[i].longName.get(), wanted[i]);
    compare.Int(name, table->symbols[i].data, i);
  }
}

// A stream's frames, decoded from the pack as stage 1's codec decodes them; none when it has no stream.
struct Decoded {
  uint32_t frames = 0;
  uint32_t components = 0;
  std::vector<float> values;     // frames * records * components
  std::vector<uint8_t> present;  // records * components
};

inline std::optional<Decoded> DecodeStream(const install::AssetReader& r, uint32_t tvdSlot, uint32_t records) {
  const std::optional<uint32_t> tvd = r.DataPointer(tvdSlot);
  const std::optional<uint32_t> data = tvd ? r.DataPointer(*tvd + kTvdData) : std::nullopt;
  if (!data) return std::nullopt;
  std::string why;
  const std::optional<install::anim::BitstreamHeader> header = install::anim::BitstreamHeader::Read(r, *data, &why);
  if (!header) return std::nullopt;
  Decoded out;
  out.frames = header->frames;
  out.components = header->components;
  for (uint32_t f = 0; f < header->frames; ++f) {
    const install::anim::DecodedFrame frame = install::anim::DecodeFrame(r, *header, records, f);
    out.values.insert(out.values.end(), frame.values.begin(), frame.values.end());
    if (f == 0) out.present = frame.present;
  }
  return out;
}

inline bool BitOf(const uint8_t* bits, uint32_t index) { return bits != nullptr && (bits[index >> 3] & (0x80u >> (index & 7))) != 0; }

inline void CompareAnim(Compare& compare, const install::AssetReader& r, const an::animBase& anim) {
  const uint32_t joints = r.U16(kNumJoints);
  compare.Int("numJoints", anim.numJoints, joints);
  compare.Int("numFrames", anim.numFrames, r.U16(kNumFrames));
  compare.Float("duration", anim.duration, r.F32(kDuration));
  compare.Int("numFloatsPerJoint", anim.numFloatsPerJoint, r.U16(kNumFloatsPerJoint));
  compare.Int("numBlendshapes", anim.numBlendshapes, r.U16(kNumBlendShapes));
  compare.Float("inverseFrameSkip", anim.inverseFrameSkip, r.F32(kInverseFrameSkip));
  compare.Text("version", anim.version, "19.12.06.0036");

  // The pose.
  const std::optional<uint32_t> pose = r.DataPointer(kPose);
  const sk::poseBase* record = anim.pose;
  if (!pose || record == nullptr) {
    compare.failures.Fail("%s: no pose", compare.asset);
    return;
  }
  compare.Int("pose.numJoints", record->numJoints, r.U16(*pose + kPoseNumJoints));
  compare.Int("pose.numBlendshapes", record->numBlendshapes, r.U16(*pose + kPoseNumBlendShapes));
  const uint32_t bind = r.DataPointer(*pose + kPoseBindData).value_or(0);
  for (uint32_t j = 0; j < joints && j < record->numJoints; ++j) {
    const uint32_t at = bind + j * kJointBytes;
    const sk::skeletonJoint& joint = record->bindPoseData[j];
    for (uint32_t k = 0; k < 3; ++k) {
      compare.Float("joint position", joint.position[k], r.F32(at + 4 * k));
      compare.Float("joint worldPosition", joint.worldPosition[k], r.F32(at + kJointWorld + 4 * k));
    }
    compare.Int("joint parent", joint.parent, r.U16(at + kJointParent));
    compare.Int("joint child", joint.child, r.U16(at + kJointChild));
    compare.Int("joint sibling", joint.sibling, r.U16(at + kJointSibling));
    compare.Int("joint no", joint.no, r.U16(at + kJointNo));
    compare.Int("joint mirror", joint.mirror, r.U16(at + kJointMirror));
    compare.Int("joint lod", joint.lod, r.U8(at + kJointLod));
  }
  for (uint32_t t = 0; t < 4; ++t) {
    CompareTable(compare, "symbols", anim.symbols[t], SymbolNames(r, kSymbols + 4 * t));
    const std::vector<std::string> poseNames = SymbolNames(r, *pose + kPoseSymbols + 4 * t);
    if (r.Pointer(*pose + kPoseSymbols + 4 * t) || record->symbols[t] != nullptr) CompareTable(compare, "pose.symbols", record->symbols[t], poseNames);
  }

  // The LOD table and the scale inheritance bits.
  if (const std::optional<uint32_t> lod = r.DataPointer(kLodTable)) {
    for (uint32_t i = 0; anim.lodTableDataPtr != nullptr; ++i) {
      compare.Int("lodTable", anim.lodTableDataPtr[i], r.U16(*lod + 2 * i));
      if (r.U16(*lod + 2 * i) == joints || i > 255) break;
    }
  } else {
    compare.Int("lodTable", anim.lodTableDataPtr != nullptr, 0);
  }
  const std::optional<uint32_t> bits = r.DataPointer(kScaleBits);
  for (uint32_t j = 0; j < joints; ++j) compare.Int("parentScaleCompensate", BitOf(anim.parentScaleCompensate, j), bits && (r.U8(*bits + (j >> 3)) & (0x80u >> (j & 7))) != 0);

  // The root motion.
  const std::optional<uint32_t> move = r.DataPointer(kMoveData);
  compare.Int("moveDataPtr", anim.moveDataPtr != nullptr, move.has_value());
  if (move && anim.moveDataPtr != nullptr) {
    const an::movedataHeader& m = *anim.moveDataPtr;
    const float base[7] = {m.baseTranslateX, m.baseTranslateY, m.baseTranslateZ, m.baseRotateX, m.baseRotateY, m.baseRotateZ, m.baseRotateW};
    for (uint32_t k = 0; k < 7; ++k) compare.Float("move base", base[k], r.F32(*move + 4 * k));
    const uint8_t flags[kMoveChannels] = {m.hasTranslateX, m.hasTranslateY, m.hasTranslateZ, m.hasRotateX, m.hasRotateY, m.hasRotateZ, m.hasRotateW, m.hasScaleX, m.hasScaleY, m.hasScaleZ};
    uint32_t record_floats = 0;
    for (uint32_t c = 0; c < kMoveChannels; ++c) compare.Int("move flag", flags[c], r.U8(*move + kMoveFlags + c));
    compare.Int("move isQuat", m.isQuat, r.U8(*move + kMoveIsQuat));
    compare.Float("move inverseFrameSkip", m.inverseFrameSkip, r.F32(*move + kMoveInverseFrameSkip));
    for (const uint32_t c : {0u, 1u, 2u, 7u, 8u, 9u}) record_floats += flags[c] != 0 ? 1 : 0;
    const bool rotation = flags[3] || flags[4] || flags[5];
    record_floats += m.isQuat ? (rotation ? 4 : 0) : uint32_t(flags[3] != 0) + uint32_t(flags[4] != 0) + uint32_t(flags[5] != 0);
    if (const std::optional<uint32_t> keys = r.DataPointer(*move + kMoveStream); keys && m.data != nullptr) {
      for (uint32_t i = 0; i < uint32_t(anim.numFrames) * record_floats; ++i) compare.Float("move key", m.data[i], r.F32(*keys + 4 * i));
    }
  }

  // The joint stream, frame by frame, and the joints it animates.
  const std::optional<Decoded> stream = DecodeStream(r, kFrameData, joints);
  const auto* jointStream = static_cast<const an::UncompressedStream*>(anim.frameDataPtr->data.get());
  if (!stream || jointStream == nullptr) {
    compare.failures.Fail("%s: no joint stream", compare.asset);
    return;
  }
  compare.Int("frames", anim.numFrames, stream->frames);
  compare.Int("floatsPerFrame", jointStream->floatsPerFrame, int64_t(joints) * kRecordFloats);
  for (uint32_t f = 0; f < stream->frames; ++f) {
    for (uint32_t j = 0; j < joints; ++j) {
      const float* got = jointStream->frames.get() + (size_t(f) * joints + j) * kRecordFloats;
      const float* wanted = stream->values.data() + (size_t(f) * joints + j) * stream->components;
      for (uint32_t c = 0; c < 3; ++c) compare.Float("rotation", got[c], wanted[c]);
      for (uint32_t c = 0; c < 3; ++c) compare.Float("translation offset", got[kRecordOffset + c], wanted[3 + c]);
      for (uint32_t c = 0; c < 3; ++c) compare.Float("scale", got[kRecordScale + c], wanted[6 + c]);
    }
  }
  for (uint32_t j = 0; j < joints; ++j) {
    bool held = false;
    for (uint32_t c = 0; c < stream->components; ++c) held = held || stream->present[j * stream->components + c] != 0;
    compare.Int("animated joint", BitOf(jointStream->animated, j), held);
  }

  // The blend shape weights, frame by frame, and the ones the stream animates.
  const uint32_t shapes = r.U16(kNumBlendShapes);
  const std::optional<Decoded> extra = shapes != 0 ? DecodeStream(r, kExtraChannels, 1) : std::nullopt;
  const auto* extraStream = static_cast<const an::UncompressedStream*>(anim.extraChannelDataPtr->data.get());
  compare.Int("extra stream", extraStream != nullptr, extra.has_value());
  if (extra && extraStream != nullptr) {
    for (uint32_t f = 0; f < extra->frames; ++f) {
      for (uint32_t c = 0; c < extra->components; ++c) compare.Float("weight", extraStream->frames[size_t(f) * shapes + c], extra->values[size_t(f) * extra->components + c]);
    }
    for (uint32_t c = 0; c < extra->components; ++c) compare.Int("animated weight", BitOf(extraStream->animated, c), extra->present[c] != 0);
  }
}

}  // namespace detip::tests::anim_compare
