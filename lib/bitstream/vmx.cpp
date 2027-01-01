// vmx, native: the bitstream codec's VMX decoders: their set up (the constant vectors and the dequantisation vectors
// handed out, the four frame streams started), the helper that steps the streams, the quaternion blend, the Catmull-Rom
// coefficients, the one frame joint decoder and the four frame Catmull-Rom joint decoder. The vector work is done lane
// by lane as the generated code works it (bitstream_vector.h); the registers the original leaves changed have no host
// meaning and are not handed back.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/bitstream/bitstream.h"
#include "lib/bitstream/bitstream_bits.h"
#include "lib/bitstream/bitstream_vector.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::bitstream {

namespace {

using ml::mlQuat;
namespace fpu = ml::fpu;

// The decoders' constant vectors (0x82B94B50): the x, y and z lane masks, the unit (1 in the last word), the 0x1F byte
// mask and the byte reversing permute.
constexpr bitstreamVector_s kVmxConstants[6] = {
    {{0xFFFFFFFFu, 0, 0, 0}},
    {{0, 0xFFFFFFFFu, 0, 0}},
    {{0, 0, 0xFFFFFFFFu, 0}},
    {{0, 0, 0, 1}},
    {{0x1F1F1F1Fu, 0x1F1F1F1Fu, 0x1F1F1F1Fu, 0x1F1F1F1Fu}},
    {{0x0F0E0D0Cu, 0x0B0A0908u, 0x07060504u, 0x03020100u}},
};

// The Catmull-Rom basis the coefficients are built from (0x82048180): -2.5, 1.5, -2, -0.5.
constexpr float kBasis[4] = {-2.5f, 1.5f, -2.0f, -0.5f};

// The extra channel's Catmull-Rom basis, scalar.
constexpr float kBasisHalf = 0.5f;        // 0x82000AB8
constexpr float kBasisTwo = 2.0f;         // 0x82000AB4
constexpr float kBasisTwoAndHalf = 2.5f;  // 0x82048178
constexpr float kBasisOneAndHalf = 1.5f;  // 0x8202EC80

// A joint record's flags, the top byte of a word made of the record's flag byte and the two after it: x, y and z
// present, held (present without new bits), and the records that follow the rotation (1: the one at +32, 2: the one at
// +16, 3: both).
constexpr uint32_t kPresent[3] = {0x80000000u, 0x40000000u, 0x20000000u};
constexpr uint32_t kHeld[3] = {0x10000000u, 0x08000000u, 0x04000000u};
constexpr uint32_t kFollowingRecords = 0x03000000;
constexpr uint32_t kFollowingLast = 0x01000000;
constexpr uint32_t kFollowingMiddle = 0x02000000;
constexpr uint32_t kFollowingBoth = 0x03000000;
constexpr uint32_t kExtraPresent = 0x80;
constexpr uint32_t kExtraHeld = 0x10;

// The components per channel with an extra float channel after the joint's three records, its scale (header shift +36
// bytes) and its output (+44 bytes).
constexpr uint32_t kComponentsWithExtra = 10;
constexpr uint32_t kExtraScale = 9;
constexpr uint32_t kExtraOutput = 11;

constexpr uint32_t kJointMiddle = 4;
constexpr uint32_t kJointLast = 8;

float AsFloat(uint32_t word) {
  return std::bit_cast<float>(word);
}

mlQuat VectorOf(const bitstreamVector_s& v) {
  return {AsFloat(v.word[0]), AsFloat(v.word[1]), AsFloat(v.word[2]), AsFloat(v.word[3])};
}

void CopyFloats(bitstreamVector_s* destination, const float* source) {
  for (int i = 0; i < 4; ++i) {
    destination->word[i] = std::bit_cast<uint32_t>(source[i]);
  }
}

// The flag word of a record: its flag byte and the two after it, the first on top.
uint32_t FlagWord(const uint8_t* channel) {
  return (static_cast<uint32_t>(channel[0]) << 24) | (static_cast<uint32_t>(channel[1]) << 16) | (static_cast<uint32_t>(channel[2]) << 8);
}

float WordToFloat(uint32_t value) {
  return static_cast<float>(static_cast<double>(static_cast<int64_t>(value)));
}

// The one frame joint decoder's reader: the stream word the window starts at, the bit offset into it, and the shift
// (the bit in the window, a signed saturating byte).
struct JointReader {
  BitstreamDecompressor* params;
  const uint8_t* word;
  uint32_t bitOffset;
  uint8_t shift;
};

// One record of a joint, read with flags: each present component takes the next base value; unless held it also reads
// its bit count's bits from the 16 byte window at the shift, added to the base value with saturation, its lane read.
// Then the stream moves on by the whole words of the bits it took and the read lanes take their values scaled (the
// others keep what the output held).
mlQuat DecodeOneFrameRecord(JointReader& reader, uint32_t flags, const mlQuat& scale, const float* output) {
  const uint8_t* const window = reader.word;
  int32_t values[3] = {};
  bool read[3] = {};
  uint32_t bits = 0;
  BitstreamDecompressor* const params = reader.params;
  for (int lane = 0; lane < 3; ++lane) {
    if ((flags & kPresent[lane]) == 0) {
      continue;
    }
    const int32_t base = LoadBig16(params->baseStream);
    if ((flags & kHeld[lane]) == 0) {
      const uint8_t count = params->numBitStream[0];
      const uint32_t raw = WindowBits(window, reader.shift & 127u);
      ++params->numBitStream;
      read[lane] = true;
      reader.shift = AddSaturateSignedByte(reader.shift, count);
      bits += count;
      values[lane] = AddSaturateWord(static_cast<int32_t>(raw & CountMask(count)), base);
    }
    params->baseStream += 2;
  }
  const uint32_t position = bits + reader.bitOffset;
  reader.shift &= 0x1F;
  reader.word += (position >> 3) & 0x1FFFFFFCu;
  reader.bitOffset = position & 0x1F;
  mlQuat result = {output[0], output[1], output[2], output[3]};
  for (int lane = 0; lane < 3; ++lane) {
    if (read[lane]) {
      vmx::Lane(result, lane) = vmx::Lane(scale, lane) * static_cast<float>(values[lane]);
    }
  }
  return result;
}

void StoreQuat(float* output, const mlQuat& value) {
  output[0] = value.x;
  output[1] = value.y;
  output[2] = value.z;
  output[3] = value.w;
}

// The extra float channel after a joint's records: present, it takes the next base value, and unless held its bits
// (read from the two stream words with plain shifts) plus the base, as an unsigned word, scaled to output +44.
void DecodeOneFrameExtra(JointReader& reader, const BitstreamHeader* header, float* output, const uint8_t*& channel) {
  const uint32_t flags = *channel++;
  if ((flags & kExtraPresent) == 0) {
    return;
  }
  BitstreamDecompressor* const params = reader.params;
  if ((flags & kExtraHeld) == 0) {
    const uint32_t offset = reader.bitOffset & 0xFF;
    const int32_t base = LoadBig16(params->baseStream);
    const uint32_t count = params->numBitStream[0];
    const uint32_t mask = ShiftLeftWord(1, count) - 1;
    reader.shift = AddSaturateSignedByte(reader.shift, static_cast<uint8_t>(count)) & 0x1F;
    const float scale = header->shift[kExtraScale];
    const uint32_t position = count + reader.bitOffset;
    const uint32_t value = ReadField(reader.word, offset, mask) + static_cast<uint32_t>(base);
    ++params->numBitStream;
    reader.bitOffset = position & 0x1F;
    reader.word += (position >> 3) & 0x1FFFFFFCu;
    output[kExtraOutput] = WordToFloat(value) * scale;
  }
  params->baseStream += 2;
}

// The four frame decoder's state: each frame's stream, bit offset and shift (an unsigned saturating byte), the bit count
// nibbles read so far and the bits the current record took (a signed saturating byte).
struct FourFrameReader {
  BitstreamDecompressor* dec;
  const uint8_t* stream[4];
  uint32_t bit[4];
  uint8_t shift[4];
  uint32_t countsRead;
  uint8_t taken;
};

// The next component's bit count: the next nibble of the bit count stream (the low one of a byte first) plus one.
uint8_t NextCount(FourFrameReader& reader) {
  const uint8_t packed = reader.dec->numBitStream[reader.countsRead >> 1];
  const uint8_t nibble = (reader.countsRead & 1) != 0 ? packed >> 4 : packed & 0xF;
  ++reader.countsRead;
  return AddSaturateUnsignedByte(nibble, 1);
}

// The next component's bits from the frame windows first to last: each window read at its frame's shift; every frame's
// shift (all four) and the bits the record took move on by the count. Returns the count's mask.
uint32_t ReadComponentBits(FourFrameReader& reader, const uint8_t* const (&windows)[4], int first, int last, uint32_t (&raw)[4]) {
  const uint8_t count = NextCount(reader);
  for (int frame = first; frame <= last; ++frame) {
    raw[frame] = WindowBits(windows[frame], reader.shift[frame] & 127u);
  }
  reader.taken = AddSaturateSignedByte(reader.taken, count);
  for (uint8_t& shift : reader.shift) {
    shift = AddSaturateUnsignedByte(shift, count);
  }
  return CountMask(count);
}

// After a rotation's or a record's components: the shifts keep their bit in the byte and the streams move on by the
// bits taken.
void EndComponents(FourFrameReader& reader) {
  for (uint8_t& shift : reader.shift) {
    shift &= 0x1F;
  }
  IncrementPointers(&reader.stream[0], &reader.stream[1], &reader.stream[2], &reader.stream[3], &reader.bit[0], &reader.bit[1], &reader.bit[2], &reader.bit[3], reader.taken);
}

// The joint's rotation: frames 1 and 2 read, scaled by the x scale, w rebuilt for each, blended the short way round at t
// and normalised.
mlQuat DecodeFourFrameRotation(FourFrameReader& reader, uint32_t flags, const mlQuat& scale, const mlQuat& t) {
  BitstreamDecompressor* const dec = reader.dec;
  const uint8_t* const windows[4] = {nullptr, reader.stream[1], reader.stream[2], nullptr};
  reader.taken = 0;
  int32_t frame1[4] = {};
  int32_t frame2[4] = {};
  for (int lane = 0; lane < 3; ++lane) {
    if ((flags & kPresent[lane]) == 0) {
      continue;
    }
    const int32_t base = LoadBig16(dec->baseStream);
    int32_t value1 = base;
    int32_t value2 = base;
    if ((flags & kHeld[lane]) == 0) {
      uint32_t raw[4] = {};
      const uint32_t mask = ReadComponentBits(reader, windows, 1, 2, raw);
      value1 = AddSaturateWord(base, static_cast<int32_t>(raw[1] & mask));
      value2 = AddSaturateWord(base, static_cast<int32_t>(raw[2] & mask));
    }
    dec->baseStream += 2;
    frame1[lane] = value1;
    frame2[lane] = value2;
  }
  EndComponents(reader);
  const mlQuat rotation1 = vmx::Mul(scale, {static_cast<float>(frame1[0]), static_cast<float>(frame1[1]), static_cast<float>(frame1[2]), static_cast<float>(frame1[3])});
  const mlQuat rotation2 = vmx::Mul(scale, {static_cast<float>(frame2[0]), static_cast<float>(frame2[1]), static_cast<float>(frame2[2]), static_cast<float>(frame2[3])});
  const mlQuat blend = XMQuaternionLerpV(vmx::WithRebuiltW(rotation1), vmx::WithRebuiltW(rotation2), t);
  return vmx::Normalize(blend);
}

// A record after the rotation, read in all four frames with flags: its present lanes take the Catmull-Rom sum of their
// four frame values with the weights, times the scale; the others take the defaults.
mlQuat DecodeFourFrameRecord(FourFrameReader& reader, uint32_t flags, const mlQuat& scale, const float (&weights)[4], const mlQuat& defaults) {
  BitstreamDecompressor* const dec = reader.dec;
  const uint8_t* const windows[4] = {reader.stream[0], reader.stream[1], reader.stream[2], reader.stream[3]};
  reader.taken = 0;
  int32_t values[4][3] = {};
  bool present[3] = {};
  for (int lane = 0; lane < 3; ++lane) {
    if ((flags & kPresent[lane]) == 0) {
      continue;
    }
    present[lane] = true;
    const int32_t base = LoadBig16(dec->baseStream);
    for (auto& frame : values) {
      frame[lane] = base;
    }
    if ((flags & kHeld[lane]) == 0) {
      uint32_t raw[4] = {};
      const uint32_t mask = ReadComponentBits(reader, windows, 0, 3, raw);
      for (int frame = 0; frame < 4; ++frame) {
        values[frame][lane] = AddSaturateWord(base, static_cast<int32_t>(raw[frame] & mask));
      }
    }
    dec->baseStream += 2;
  }
  EndComponents(reader);
  mlQuat result = defaults;
  for (int lane = 0; lane < 3; ++lane) {
    if (!present[lane]) {
      continue;
    }
    float sum = weights[0] * static_cast<float>(values[0][lane]);
    sum = weights[1] * static_cast<float>(values[1][lane]) + sum;
    sum = weights[2] * static_cast<float>(values[2][lane]) + sum;
    sum = weights[3] * static_cast<float>(values[3][lane]) + sum;
    vmx::Lane(result, lane) = vmx::Lane(scale, lane) * sum;
  }
  return result;
}

// The extra channel's Catmull-Rom over its four frame values at t, worked as the generated code works it: the cubic's
// coefficients from the basis, then Horner's rule with fused multiply adds.
float CatmullRomScalar(float p0, float p1, float p2, float p3, float t) {
  const float halfP0 = p0 * kBasisHalf;
  const float p2Times = p2 * kBasisOneAndHalf;
  const float halfP3 = p3 * kBasisHalf;
  const float halfSpread = halfP3 - halfP0;
  const float quadratic2 = fpu::MulSub(p2, kBasisTwo, halfP3);
  const float cubic1 = fpu::MulSub(p1, kBasisOneAndHalf, p2Times);
  const float quadratic1 = fpu::NegMulSub(p1, kBasisTwoAndHalf, p0);
  const float linear = fpu::MulSub(p2, kBasisHalf, halfP0);
  const float cubic = cubic1 + halfSpread;
  const float quadratic = quadratic1 + quadratic2;
  float value = fpu::MulAdd(cubic, t, quadratic);
  value = fpu::MulAdd(value, t, linear);
  return fpu::MulAdd(value, t, p1);
}

// The extra float channel after a joint's records, by its flag byte: present, it takes the next base value (scaled to
// output +44 when held), else its bits from each of the four frame streams with plain shifts, Catmull-Rom blended at t,
// plus the base value, scaled; the streams then move on and the shifts with them.
void DecodeFourFrameExtra(FourFrameReader& reader, const BitstreamHeader* header, float* output, uint32_t& channelIndex) {
  BitstreamDecompressor* const dec = reader.dec;
  const uint32_t flags = dec->channelStream[channelIndex];
  ++channelIndex;
  if ((flags & kExtraPresent) == 0) {
    return;
  }
  const int16_t base = LoadBig16(dec->baseStream);
  dec->baseStream += 2;
  const float baseValue = static_cast<float>(static_cast<double>(static_cast<int64_t>(base)));
  if ((flags & kExtraHeld) != 0) {
    output[kExtraOutput] = header->shift[kExtraScale] * baseValue;
    return;
  }
  const uint8_t count = NextCount(reader);
  const uint32_t mask = ShiftLeftWord(1, count) - 1;
  float p[4];
  for (int frame = 0; frame < 4; ++frame) {
    p[frame] = WordToFloat(ReadField(reader.stream[frame], reader.bit[frame] & 0xFF, mask));
  }
  const float t = dec->interpPosition;
  const float scale = header->shift[kExtraScale];
  output[kExtraOutput] = (CatmullRomScalar(p[0], p[1], p[2], p[3], t) + baseValue) * scale;
  IncrementPointers(&reader.stream[0], &reader.stream[1], &reader.stream[2], &reader.stream[3], &reader.bit[0], &reader.bit[1], &reader.bit[2], &reader.bit[3], count);
  for (uint8_t& shift : reader.shift) {
    shift = AddSaturateUnsignedByte(shift, count) & 0x1F;
  }
}

}  // namespace

