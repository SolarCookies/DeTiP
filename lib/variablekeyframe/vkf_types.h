#pragma once

// variablekeyframe, native: the structures of the variable key frame codec (stage 1 lib/variablekeyframe) on host data.
//
// The header and its channel headers are the asset record a VARIABLE or QUAT_VARIABLE stream's timeVaryingData points
// to: their numbers are host order (the loader converts them); a channel header's bit stream stays as the asset has it
// and is read as big endian words, a field from the low bits of a word up, with 4 readable bytes after its last word.
// The decoder lives on its caller's stack for one decode and holds plain pointers.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::variablekeyframe {

// How a stored component's values are packed (the beta's VKFChannelHeader; one per component, despite the name).
struct VKFChannelHeader {
  Ptr<const uint8_t> baseKey;  // +0x00 the bit stream of its values, or for a keyed component of its keys
  float base;                  // +0x04 the value of a stored 0, and the whole value of a constant component
  float scale;                 // +0x08 the value of each stored step
  uint32_t valueBits;          // +0x0C the bits of each stored value
};

// The header of a variable key frame stream (the beta's uncompressedVKFHeader).
struct VKFHeader {
  Ptr<const VKFChannelHeader> channelHeaders;  // +0x00 one for each component that is not a default, in order
  uint32_t workspaceCount;                     // +0x04 the beta's name; vkfDecompress does not read it
  uint16_t frameBits;                          // +0x08 the bits of a key's frame number
  uint16_t numComponents;                      // +0x0A the components of each channel
  Ptr<const float> defaults;                   // +0x0C the value of each default component
  uint32_t componentModes[1];                  // +0x10 two bits per component, from the low bits of each word up
};

// VKFDecompressor: the decoder's settings (vkfInit writes every field).
struct VKFDecompressor {
  uint32_t decompressMode;     // VKFDecompressMode
  uint32_t interpMethod;       // VKFInterpMethod
  uint32_t numChannels;
  uint32_t outputBufferSize;   // floats a channel
  float interpPosition;
  const uint8_t* lodMask;
  const float* defaultValues;
  const uint16_t* jointMap;    // the channel each group of components feeds
  uint32_t* workspacePtr;      // a word per keyed component: the bit offset of its current key
};

// A component's two bit mode in componentModes.
inline constexpr uint32_t kComponentDefault = 0;     // the header's default value
inline constexpr uint32_t kComponentConstant = 1;    // its channel header's base
inline constexpr uint32_t kComponentKeyed = 2;       // keys at chosen frames, each a frame number then a value
inline constexpr uint32_t kComponentEveryFrame = 3;  // a value for every frame

// VKFDecompressMode: VKF_DECOMPRESS_QUAT channels start with a rotation, x, y and z with w implied, then a translation.
inline constexpr uint32_t kDecompressNormal = 0;
inline constexpr uint32_t kDecompressQuat = 1;

// VKFInterpMethod: VKF_INTERP_NONE decodes at the key frame, VKF_INTERP_LINEAR blends toward the next.
inline constexpr uint32_t kInterpNone = 0;
inline constexpr uint32_t kInterpLinear = 1;

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 lib/variablekeyframe/vkf.cpp).
static_assert(sizeof(VKFChannelHeader) == 0x10 && offsetof(VKFHeader, componentModes) == 0x10);
#endif

}  // namespace detip::native::variablekeyframe
