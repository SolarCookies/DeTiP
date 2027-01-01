// decompress, native: decoding an animation's streams through the codec table, which each stream names by its format.

#include <cstring>

#include "anim/anim_bitstream.h"
#include "lib/anim/anim.h"

#include "lib/skeleton/skeleton.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

// The codec table (0x82B94840), in the guest's order. The bitstream codecs (lib/bitstream) take a frame cache for their
// workspace, the variable key frame codecs (lib/variablekeyframe) a word per keyed component; the 32 bit variants are
// the same functions, their headers saying the width.
const animDecompressor kDecompressors[kNumDecompressors] = {
    {"QUAT_BITSTREAM", animQuatBitstreamDecompressor, animBitstreamGetBufferSize, animBitstreamInitBuffer},
    {"BITSTREAM", animBitstreamDecompressor, animBitstreamGetBufferSize, animBitstreamInitPlainBuffer},
    {"QUAT_UNCOMPRESSED", animQuatUncompressedDecompressor, nullptr, nullptr},
    {"UNCOMPRESSED", animUncompressedDecompressor, nullptr, nullptr},
    {"QUAT_BITSTREAM32", animQuatBitstreamDecompressor, animBitstreamGetBufferSize, animBitstreamInitBuffer},
    {"BITSTREAM32", animBitstreamDecompressor, animBitstreamGetBufferSize, animBitstreamInitPlainBuffer},
    {"QUAT_VARIABLE", animQuatVariableKeysDecompressor, animVariableKeysGetWorkspaceSize, animVariableKeysInitWorkspace},
    {"VARIABLE", animVariableKeysDecompressor, animVariableKeysGetWorkspaceSize, animVariableKeysInitWorkspace},
};

const animDecompressor& Decompressor(uint16_t index) {
  return kDecompressors[index];
}

}  // namespace

// animGetDecompressWorkspaceSize(tvd): the workspace bytes tvd's codec needs, 0 for a codec without a workspace.
uint32_t animGetDecompressWorkspaceSize(const timeVaryingData* tvd) {
  const animWorkspaceSizeFunc size_of = Decompressor(tvd->formatIndex).getWorkspaceSize;
  if (size_of == nullptr) {
    return 0;
  }
  return size_of(tvd);
}
DETIP_NATIVE(sub_82927A30, animGetDecompressWorkspaceSize);

// animInitWorkSpaceBuffer(workspace, tvd): lays workspace out for tvd's codec, if it has a workspace.
void animInitWorkSpaceBuffer(uint8_t* workspace, const timeVaryingData* tvd) {
  const animWorkspaceInitFunc init = Decompressor(tvd->formatIndex).initWorkspace;
  if (init == nullptr) {
    return;
  }
  init(workspace, tvd);
}
DETIP_NATIVE(sub_82927A60, animInitWorkSpaceBuffer);

// animGetDecompressorIndex(formatName): the codec table index of the codec named formatName, 0 for an unknown name.
uint16_t animGetDecompressorIndex(const char* formatName) {
  for (uint16_t index = 0; index < kNumDecompressors; ++index) {
    if (std::strcmp(kDecompressors[index].name, formatName) == 0) {
      return index;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82927A90, animGetDecompressorIndex);

// animDecompressStream(anim, interpPosition, tvd, outputBuffer, animatedBuffer, frames, lodMask, numChannels,
// numComponents, workSpace) (proposed name): decodes tvd's data through its codec, if it has data and the codec a
// decoder.
void animDecompressStream(const animState* anim, float interpPosition, const timeVaryingData* tvd, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannels, uint16_t numComponents, uint8_t* workSpace) {
  const void* data = tvd->data;
  if (data == nullptr) {
    return;
  }
  const animDecompressFunc decompress = Decompressor(tvd->formatIndex).decompress;
  if (decompress == nullptr) {
    return;
  }
  decompress(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask, numChannels, numComponents, workSpace);
}
DETIP_NATIVE(sub_82927AF8, animDecompressStream);

// animDecompress(anim): decodes the frames around the clock's position into the posed skeleton's pose: the joints of
// the current LOD, then the extra channels as one channel of numExtraChannels floats; mirrored if the state is.
void animDecompress(const animState* anim) {
  uint8_t* lod_mask = nullptr;
  skeleton::skeleton* skel;
  float* pose;
  float* extra_channels;
  uint8_t* pose_animated;
  uint8_t* extra_animated;
  uint16_t num_joints;
  float interp_position;
  uint32_t frames[4];
  animGetSkeleton(anim, &skel);
  skeleton::skeletonGetPoseBuffer(skel, &pose);
  skeleton::skeletonGetExtraChannelBuffer(skel, &extra_channels);
  skeleton::skeletonGetPoseAnimatedBuffer(skel, &pose_animated);
  skeleton::skeletonGetExtraAnimatedBuffer(skel, &extra_animated);
  skeleton::skeletonGetNumLODJointsAndMask(skel, &num_joints, &lod_mask);
  interpCalculateInterpolationFrames(anim, &interp_position, frames, 0);
  animDecompressStream(anim, interp_position, anim->header->frameDataPtr, pose, pose_animated, frames, lod_mask, num_joints, anim->numComponentsPerJoint, anim->workSpace);
  const timeVaryingData* extra = anim->header->extraChannelDataPtr;
  if (extra != nullptr) {
    animDecompressStream(anim, interp_position, extra, extra_channels, extra_animated, frames, nullptr, 1, anim->numExtraChannels, anim->workSpaceExtraChannels);
  }
  if (animGetMirrorMode(anim) == 1) {
    skeleton::skeletonMirror(skel);
  }
}
DETIP_NATIVE(sub_82927B68, animDecompress);

}  // namespace detip::native::anim
