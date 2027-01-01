#pragma once

// variablekeyframe, native: the variable key frame codec (stage 1 lib/variablekeyframe), by the source file each function
// mirrors. Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "lib/variablekeyframe/vkf_types.h"
#include "ml/ml_types.h"

namespace detip::native::variablekeyframe {

// vkf.cpp
void vkfDecompressAnimatedInfo(const VKFDecompressor* dec, const VKFHeader* vkfheader, uint8_t* animatedBuffer, uint32_t bitPerChannel);
void vkfInit(VKFDecompressor* dec);
void vkfSetJointMap(VKFDecompressor* dec, const uint16_t* jointMap);
void vkfSetDefaultOutput(VKFDecompressor* dec, const float* outputs);
void vkfSetChannelMask(VKFDecompressor* dec, const uint8_t* mask);
void vkfSetInterpMethod(VKFDecompressor* dec, uint32_t method);
void vkfSetInterpPosition(VKFDecompressor* dec, float pos);
void vkfSetNumChannels(VKFDecompressor* dec, uint16_t numChannels);
void vkfSetWorkspace(VKFDecompressor* dec, uint32_t* workspace);
void vkfDecompress(const VKFDecompressor* dec, const VKFHeader* vkfheader, float* outputBuffer, const uint32_t* frames);

// The settings the guest's linker folded into other functions' bodies (vkfSetDecompressMode, a store of the word at +0,
// and vkfSetOutputBufferSize, which it folded with skeletonSetJointsParentScaleCompensate; native only, unmarked).
void vkfSetDecompressMode(VKFDecompressor* dec, uint32_t mode);
void vkfSetOutputBufferSize(VKFDecompressor* dec, uint32_t size);

// interpolate.cpp
void VKFInterpFromQuat(ml::mlQuat* outputBuffer, const ml::mlQuat* secondBuffer, float position);

}  // namespace detip::native::variablekeyframe