// IncrementPointers(stream0, stream1, stream2, stream3, bit0, bit1, bit2, bit3, bits): each of the four frame streams
// moves on by bits.
void IncrementPointers(const uint8_t** stream0, const uint8_t** stream1, const uint8_t** stream2, const uint8_t** stream3, uint32_t* bit0, uint32_t* bit1, uint32_t* bit2, uint32_t* bit3, uint32_t bits) {
  const uint8_t** const streams[4] = {stream0, stream1, stream2, stream3};
  uint32_t* const offsets[4] = {bit0, bit1, bit2, bit3};
  for (int i = 0; i < 4; ++i) {
    const uint32_t offset = *offsets[i] + bits;
    *offsets[i] = offset & 0x1F;
    *streams[i] += (offset >> 3) & 0x1FFFFFFCu;
  }
}
DETIP_NATIVE(sub_8292EA28, IncrementPointers);

// SetupStreams(header, frames, stream0..3, bit0..3, shift0..3): each frame's stream started at its frame in the header's
// data (frames[i] * frameSize + frameOffset + frameHeader on from the base stream), word aligned, its bit offset the
// byte address's low two bits in bits, and that offset splatted over the 16 bytes of its shift vector.
void SetupStreams(const BitstreamHeader* header, const uint32_t* frames, const uint8_t** stream0, const uint8_t** stream1, const uint8_t** stream2, const uint8_t** stream3, uint32_t* bit0, uint32_t* bit1, uint32_t* bit2, uint32_t* bit3, bitstreamVector_s* shift0, bitstreamVector_s* shift1, bitstreamVector_s* shift2, bitstreamVector_s* shift3) {
  const uint8_t** const streams[4] = {stream0, stream1, stream2, stream3};
  uint32_t* const bits[4] = {bit0, bit1, bit2, bit3};
  bitstreamVector_s* const shifts[4] = {shift0, shift1, shift2, shift3};
  for (int i = 0; i < 4; ++i) {
    *streams[i] = header->baseStream + (frames[i] * header->frameSize + header->frameOffset + header->frameHeader);
  }
  for (int i = 0; i < 4; ++i) {
    *bits[i] = BitOffsetOf(*streams[i]);
  }
  for (int i = 0; i < 4; ++i) {
    *streams[i] = WordOf(*streams[i]);
  }
  for (int i = 0; i < 4; ++i) {
    std::memset(shifts[i]->word, static_cast<int>(*bits[i] & 0xFF), sizeof(shifts[i]->word));
  }
}
DETIP_NATIVE(sub_8292EAC0, SetupStreams);

