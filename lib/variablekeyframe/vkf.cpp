// vkf, native: the variable key frame codec: the decoder's settings, the decoder of a stream's channels at a frame, and
// the stream's animated flags.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/variablekeyframe/vkf.h"
#include "math/math_bits.h"

#pragma clang fp contract(off)

namespace detip::native::variablekeyframe {

namespace {

// The two bit mode of the component at bit (two bits a component, from the low bits of each word up).
uint32_t ComponentMode(const VKFHeader* header, uint32_t bit) {
  const uint32_t word = header->componentModes[bit >> 5];
  const uint32_t shift = bit & 0x1F;
  return (word & (3u << shift)) >> shift;
}

// Whether the component at bit is animated: keyed or stored every frame.
bool ComponentAnimated(const VKFHeader* header, uint32_t bit) {
  const uint32_t mode = ComponentMode(header, bit);
  return mode == kComponentKeyed || mode == kComponentEveryFrame;
}

uint32_t LoadBig32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

// slw: value shifted left by the low six bits of count, 0 from 32 up.
uint32_t ShiftLeft(uint32_t value, uint32_t count) {
  return (count & 0x20) != 0 ? 0 : value << (count & 0x1F);
}

// The mask of a bits wide field as the original builds it, (1 << bits) - 1 through slw: all ones from 32 bits up.
uint32_t FieldMask(uint32_t bits) {
  return ShiftLeft(1, bits) - 1;
}

// The field at bit offset of the bit stream: the word holding its first bit shifted down, with the bits of the word
// after it above.
uint32_t ReadField(const uint8_t* stream, uint32_t offset, uint32_t mask) {
  const uint8_t* const word = stream + ((offset >> 3) & 0x1FFFFFFCu);
  const uint32_t shift = offset & 0x1F;
  const uint32_t high = (LoadBig32(word + 4) << 1) << (31 - shift);
  const uint32_t low = LoadBig32(word) >> shift;
  return (high | low) & mask;
}

// What the channels of one vkfDecompress call share, and the stream position carried from channel to channel.
struct DecodeState {
  const VKFDecompressor* dec;
  const VKFHeader* header;
  const uint32_t* frames;          // [1] the key frame, [2] the next frame
  uint32_t frame;                  // frames[1]
  float time;                      // the frame plus the interpolation position
  const VKFChannelHeader* channel;  // the next stored component's channel header
  uint32_t* workspace;             // the next keyed component's workspace word: the bit offset of its current key
  uint32_t modeBit;                // the next component's bit in componentModes
  float position;                  // the last blend position worked out, which a later rotation blend reuses
};

// A stored component at the decoder's frame and, when the decoder interpolates, the value it blends toward and how far.
struct ComponentSample {
  float value;
  float next;
  float position;
  bool interpolate;
};

// (next - value) * position + value.
float Blend(const ComponentSample& sample) {
  return sample.value + (sample.next - sample.value) * sample.position;
}

// An every frame component: the values stored for frames[1] and frames[2], blended by the decoder's position.
ComponentSample SampleEveryFrame(const DecodeState& s) {
  const VKFChannelHeader* const channel = s.channel;
  const uint32_t bits = channel->valueBits;
  const uint32_t mask = FieldMask(bits);
  const uint8_t* const stream = channel->baseKey;
  const float scale = channel->scale;
  const float base = channel->base;
  ComponentSample sample{};
  sample.value = base + static_cast<float>(ReadField(stream, s.frames[1] * bits, mask)) * scale;
  sample.interpolate = s.dec->interpMethod != kInterpNone;
  if (sample.interpolate) {
    sample.next = base + static_cast<float>(ReadField(stream, s.frames[2] * bits, mask)) * scale;
    sample.position = s.dec->interpPosition;
  }
  return sample;
}

// A keyed component: moves its workspace word to the last key at or before the frame (back to the first key when the
// frame went back past it), then samples that key and the next, blended by where the time falls between their frames.
// Retail quirk: after going back to the first key, its frame counts as 0 without being read.
ComponentSample SampleKeyed(const DecodeState& s) {
  const VKFChannelHeader* const channel = s.channel;
  const uint8_t* const stream = channel->baseKey;
  const uint32_t frameBits = s.header->frameBits;
  const uint32_t stride = (channel->valueBits + frameBits) & 0xFFFF;
  const uint32_t frameMask = FieldMask(frameBits);
  uint32_t* const cursor = s.workspace;
  uint32_t keyFrame = ReadField(stream, *cursor, frameMask);
  if (s.frame < keyFrame) {
    keyFrame = 0;
    *cursor = 0;
  }
  uint32_t nextFrame = ReadField(stream, *cursor + stride, frameMask);
  while (s.frame >= nextFrame) {
    keyFrame = nextFrame;
    const uint32_t key = *cursor + stride;
    *cursor = key;
    nextFrame = ReadField(stream, key + stride, frameMask);
  }
  const uint32_t valueBit = *cursor + frameBits;
  const uint32_t valueMask = FieldMask(channel->valueBits);
  const float scale = channel->scale;
  const float base = channel->base;
  ComponentSample sample{};
  sample.value = base + static_cast<float>(ReadField(stream, valueBit, valueMask)) * scale;
  sample.interpolate = s.dec->interpMethod != kInterpNone;
  if (sample.interpolate) {
    sample.next = base + static_cast<float>(ReadField(stream, valueBit + stride, valueMask)) * scale;
    sample.position = (s.time - static_cast<float>(keyFrame)) / static_cast<float>(nextFrame - keyFrame);
  }
  return sample;
}

// A channel the LOD mask leaves out: its outputs become the decoder's defaults, and the stream steps past its
// components.
void SkipChannel(DecodeState& s, float* output) {
  std::memcpy(output, s.dec->defaultValues, s.dec->outputBufferSize * sizeof(float));
  for (uint32_t left = s.header->numComponents; left != 0; --left) {
    const uint32_t mode = ComponentMode(s.header, s.modeBit);
    s.modeBit += 2;
    if (mode == kComponentKeyed) {
      ++s.workspace;
    }
    if (mode != kComponentDefault) {
      ++s.channel;
    }
  }
}

// The rotation of a VKF_DECOMPRESS_QUAT channel: up to three components, x, y and z, then w = 1 after them; when any of
// them is stored, the rotation is blended toward the next key (or with VKF_INTERP_NONE only its w made not negative).
// Returns the components decoded.
uint32_t DecodeRotation(DecodeState& s, float* out) {
  const VKFDecompressor* const dec = s.dec;
  const VKFHeader* const header = s.header;
  ml::mlQuat next{};  // each of x, y and z at the next key, which VKFInterpFromQuat blends toward
  float* const nextLanes = &next.x;
  bool blend = false;
  uint32_t component = 0;
  for (; component < 3 && component < header->numComponents; ++component) {
    const uint32_t mode = ComponentMode(header, s.modeBit);
    s.modeBit += 2;
    if (mode == kComponentDefault || mode == kComponentConstant) {
      float value;
      if (mode == kComponentDefault) {
        value = header->defaults[component];
      } else {
        value = s.channel->base;
        ++s.channel;
      }
      nextLanes[component] = value;
      out[component] = value;
      continue;
    }
    const ComponentSample sample = mode == kComponentEveryFrame ? SampleEveryFrame(s) : SampleKeyed(s);
    out[component] = sample.value;
    if (sample.interpolate) {
      s.position = sample.position;
      nextLanes[component] = sample.next;
      blend = true;
    } else if (dec->decompressMode == kDecompressQuat) {
      blend = true;
    }
    if (mode == kComponentKeyed) {
      ++s.workspace;
    }
    ++s.channel;
  }
  out[component] = 1.0f;
  if (blend) {
    if (dec->interpMethod == kInterpNone) {
      // Retail quirk: always the fourth output, which is the w just set to 1 unless the channel has fewer than three
      // components.
      const float w = out[3];
      if (w < 0.0f) {
        out[3] = -w;
      }
    } else {
      VKFInterpFromQuat(reinterpret_cast<ml::mlQuat*>(out), &next, s.position);
    }
  }
  return component;
}

// One channel's outputs. A VKF_DECOMPRESS_QUAT channel puts its rotation in outputs 0 to 3 and leaves a gap after its
// sixth component (the translation's w).
void DecodeChannel(DecodeState& s, float* out) {
  const VKFDecompressor* const dec = s.dec;
  const VKFHeader* const header = s.header;
  uint32_t component = 0;
  uint32_t slot = 0;
  if (dec->decompressMode != kDecompressNormal) {
    component = DecodeRotation(s, out);
    slot = component + 1;
  }
  for (; component < header->numComponents; ++component) {
    const uint32_t mode = ComponentMode(header, s.modeBit);
    float value;
    if (mode == kComponentDefault) {
      value = header->defaults[component];
    } else if (mode == kComponentConstant) {
      value = s.channel->base;
      ++s.channel;
    } else if (mode == kComponentEveryFrame) {
      const ComponentSample sample = SampleEveryFrame(s);
      value = sample.interpolate ? Blend(sample) : sample.value;
      ++s.channel;
    } else {
      const ComponentSample sample = SampleKeyed(s);
      if (sample.interpolate) {
        s.position = sample.position;
        value = Blend(sample);
      } else {
        value = sample.value;
      }
      ++s.workspace;
      ++s.channel;
    }
    out[slot] = value;
    ++slot;
    s.modeBit += 2;
    if (dec->decompressMode != kDecompressNormal && component == 5) {
      ++slot;
    }
  }
}

}  // namespace

// vkfDecompressAnimatedInfo(dec, vkfheader, animatedBuffer, bitPerChannel): the animated flags of the stream. With
// bitPerChannel, one bit per channel, set when any of its components is animated; a channel the joint map skips keeps
// its bit (and its components are not stepped past), and so does an unanimated one when there is a joint map. Without
// it, one bit per component.
void vkfDecompressAnimatedInfo(const VKFDecompressor* dec, const VKFHeader* vkfheader, uint8_t* animatedBuffer, uint32_t bitPerChannel) {
  uint32_t bit = 0;
  uint32_t componentBit = 0;
  uint32_t mapped = 0;
  for (uint32_t channel = 0; channel < dec->numChannels; ++channel) {
    if (bitPerChannel != 0) {
      const uint16_t* const jointMap = dec->jointMap;
      bool counted = false;
      if (jointMap == nullptr || jointMap[mapped] == channel) {
        bool animated = false;
        const uint16_t components = vkfheader->numComponents;
        ++mapped;
        if (components != 0) {
          for (uint32_t left = components; left != 0; --left) {
            if (ComponentAnimated(vkfheader, bit)) {
              animated = true;
            }
            bit += 2;
          }
          counted = animated;
        }
      }
      if (counted) {
        math::mathBitSet(animatedBuffer, channel);
      } else if (jointMap == nullptr) {
        math::mathBitClear(animatedBuffer, channel);
      }
      continue;
    }
    for (uint32_t component = 0; component < vkfheader->numComponents; ++component) {
      if (ComponentAnimated(vkfheader, bit)) {
        math::mathBitSet(animatedBuffer, componentBit);
      } else {
        math::mathBitClear(animatedBuffer, componentBit);
      }
      bit += 2;
      ++componentBit;
    }
  }
}
DETIP_NATIVE(sub_82A73A08, vkfDecompressAnimatedInfo);

// vkfInit(dec): a decoder with nothing set, at position 0.
void vkfInit(VKFDecompressor* dec) {
  dec->decompressMode = 0;
  dec->interpMethod = 0;
  dec->numChannels = 0;
  dec->interpPosition = 0.0f;
  dec->outputBufferSize = 0;
  dec->lodMask = nullptr;
  dec->defaultValues = nullptr;
  dec->workspacePtr = nullptr;
  dec->jointMap = nullptr;
}
DETIP_NATIVE(sub_82A73BA0, vkfInit);

// vkfSetJointMap(dec, jointMap) (proposed name; the retail linker folded it with every setter of a word at +0x1C): the
// channel each group of components feeds.
void vkfSetJointMap(VKFDecompressor* dec, const uint16_t* jointMap) {
  dec->jointMap = jointMap;
}
DETIP_NATIVE(sub_82A73BD8, vkfSetJointMap);

// vkfSetDefaultOutput(dec, outputs): the values of channels the stream does not decode.
void vkfSetDefaultOutput(VKFDecompressor* dec, const float* outputs) {
  dec->defaultValues = outputs;
}
DETIP_NATIVE(sub_82A73BE0, vkfSetDefaultOutput);

// vkfSetChannelMask(dec, mask): the LOD mask of the channels to decode.
void vkfSetChannelMask(VKFDecompressor* dec, const uint8_t* mask) {
  dec->lodMask = mask;
}
DETIP_NATIVE(sub_82A73BE8, vkfSetChannelMask);

// vkfSetInterpMethod(dec, method): how key frames are interpolated.
void vkfSetInterpMethod(VKFDecompressor* dec, uint32_t method) {
  dec->interpMethod = method;
}
DETIP_NATIVE(sub_82A73BF8, vkfSetInterpMethod);

// vkfSetInterpPosition(dec, pos): the position between key frames to decode at.
void vkfSetInterpPosition(VKFDecompressor* dec, float pos) {
  dec->interpPosition = pos;
}
DETIP_NATIVE(sub_82A73C00, vkfSetInterpPosition);

// vkfSetNumChannels(dec, numChannels): the channels to decode.
void vkfSetNumChannels(VKFDecompressor* dec, uint16_t numChannels) {
  dec->numChannels = numChannels;
}
DETIP_NATIVE(sub_82A73C08, vkfSetNumChannels);

// vkfSetWorkspace(dec, workspace): the decoder's workspace, a word per keyed component.
void vkfSetWorkspace(VKFDecompressor* dec, uint32_t* workspace) {
  dec->workspacePtr = workspace;
}
DETIP_NATIVE(sub_82A73C18, vkfSetWorkspace);

void vkfSetDecompressMode(VKFDecompressor* dec, uint32_t mode) {
  dec->decompressMode = mode;
}

void vkfSetOutputBufferSize(VKFDecompressor* dec, uint32_t size) {
  dec->outputBufferSize = size;
}

// vkfDecompress(dec, vkfheader, outputBuffer, frames): decodes the stream's channels at frames[1] plus the interpolation
// position into outputBuffer, outputBufferSize floats a channel. A channel the joint map skips keeps its outputs; one
// the LOD mask leaves out gets the defaults. Retail quirk, as in the beta: the outputs do not move on past a channel the
// LOD mask leaves out, so the next channel decodes over its defaults.
void vkfDecompress(const VKFDecompressor* dec, const VKFHeader* vkfheader, float* outputBuffer, const uint32_t* frames) {
  DecodeState s{};
  s.dec = dec;
  s.header = vkfheader;
  s.frames = frames;
  s.frame = frames[1];
  s.time = static_cast<float>(s.frame) + dec->interpPosition;
  s.workspace = dec->workspacePtr;
  s.channel = vkfheader->channelHeaders;
  s.modeBit = 0;
  s.position = 0.0f;
  float* output = outputBuffer;
  uint32_t mapped = 0;
  for (uint32_t channel = 0; channel < dec->numChannels; ++channel) {
    const uint16_t* const jointMap = dec->jointMap;
    if (jointMap != nullptr) {
      if (jointMap[mapped] != channel) {
        output += dec->outputBufferSize;
        continue;
      }
      ++mapped;
    }
    if (dec->lodMask != nullptr && dec->lodMask[channel] == 0) {
      SkipChannel(s, output);
      continue;
    }
    DecodeChannel(s, output);
    output += dec->outputBufferSize;
  }
}
DETIP_NATIVE(sub_82A73C20, vkfDecompress);

}  // namespace detip::native::variablekeyframe
