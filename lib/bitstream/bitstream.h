#pragma once

// bitstream, native: the R1Engine bitstream codec (stage 1 lib/bitstream), by the source file each function mirrors.
// Each is marked with its guest symbol where it is defined. The frame cache's decoders are in math/math_keys.h.

#include <cstdint>

#include "lib/bitstream/bitstream_types.h"
#include "ml/ml_types.h"

namespace detip::native::bitstream {

// bitstream.cpp
void bitstreamInit(BitstreamDecompressor* dec);
void bitstreamSetJointMap(BitstreamDecompressor* dec, const uint16_t* jointMap);
void bitstreamSetNumChannels(BitstreamDecompressor* dec, uint16_t numChannels);
void bitstreamSetOutputRecordSize(BitstreamDecompressor* dec, uint16_t size);
void bitstreamSetNumInterpolatedChannels(BitstreamDecompressor* dec, uint16_t count);
void bitstreamSetFrameMask(BitstreamDecompressor* dec, uint8_t mask);
void bitstreamSetChannelMask(BitstreamDecompressor* dec, const uint8_t* mask);
void bitstreamSetDefaultOutput(BitstreamDecompressor* dec, const float* outputs);
void bitstreamSetNumDefaultOutputs(BitstreamDecompressor* dec, uint32_t count);
void bitstreamSetInterpPosition(BitstreamDecompressor* dec, float position);
void DecodeBitstream(BitstreamDecompressor* dec, uint8_t numBits, uint32_t skip);
void SetStreams(BitstreamDecompressor* dec, const BitstreamHeader* header, const uint32_t* frames, uint8_t frameMask);
void bitstreamDecompress(BitstreamDecompressor* dec, const BitstreamHeader* header, float* outputBuffer, const uint32_t* frames);
void bitstreamDecompressAnimatedInfo(BitstreamDecompressor* dec, const BitstreamHeader* header, uint8_t* buffer, uint32_t bitPerChannel);
void DecompressData(const BitstreamHeader* header, BitstreamDecompressor* dec, float* outputBuffer, float* secondBuffer, uint16_t* outputIdx, uint16_t* inputIdx, uint32_t interp, uint32_t incOnly);
void DecompressChannels(const BitstreamHeader* header, float* buffer, BitstreamDecompressor* dec);

// The decoder settings the guest's linker folded into other functions' bodies (animDecoderSetMode 82969C30,
// animDecoderSetInterpDeqFunc 82969AA8, animDecoderSetInterpFunc 82969AB0, animDecoderSetSingleInterpDeqFunc 82721F78;
// native only, unmarked).
void animDecoderSetMode(BitstreamDecompressor* dec, uint32_t mode);
void animDecoderSetInterpDeqFunc(BitstreamDecompressor* dec, const bitstreamDequantiseFunc* table);
void animDecoderSetInterpFunc(BitstreamDecompressor* dec, const bitstreamInterpFunc* table);
void animDecoderSetSingleInterpDeqFunc(BitstreamDecompressor* dec, bitstreamDequantiseFunc func);

// cache.cpp
uint32_t bitstreamGetCacheSize(const BitstreamHeader* header);
void bitstreamInitCache(BitstreamCache* cache, const BitstreamHeader* header, uint32_t interpMode);

// interpolate.cpp
void InterpolateNoneVMX(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer);
void InterpolateLinear(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer);
void InterpolateCatmullrom(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer);
void InterpolateCatmullromQuatVMX(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer);
void InterpolateLinearQuatVMX(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer);
void Interpolate(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer);

// vmx.cpp. A vector is four lanes in the guest's element order (x, y, z, w); bitstreamVector_s holds one as words.
struct bitstreamVector_s {
  uint32_t word[4];
};
void DecompressJointFrameLoVMX(const BitstreamHeader* header, BitstreamDecompressor* params, const uint8_t* input, float* outputBuffer, uint32_t numFloats);
void IncrementPointers(const uint8_t** stream0, const uint8_t** stream1, const uint8_t** stream2, const uint8_t** stream3, uint32_t* bit0, uint32_t* bit1, uint32_t* bit2, uint32_t* bit3, uint32_t bits);
void SetupStreams(const BitstreamHeader* header, const uint32_t* frames, const uint8_t** stream0, const uint8_t** stream1, const uint8_t** stream2, const uint8_t** stream3, uint32_t* bit0, uint32_t* bit1, uint32_t* bit2, uint32_t* bit3, bitstreamVector_s* shift0, bitstreamVector_s* shift1, bitstreamVector_s* shift2, bitstreamVector_s* shift3);
void SetupVMX(const BitstreamHeader* header, const BitstreamDecompressor* dec, bitstreamVector_s* x, bitstreamVector_s* y, bitstreamVector_s* z, bitstreamVector_s* qx, bitstreamVector_s* qy, bitstreamVector_s* constant0, bitstreamVector_s* constant1, bitstreamVector_s* constant2, bitstreamVector_s* constant5, bitstreamVector_s* constant3, bitstreamVector_s* constant4);
ml::mlQuat XMQuaternionLerpV(const ml::mlQuat& q0, const ml::mlQuat& q1, const ml::mlQuat& t);
void XMVectorCatmullromGenerateCoefficients(ml::mlQuat* weight0, ml::mlQuat* weight1, ml::mlQuat* weight2, ml::mlQuat* weight3, const ml::mlQuat& t);
void DecompressChannelsCatmullRomVMX(const BitstreamHeader* header, const uint32_t* frames, float* outputBuffer, BitstreamDecompressor* dec);

}  // namespace detip::native::bitstream
