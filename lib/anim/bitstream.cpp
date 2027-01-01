// bitstream, native: the anim library's BITSTREAM and QUAT_BITSTREAM codecs (and their 32 bit variants): a bitstream
// decoder set up on the stack for one decode, with the dequantisation and interpolation tables QUAT_BITSTREAM picks by
// the state's interpolation.

#include <cstdint>

#include "anim/anim_bitstream.h"
#include "core/native.h"
#include "lib/anim/anim.h"
#include "lib/bitstream/bitstream.h"
#include "math/math_keys.h"
#include "math/math_spline.h"

#pragma clang fp contract(off)

namespace detip::native::anim {

namespace {

using bitstream::bitstreamDequantiseFunc;
using bitstream::bitstreamInterpFunc;
using bitstream::BitstreamDecompressor;
using bitstream::BitstreamHeader;

// The identity joint record QUAT_BITSTREAM defaults to (0x82B94A80): the rotation (0, 0, 0, 1), a zero vector, then
// (1, 1, 1, 0).
constexpr float kQuatDefaults[bitstream::kJointFloats] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
constexpr uint32_t kQuatRecordFloats = bitstream::kJointFloats;

// The dequantise and interpolation functions of the tables (0x82B94990), with the decoder's argument list.

// 82929330: a rotation component sampled at frames 1 and 2 (no stage 1 version): (value + base) * scale of each, from
// the unsigned bits, into the two outputs.
void KeyRangeSplit(const uint32_t* values, [[maybe_unused]] float position, float shift, float base, float* out0, float* out1) {
  const float second = static_cast<float>(static_cast<double>(values[2]));
  const float first = static_cast<float>(static_cast<double>(values[1]));
  *out0 = (first + base) * shift;
  *out1 = (second + base) * shift;
}

void KeyRangeSample(const uint32_t* values, float position, float shift, float base, float* out0, [[maybe_unused]] float* out1) {
  animKeyRangeSample(values, position, shift, base, out0);
}

void CatmullRom(const uint32_t* values, float position, float shift, float base, float* out0, [[maybe_unused]] float* out1) {
  math::mathCatmullRomU32(values, position, shift, base, out0);
}

// 82929150 and 82929140 (no stage 1 version): the record's next free output after a rotation (4) and after the vector
// that follows it (8).
void NextOutputAfterRotation([[maybe_unused]] ml::mlQuat* outputBuffer, [[maybe_unused]] const ml::mlQuat* secondBuffer, [[maybe_unused]] float position, [[maybe_unused]] uint32_t flags, uint16_t* outputIdx) {
  *outputIdx = 4;
}

void NextOutputAfterVector([[maybe_unused]] ml::mlQuat* outputBuffer, [[maybe_unused]] const ml::mlQuat* secondBuffer, [[maybe_unused]] float position, [[maybe_unused]] uint32_t flags, uint16_t* outputIdx) {
  *outputIdx = 8;
}

// The tables, a function per component (12 each): the linear and Catmull-Rom dequantisers, then the interpolators of no
// interpolation and of the others. (The table at +96, with NextOutputAfterRotation, is not picked by either codec.)
constexpr bitstreamDequantiseFunc kDequantiseLinear[kQuatRecordFloats] = {KeyRangeSplit, KeyRangeSplit, KeyRangeSplit, KeyRangeSample, KeyRangeSample, KeyRangeSample, KeyRangeSample, KeyRangeSample, KeyRangeSample, nullptr, nullptr, nullptr};
constexpr bitstreamDequantiseFunc kDequantiseCatmullRom[kQuatRecordFloats] = {KeyRangeSplit, KeyRangeSplit, KeyRangeSplit, CatmullRom, CatmullRom, CatmullRom, CatmullRom, CatmullRom, CatmullRom, nullptr, nullptr, nullptr};
constexpr bitstreamInterpFunc kInterpNoneTable[kQuatRecordFloats] = {nullptr, nullptr, interpNullFromQuat, nullptr, nullptr, NextOutputAfterVector, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
constexpr bitstreamInterpFunc kInterpTable[kQuatRecordFloats] = {nullptr, nullptr, interpFromQuat, nullptr, nullptr, NextOutputAfterVector, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
[[maybe_unused]] constexpr bitstreamInterpFunc kInterpUnusedTable[kQuatRecordFloats] = {nullptr, nullptr, NextOutputAfterRotation, nullptr, nullptr, NextOutputAfterVector, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};

}  // namespace

// animQuatBitstreamDecompressor(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask,
// numChannelsToDecompress, numComponentsPerChannel, workSpace): decodes a QUAT_BITSTREAM stream into 12 float joint
// records (identity where not decoded) through the state's joint map and the LOD mask, the workspace its frame cache,
// with the frames the state's interpolation needs (one for none, two for linear, four for Catmull-Rom; another method
// keeps frame 1 alone), then one animated bit per channel.
void animQuatBitstreamDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, [[maybe_unused]] uint16_t numComponentsPerChannel, uint8_t* workSpace) {
  const BitstreamHeader* const header = static_cast<const BitstreamHeader*>(data);
  BitstreamDecompressor dec{};
  bitstream::bitstreamInit(&dec);
  bitstream::bitstreamSetNumChannels(&dec, numChannelsToDecompress);
  bitstream::bitstreamSetInterpPosition(&dec, interpPosition);
  bitstream::bitstreamSetNumInterpolatedChannels(&dec, numChannelsToDecompress);
  bitstream::bitstreamSetOutputRecordSize(&dec, kQuatRecordFloats);
  bitstream::animDecoderSetMode(&dec, bitstream::kModeCatmullRom);
  bitstream::bitstreamSetDefaultOutput(&dec, kQuatDefaults);
  bitstream::bitstreamSetNumDefaultOutputs(&dec, kQuatRecordFloats);
  bitstream::bitstreamSetChannelMask(&dec, lodMask);
  math::mathOptionsSetWord100(&dec, reinterpret_cast<bitstream::BitstreamCache*>(workSpace));
  bitstream::bitstreamSetJointMap(&dec, anim->jointMap);
  const uint32_t method = anim->interpMethod;  // animStateGetInterpMethod, folded
  if (method < 1) {
    bitstream::animDecoderSetInterpFunc(&dec, kInterpNoneTable);
    bitstream::bitstreamSetFrameMask(&dec, bitstream::kFramesOne);
  } else if (method == 1) {
    bitstream::animDecoderSetInterpDeqFunc(&dec, kDequantiseLinear);
    bitstream::animDecoderSetInterpFunc(&dec, kInterpTable);
    bitstream::bitstreamSetFrameMask(&dec, bitstream::kFramesTwo);
  } else if (method < 3) {
    bitstream::animDecoderSetInterpDeqFunc(&dec, kDequantiseCatmullRom);
    bitstream::animDecoderSetInterpFunc(&dec, kInterpTable);
    bitstream::bitstreamSetFrameMask(&dec, bitstream::kFramesAll);
  }
  bitstream::bitstreamDecompress(&dec, header, outputBuffer, frames);
  bitstream::bitstreamDecompressAnimatedInfo(&dec, header, animatedBuffer, 1);
}
DETIP_NATIVE(sub_829291B8, animQuatBitstreamDecompressor);

// animBitstreamDecompressor(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask,
// numChannelsToDecompress, numComponentsPerChannel, workSpace): decodes a BITSTREAM stream with the frames the state's
// interpolation needs (two for linear, four for Catmull-Rom, else frame 1 alone), then one animated bit per component.
void animBitstreamDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, [[maybe_unused]] uint16_t numComponentsPerChannel, uint8_t* workSpace) {
  const BitstreamHeader* const header = static_cast<const BitstreamHeader*>(data);
  BitstreamDecompressor dec{};
  bitstream::bitstreamInit(&dec);
  bitstream::bitstreamSetNumChannels(&dec, numChannelsToDecompress);
  bitstream::bitstreamSetInterpPosition(&dec, interpPosition);
  bitstream::bitstreamSetNumInterpolatedChannels(&dec, numChannelsToDecompress);
  bitstream::bitstreamSetChannelMask(&dec, lodMask);
  math::mathOptionsSetWord100(&dec, reinterpret_cast<bitstream::BitstreamCache*>(workSpace));
  const int32_t method = static_cast<int32_t>(anim->interpMethod);
  if (method == 1) {
    bitstream::animDecoderSetSingleInterpDeqFunc(&dec, KeyRangeSample);
    bitstream::bitstreamSetFrameMask(&dec, bitstream::kFramesTwo);
  } else if (method == 2) {
    bitstream::animDecoderSetSingleInterpDeqFunc(&dec, CatmullRom);
    bitstream::bitstreamSetFrameMask(&dec, bitstream::kFramesAll);
  }
  bitstream::bitstreamDecompress(&dec, header, outputBuffer, frames);
  bitstream::bitstreamDecompressAnimatedInfo(&dec, header, animatedBuffer, 0);
}
DETIP_NATIVE(sub_82929490, animBitstreamDecompressor);

// The plain bitstream codecs' workspace layout (82929178, no stage 1 version): a frame cache of plain floats for tvd's
// stream. Nothing happens without a header or a buffer.
void animBitstreamInitPlainBuffer(uint8_t* buffer, const timeVaryingData* tvd) {
  const BitstreamHeader* const header = static_cast<const BitstreamHeader*>(tvd->data.get());
  if (header == nullptr || buffer == nullptr) {
    return;
  }
  bitstream::bitstreamInitCache(reinterpret_cast<bitstream::BitstreamCache*>(buffer), header, 0);
}

}  // namespace detip::native::anim