// SetupVMX(header, dec, x, y, z, qx, qy, constant0, constant1, constant2, constant5, constant3, constant4): the
// decoders' six constant vectors copied out (in the table's order 0, 1, 2, 5, 3, 4 to the six outputs), then the three
// scale vectors of the header (its shift floats 0, 3 and 6 on) and two of the decoder's default output (its floats 4 and
// 8 on).
void SetupVMX(const BitstreamHeader* header, const BitstreamDecompressor* dec, bitstreamVector_s* x, bitstreamVector_s* y, bitstreamVector_s* z, bitstreamVector_s* qx, bitstreamVector_s* qy, bitstreamVector_s* constant0, bitstreamVector_s* constant1, bitstreamVector_s* constant2, bitstreamVector_s* constant5, bitstreamVector_s* constant3, bitstreamVector_s* constant4) {
  *constant0 = kVmxConstants[0];
  *constant1 = kVmxConstants[1];
  *constant2 = kVmxConstants[2];
  *constant5 = kVmxConstants[5];
  *constant3 = kVmxConstants[3];
  *constant4 = kVmxConstants[4];
  CopyFloats(x, header->shift);
  CopyFloats(y, header->shift + 3);
  CopyFloats(z, header->shift + 6);
  CopyFloats(qx, dec->defaultOutput + 4);
  CopyFloats(qy, dec->defaultOutput + 8);
}
DETIP_NATIVE(sub_8292EC20, SetupVMX);

