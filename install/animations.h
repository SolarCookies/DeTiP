#pragma once

// Animations to glb (docs/native_install.md 2.5). An animation asset's .data opens with "animation": its duration,
// frame count, root motion, the joints that do not inherit scale, its bind pose (a "pose" block: the skeleton it was
// made on, its joint names in the caff's pool asset) and two bitstream streams: the joints' (QUAT_BITSTREAM32: per
// joint a rotation's x, y and z, a translation offset from the bind position and a scale) and the blend shape
// weights' (BITSTREAM32). One glb per asset:
//
//   glTF core   a node per joint at its bind position, named, parented; one clip, a rotation, translation and scale
//               channel per joint, one key per frame, a channel whose value never changes collapsed to one key. The
//               translation is bind position plus offset, as the skeleton computes it (stage 1 lib/skeleton,
//               PoseLocalRows); w is rebuilt as sqrt(max(0, 1 - x^2 - y^2 - z^2)) for other tools
//   DETIP_animation  the frame count, duration and formats; each joint's mirror joint, LOD byte and world position;
//               the raw translation offsets of every joint (the runtime interpolates offsets, not sums; one key for a
//               joint whose translation never moves); which joints the stream animates (the others stay at the
//               codec's identity and do not take part in blends); the scale inheritance bits; the blend shape names,
//               their weights per frame and which weights the stream animates, and the pose's blend shape names when
//               they are not the animation's (pose_blend_shapes, some cutscene objects'); the root motion as stored, with its
//               frame step; the floats a joint record, the frame step and the LOD table (extension version 2, the
//               native animation loader's record, game side assets/loaders/anim.cpp)
//
// The keys are the codec's own values at each frame (anim/bitstream.h), checked by writing every frame's bits back.
// Refused (no glb): an animation with custom channels, texanim drivers or reference poses, symbol tables other than
// the plain ones every retail animation has (its joints' and its blend shapes' names, each symbol's data its index), or
// a LOD table that never reaches its joint count; the loader builds those parts alike for every animation.

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/caff.h"
#include "install/textures.h"

namespace detip::install {

inline constexpr uint32_t kAnimationConverterVersion = 2;

struct AnimationFacts {
  std::string name;
  std::string aid;
  std::string file;
  std::string format;           // the joint stream's codec
  uint32_t joints = 0;
  uint32_t frames = 0;
  float duration = 0.0f;
  uint32_t channels = 0;        // rotation, translation and scale channels
  uint32_t constant_channels = 0;
  uint64_t keys = 0;            // joint keys written
  uint64_t keys_uncollapsed = 0;  // joint keys there would be without collapsing
  uint32_t blend_shapes = 0;
  bool move_data = false;
  uint32_t frames_reencoded = 0;  // frames whose bits wrote back identical (joint and blend streams)
  uint32_t frames_checked = 0;
  uint64_t bits_checked = 0;
  std::string problem;           // set when the asset converted without its frames
};

std::vector<std::string> AnimationCsvColumns();
std::vector<std::string> AnimationCsvRow(const AnimationFacts& facts);
nlohmann::json AnimationFactsToJson(const AnimationFacts& facts);
AnimationFacts AnimationFactsFromJson(const nlohmann::json& json);

struct ConvertedAnimation {
  AnimationFacts facts;
  std::vector<uint8_t> glb;
  std::string problem;
};

bool IsAnimationOwner(const TextureOwner& owner);
std::string AnimationFile(const TextureOwner& owner);

ConvertedAnimation ConvertAnimation(const Caff& caff, const TextureOwner& owner);
// The same for the animation that is asset `asset` of the caff (a cutscene's objects' animations, its assets after its
// pool), named after owner in the glb.
ConvertedAnimation ConvertAnimationAsset(const Caff& caff, uint32_t asset, const TextureOwner& owner);

}  // namespace detip::install