// XMQuaternionLerpV(q0, q1, t): the blend (1 - t) q0 + t' q1, with t' = -t when the quaternions point apart (their dot
// product at most 0), so the blend takes the short way round: 1 - t as -t + 1, the multiply and add apart.
ml::mlQuat XMQuaternionLerpV(const ml::mlQuat& q0, const ml::mlQuat& q1, const ml::mlQuat& t) {
  const float dot = vmx::Dot(q0, q1, vmx::kXYZW);
  const bool apart = 0.0f >= dot;
  mlQuat result;
  for (int lane = 0; lane < 4; ++lane) {
    const float amount = vmx::Lane(t, lane);
    const float negated = -amount;
    const float rest = negated + 1.0f;
    const float scaled = rest * vmx::Lane(q0, lane);
    const float toward = apart ? negated : amount;
    vmx::Lane(result, lane) = toward * vmx::Lane(q1, lane) + scaled;
  }
  return result;
}
DETIP_NATIVE(sub_8292ED10, XMQuaternionLerpV);

// XMVectorCatmullromGenerateCoefficients(weight0, weight1, weight2, weight3, t): the four Catmull-Rom weights at t, each
// in every lane of its vector: the dot products of the powers (1, t, t^2, t^3) with the columns built from the basis b,
// (0, b3, 1, b3), (1, 0, b0, b1), (0, -b3, -b2, -b1) and (0, 0, b3, -b3), summed in pairs from the 1 up, as the
// generated code's dpps sums them. t is t's x lane; the original works every lane the same.
void XMVectorCatmullromGenerateCoefficients(ml::mlQuat* weight0, ml::mlQuat* weight1, ml::mlQuat* weight2, ml::mlQuat* weight3, const ml::mlQuat& t) {
  const float value = t.x;
  const float square = value * value;
  const float cube = value * square;
  const float powers[4] = {1.0f, value, square, cube};
  const auto dot = [&powers](float c0, float c1, float c2, float c3) {
    return (powers[0] * c0 + powers[1] * c1) + (powers[2] * c2 + powers[3] * c3);
  };
  *weight0 = vmx::Splat(dot(0.0f, kBasis[3], 1.0f, kBasis[3]));
  *weight1 = vmx::Splat(dot(1.0f, 0.0f, kBasis[0], kBasis[1]));
  *weight2 = vmx::Splat(dot(0.0f, -kBasis[3], -kBasis[2], -kBasis[1]));
  *weight3 = vmx::Splat(dot(0.0f, 0.0f, kBasis[3], -kBasis[3]));
}
DETIP_NATIVE(sub_8292ED48, XMVectorCatmullromGenerateCoefficients);

// DecompressJointFrameLoVMX(header, params, input, outputBuffer, numFloats): one frame of the joints, 12 floats each,
// from the bitstream at input. Each joint has a flag byte per record in the channel stream: the rotation (its w rebuilt
// from x, y and z), then by its flags the record at +16, the one at +32 or both, and with ten components per channel a
// float channel after them. Each component read takes its bit count from the bit count stream and its base value from
// the base stream (both moved on in params as the original does), the bits from a 16 byte window of the input at the
// current bit. numFloats is not read.
void DecompressJointFrameLoVMX(const BitstreamHeader* header, BitstreamDecompressor* params, const uint8_t* input, float* outputBuffer, [[maybe_unused]] uint32_t numFloats) {
  const float* const scales = header->shift;
  const mlQuat scaleX = {scales[0], scales[1], scales[2], scales[3]};
  const mlQuat scaleY = {scales[3], scales[4], scales[5], scales[6]};
  const mlQuat scaleZ = {scales[6], scales[7], scales[8], scales[9]};
  JointReader reader{params, WordOf(input), BitOffsetOf(input), 0};
  reader.shift = static_cast<uint8_t>(reader.bitOffset);
  if (params->numChannels == 0) {
    return;
  }
  const uint8_t* channel = params->channelStream;
  const uint32_t components = header->inputstride;
  float* output = outputBuffer;
  for (uint32_t joint = 0; joint < params->numChannels; ++joint, output += kJointFloats) {
    const uint32_t flags = FlagWord(channel);
    ++channel;
    StoreQuat(output, vmx::WithRebuiltW(DecodeOneFrameRecord(reader, flags, scaleX, output)));
    const uint32_t following = flags & kFollowingRecords;
    if (following == kFollowingLast) {
      ++channel;
      StoreQuat(output + kJointLast, DecodeOneFrameRecord(reader, flags << 8, scaleZ, output + kJointLast));
    } else if (following == kFollowingMiddle) {
      ++channel;
      StoreQuat(output + kJointMiddle, DecodeOneFrameRecord(reader, flags << 8, scaleY, output + kJointMiddle));
    } else if (following == kFollowingBoth) {
      ++channel;
      StoreQuat(output + kJointMiddle, DecodeOneFrameRecord(reader, flags << 8, scaleY, output + kJointMiddle));
      ++channel;
      StoreQuat(output + kJointLast, DecodeOneFrameRecord(reader, flags << 16, scaleZ, output + kJointLast));
    }
    if (components == kComponentsWithExtra) {
      DecodeOneFrameExtra(reader, header, output, channel);
    }
  }
}
DETIP_NATIVE(sub_8292E1B8, DecompressJointFrameLoVMX);

// DecompressChannelsCatmullRomVMX(header, frames, outputBuffer, dec): every joint, 12 floats each, Catmull-Rom
// interpolated at the decoder's position t over four frames of the bitstream. Each joint's channel flags give its
// records as in DecompressJointFrameLoVMX. The rotation is read in frames 1 and 2, each w rebuilt, and blended between
// them the short way round, normalised; the records at +16 and +32 are read in all four frames and blended with the
// Catmull-Rom weights at t (their lanes not present take the decoder's defaults), and with ten components per channel
// the extra float channel after them the same way in scalar code. Bit counts are nibbles, one per component read, from
// the bit count stream; the four streams move on together.
void DecompressChannelsCatmullRomVMX(const BitstreamHeader* header, const uint32_t* frames, float* outputBuffer, BitstreamDecompressor* dec) {
  bitstreamVector_s scaleX;
  bitstreamVector_s scaleY;
  bitstreamVector_s scaleZ;
  bitstreamVector_s defaultMiddle;
  bitstreamVector_s defaultLast;
  bitstreamVector_s constants[6];
  SetupVMX(header, dec, &scaleX, &scaleY, &scaleZ, &defaultMiddle, &defaultLast, &constants[0], &constants[1], &constants[2], &constants[5], &constants[3], &constants[4]);
  FourFrameReader reader{};
  reader.dec = dec;
  bitstreamVector_s shifts[4];
  SetupStreams(header, frames, &reader.stream[0], &reader.stream[1], &reader.stream[2], &reader.stream[3], &reader.bit[0], &reader.bit[1], &reader.bit[2], &reader.bit[3], &shifts[0], &shifts[1], &shifts[2], &shifts[3]);
  for (int i = 0; i < 4; ++i) {
    reader.shift[i] = static_cast<uint8_t>(shifts[i].word[0]);
  }
  const mlQuat t = vmx::Splat(dec->interpPosition);
  mlQuat weightVectors[4];
  XMVectorCatmullromGenerateCoefficients(&weightVectors[0], &weightVectors[1], &weightVectors[2], &weightVectors[3], t);
  if (dec->numChannels == 0) {
    return;
  }
  const float weights[4] = {weightVectors[0].x, weightVectors[1].x, weightVectors[2].x, weightVectors[3].x};
  const mlQuat middleDefaults = VectorOf(defaultMiddle);
  const mlQuat lastDefaults = VectorOf(defaultLast);
  uint32_t channelIndex = 0;
  float* output = outputBuffer;
  for (uint32_t joint = 0; joint < dec->numChannels; ++joint, output += kJointFloats) {
    const uint32_t flags = FlagWord(dec->channelStream + channelIndex);
    ++channelIndex;
    const mlQuat rotation = DecodeFourFrameRotation(reader, flags, VectorOf(scaleX), t);
    mlQuat middle = middleDefaults;
    mlQuat last = lastDefaults;
    const uint32_t following = flags & kFollowingRecords;
    if (following == kFollowingLast) {
      ++channelIndex;
      last = DecodeFourFrameRecord(reader, flags << 8, VectorOf(scaleZ), weights, lastDefaults);
    } else if (following == kFollowingMiddle) {
      ++channelIndex;
      middle = DecodeFourFrameRecord(reader, flags << 8, VectorOf(scaleY), weights, middleDefaults);
    } else if (following == kFollowingBoth) {
      ++channelIndex;
      middle = DecodeFourFrameRecord(reader, flags << 8, VectorOf(scaleY), weights, middleDefaults);
      ++channelIndex;
      last = DecodeFourFrameRecord(reader, flags << 16, VectorOf(scaleZ), weights, lastDefaults);
    }
    StoreQuat(output, rotation);
    StoreQuat(output + kJointLast, last);
    StoreQuat(output + kJointMiddle, middle);
    if (header->inputstride == kComponentsWithExtra) {
      DecodeFourFrameExtra(reader, header, output, channelIndex);
    }
  }
}
DETIP_NATIVE(sub_8292EDD0, DecompressChannelsCatmullRomVMX);

}  // namespace detip::native::bitstream
