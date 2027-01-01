// blend, native: blending two skeletons' poses: the joint quaternions (slerped in VMX), the extra channels, the
// animated flags and the move data.

#include <bit>

#include "lib/skeleton/skeleton.h"

#include "lib/skeleton/skeleton_vmx.h"
#include "math/math_bits.h"
#include "core/native.h"

namespace detip::native::skeleton {

using namespace vmx;

namespace {

// The odd terms of the sine series the slerp weights use (0x820B35E0: 1, then these three).
constexpr float kSineSeries1 = std::bit_cast<float>(0xBE2A84B5u);  // -0.16652186
constexpr float kSineSeries2 = std::bit_cast<float>(0x3C0658EEu);  // 0.0081999134
constexpr float kSineSeries3 = std::bit_cast<float>(0xB92951DEu);  // -0.00016147594

// A joint's record in a pose buffer: its rotation quaternion, its translation and its scale, a vector each.
constexpr uint32_t kJointTranslation = 4;
constexpr uint32_t kJointScale = 8;

// The first float of the extra channels that come `skipped` floats after the joint records.
float* ExtraChannelData(const skeleton* skel, uint32_t skipped) {
  return skel->poseBuffer + (static_cast<uint32_t>(skel->numJoints) * kPoseRecordFloats + skipped);
}

bool BitTest(const uint8_t* bits, uint32_t index) {
  return math::mathBitTest(bits, index) != 0;
}

// The three rows of XMVectorACos's polynomial coefficients (0x820B35B0 on) and pi (0x820B35F0), and the one it takes |v|
// from, the float after 1 (0x82000AA0).
constexpr float kArcCosRows[3][4] = {
    {std::bit_cast<float>(0xBD6DD42Du), std::bit_cast<float>(0xBED65553u), std::bit_cast<float>(0x3E663246u), std::bit_cast<float>(0x400B1889u)},
    {std::bit_cast<float>(0x3F1DD7B6u), std::bit_cast<float>(0x408980BDu), std::bit_cast<float>(0xBF983F2Fu), std::bit_cast<float>(0xC0D1360Eu)},
    {std::bit_cast<float>(0xBFAF4418u), std::bit_cast<float>(0xC08F6AD9u), std::bit_cast<float>(0x3FB58485u), std::bit_cast<float>(0x40AF6AD8u)},
};
constexpr float kPi = std::bit_cast<float>(0x40490FDBu);
constexpr float kJustOverOne = std::bit_cast<float>(0x3F800001u);

// A row polynomial of XMVectorACos: the column's three coefficients, by the power of `a`.
Vec ArcCosPolynomial(const Vec& a, uint32_t column) {
  return MulAdd(MulAdd(Splat(kArcCosRows[0][column]), a, Splat(kArcCosRows[1][column])), a, Splat(kArcCosRows[2][column]));
}

// XMVectorACos (0x82711128) on every element: pi / 2 less the arc sine, whose polynomials in |v| are weighted by the
// refined reciprocal square root of 1 - |v|.
Vec ArcCos(const Vec& value) {
  const Vec zero = Splat(0.0f);
  const Vec half = Splat(0.5f);
  const Vec a = Select(Negate(value), value, CompareGE(value, zero));
  const Vec cube = Mul(Mul(value, value), a);
  const Vec remainder = Sub(value, Mul(a, value));
  const Vec oneMinus = Sub(Splat(kJustOverOne), a);
  const Vec estimate = ReciprocalSqrt(oneMinus);
  const Vec reciprocalRoot = MulAdd(estimate, Sub(half, Mul(Mul(oneMinus, half), Mul(estimate, estimate))), estimate);
  const Vec whole = MulAdd(ArcCosPolynomial(a, 2), cube, ArcCosPolynomial(a, 3));
  const Vec rooted = MulAdd(ArcCosPolynomial(a, 0), cube, ArcCosPolynomial(a, 1));
  return Sub(Mul(Splat(kPi), half), MulAdd(Mul(remainder, rooted), reciprocalRoot, Mul(value, whole)));
}

// What a joint blend works with: the blend value t in every element, -t, 1 - t and 1.
struct BlendWeights {
  Vec t;
  Vec negT;
  Vec oneMinusT;
  Vec one;
};

BlendWeights MakeBlendWeights(float blendValue) {
  BlendWeights w;
  w.t = Splat(blendValue);
  w.one = Splat(1.0f);
  w.negT = Negate(w.t);
  w.oneMinusT = Sub(w.one, w.t);
  return w;
}

// The rotation q1 slerped toward q2 by t: the shorter way round, their angle from XMVectorACos and the sines from a
// seventh order series times a refined reciprocal square root of 1 - cos^2; plain weights 1 - t and t once the cosine
// is within 2^-16 of 1.
Vec Slerp(const Vec& q1, const Vec& q2, const BlendWeights& w) {
  const Vec zero = Splat(0.0f);
  const Vec dot = Dot4(q1, q2);
  const Vec apart = CompareGE(zero, dot);
  const Vec cosine = Min(Select(dot, Negate(dot), apart), w.one);
  const Vec signedT = Select(w.t, w.negT, apart);
  const Vec angle = ArcCos(cosine);
  const Vec half = Splat(0.5f);
  const Vec nearOne = Sub(w.one, SplatBits(0x37800000u));  // 1 - 2^-16
  const Vec c1 = Splat(kSineSeries1);
  const Vec c2 = Splat(kSineSeries2);
  const Vec c3 = Splat(kSineSeries3);
  const Vec cos2 = Mul(cosine, cosine);
  const Vec x = Mul(w.oneMinusT, angle);
  const Vec y = Mul(signedT, angle);
  const Vec linear = CompareGE(nearOne, cosine);
  const Vec sin2 = Sub(w.one, cos2);
  const Vec x2 = Mul(x, x);
  const Vec y2 = Mul(y, y);
  const Vec r = ReciprocalSqrt(sin2);
  const Vec x3 = Mul(x2, x);
  const Vec halfSin2 = Mul(sin2, half);
  const Vec y3 = Mul(y2, y);
  const Vec r2 = Mul(r, r);
  const Vec x5 = Mul(x3, x2);
  Vec sinX = MulAdd(c1, x3, x);
  const Vec y5 = Mul(y3, y2);
  Vec sinY = MulAdd(c1, y3, y);
  const Vec step = Negate(Sub(Mul(halfSin2, r2), half));
  const Vec x7 = Mul(x5, x2);
  sinX = MulAdd(c2, x5, sinX);
  const Vec y7 = Mul(y5, y2);
  sinY = MulAdd(c2, y5, sinY);
  const Vec refined = MulAdd(r, step, r);
  sinX = MulAdd(c3, x7, sinX);
  sinY = MulAdd(c3, y7, sinY);
  const Vec w1 = Select(w.oneMinusT, Mul(sinX, refined), linear);
  const Vec w2 = Select(signedT, Mul(sinY, refined), linear);
  return MulAdd(w2, q2, Mul(w1, q1));
}

// One joint of `from` blended toward `to` by t into `out`: the rotations slerped, the translations and scales lerped.
// All loads come before the stores, so out may be either input.
void BlendJoint(const float* from, const float* to, float* out, const BlendWeights& w) {
  const Vec q1 = Load(from);
  const Vec q2 = Load(to);
  const Vec t1 = Load(from + kJointTranslation);
  const Vec s1 = Load(from + kJointScale);
  const Vec quat = Slerp(q1, q2, w);
  const Vec translation = MulAdd(w.t, Sub(Load(to + kJointTranslation), t1), t1);
  const Vec scale = MulAdd(w.t, Sub(Load(to + kJointScale), s1), s1);
  Store(out, quat);
  Store(out + kJointTranslation, translation);
  Store(out + kJointScale, scale);
}

// The quaternion product of q1 and q2 as the VMX code builds it: four dot products of q1, with some lanes negated, and
// q2's lanes permuted, merged back into one vector (punpckhdq of a and b is vmrghw of b and a).
Vec QuatMultiply(const Vec& q1, const Vec& q2) {
  const auto merge = [](const Vec& a, const Vec& b) { return MergeHigh(b, a); };
  const Vec negated = Negate(q1);
  const Vec q2Swapped = PermuteWords<0x4E>(q2);
  const Vec q2Paired = PermuteWords<0xB1>(q2);
  const Vec q2Reversed = PermuteWords<0x1B>(q2);
  const Vec a = Dot4(BlendLanes<11>(negated, q1), q2Reversed);
  const Vec b = Dot4(BlendLanes<1>(negated, q1), q2);
  const Vec c = Dot4(BlendLanes<13>(negated, q1), q2Swapped);
  const Vec d = Dot4(BlendLanes<7>(negated, q1), q2Paired);
  return merge(merge(b, c), merge(d, a));
}

// One joint of `base` with `added`'s concatenated onto it by t into `out`: the rotation slerped from base's toward
// base's times added's, the translation base's plus t times added's, the scale base's times 1 + t * (added's - 1).
void ConcatJoint(const float* base, const float* added, float* out, const BlendWeights& w) {
  const Vec q1 = Load(base);
  const Vec product = QuatMultiply(q1, Load(added));
  const Vec quat = Slerp(q1, product, w);
  const Vec translation = MulAdd(Load(added + kJointTranslation), w.t, Load(base + kJointTranslation));
  const Vec scale = Mul(MulAdd(Sub(Load(added + kJointScale), w.one), w.t, w.one), Load(base + kJointScale));
  Store(out, quat);
  Store(out + kJointTranslation, translation);
  Store(out + kJointScale, scale);
}

}  // namespace

// skeletonGetJointPtr(skel, index, out): *out is the bind pose joint index.
// Stage 1 not verified yet.
void skeletonGetJointPtr(const skeleton* skel, uint32_t index, const skeletonJoint** out) {
  *out = skel->jointBuffer + index;
}
DETIP_NATIVE(sub_829357D0, skeletonGetJointPtr);

// SetExtraChannelBlendData(skel1, skel2, output, channelData): fills in where the extra channels of
// channelData->type sit in the three skeletons and how many each has. An unknown type leaves no channels.
void SetExtraChannelBlendData(const skeleton* skel1, const skeleton* skel2, const skeleton* output, ExtraChannelBlendData* channelData) {
  const skeleton* skeletons[3] = {skel1, skel2, output};
  uint16_t (*count_of)(const skeleton*);
  switch (channelData->type) {
    case kChannelsBlendShape:
      for (uint32_t k = 0; k < 3; ++k) {
        channelData->data[k] = skeletons[k]->poseBuffer + static_cast<uint32_t>(skeletons[k]->numJoints) * kPoseRecordFloats;
      }
      count_of = skeletonGetNumBlendShapes;
      break;
    case kChannelsCustom:
      for (uint32_t k = 0; k < 3; ++k) {
        channelData->data[k] = ExtraChannelData(skeletons[k], skeletons[k]->numBlendShapes);
      }
      count_of = skeletonGetNumCustomChannels;
      break;
    case kChannelsTexanim:
      for (uint32_t k = 0; k < 3; ++k) {
        channelData->data[k] = ExtraChannelData(skeletons[k], static_cast<uint32_t>(skeletons[k]->numCustomChannels) + skeletons[k]->numBlendShapes);
      }
      count_of = skeletonGetNumTexanimDrivers;
      break;
    default:
      for (uint32_t k = 0; k < 3; ++k) {
        channelData->data[k] = nullptr;
      }
      for (uint32_t k = 0; k < 3; ++k) {
        channelData->count[k] = 0;
      }
      return;
  }
  for (uint32_t k = 0; k < 3; ++k) {
    channelData->count[k] = count_of(skeletons[k]);
  }
}
DETIP_NATIVE(sub_82935F30, SetExtraChannelBlendData);

// BlendAnimatedInfo(skel1, skel2, result): result's animated flags are skel1's or skel2's: the joint bits byte by
// byte, then each extra channel bit from the two skeletons' bits of the same channel, where they have it.
void BlendAnimatedInfo(const skeleton* skel1, const skeleton* skel2, const skeleton* result) {
  const uint16_t joints = skeletonGetNumJoints(skel1);
  const uint32_t joint_bytes = static_cast<uint32_t>(static_cast<int32_t>(static_cast<uint32_t>(joints) + 7) >> 3);
  uint8_t* bits1;
  uint8_t* bits2;
  uint8_t* bits_result;
  skeletonGetPoseAnimatedBuffer(skel1, &bits1);
  skeletonGetPoseAnimatedBuffer(skel2, &bits2);
  skeletonGetPoseAnimatedBuffer(result, &bits_result);
  for (uint32_t i = 0; i < joint_bytes; ++i) {
    bits_result[i] = static_cast<uint8_t>(bits2[i] | bits1[i]);
  }
  skeletonGetExtraAnimatedBuffer(skel1, &bits1);
  skeletonGetExtraAnimatedBuffer(skel2, &bits2);
  skeletonGetExtraAnimatedBuffer(result, &bits_result);
  uint32_t first1 = 0;
  uint32_t first2 = 0;
  uint32_t first_result = 0;
  for (uint32_t kind = 0; kind < kChannelKinds; ++kind) {
    ExtraChannelBlendData channels;
    channels.type = kind;
    SetExtraChannelBlendData(skel1, skel2, result, &channels);
    const uint32_t count1 = channels.count[0];
    const uint32_t count2 = channels.count[1];
    const uint32_t count_result = channels.count[2];
    for (uint32_t i = 0; i < count_result; ++i) {
      const uint32_t bit = first_result + i;
      math::mathBitClear(bits_result, bit);
      bool set;
      if (i < count1) {
        if (i < count2) {
          set = BitTest(bits1, first1 + i) || BitTest(bits2, first2 + i);
        } else {
          set = BitTest(bits1, first1 + i);
        }
      } else {
        set = i < count2 && BitTest(bits2, first2 + i);
      }
      if (set) {
        math::mathBitSet(bits_result, bit);
      }
    }
    first_result += count_result;
    first1 += count1;
    first2 += count2;
  }
}
DETIP_NATIVE(sub_82936100, BlendAnimatedInfo);

// BlendExtraChannels(skel1, skel2, blendValue1, blendValue2, result): each extra channel of result is skel1's times
// blendValue1 plus skel2's times blendValue2, a channel a skeleton lacks counting as zero.
void BlendExtraChannels(const skeleton* skel1, const skeleton* skel2, float blendValue1, float blendValue2, const skeleton* result) {
  for (uint32_t kind = 0; kind < kChannelKinds; ++kind) {
    ExtraChannelBlendData channels;
    channels.type = kind;
    SetExtraChannelBlendData(skel1, skel2, result, &channels);
    const uint32_t count_result = channels.count[2];
    const float* data1 = channels.data[0];
    const float* data2 = channels.data[1];
    float* out = channels.data[2];
    for (uint32_t i = 0; i < count_result; ++i) {
      const float first = i < channels.count[0] ? data1[i] * blendValue1 : 0.0f;
      const float second = i < channels.count[1] ? blendValue2 * data2[i] : 0.0f;
      out[i] = second + first;
    }
  }
}
DETIP_NATIVE(sub_82936290, BlendExtraChannels);

// OverlayExtraChannels(skel, overlay, blendValue, result): each extra channel of result is skel's times
// (1 - blendValue) plus overlay's times blendValue where both animate it; where only one does, that one's value; a
// channel neither animates (or neither has) is zero.
void OverlayExtraChannels(const skeleton* skel, const skeleton* overlay, float blendValue, const skeleton* result) {
  uint8_t* skel_bits;
  uint8_t* overlay_bits;
  skeletonGetExtraAnimatedBuffer(skel, &skel_bits);
  skeletonGetExtraAnimatedBuffer(overlay, &overlay_bits);
  uint32_t first_skel = 0;
  uint32_t first_overlay = 0;
  for (uint32_t kind = 0; kind < kChannelKinds; ++kind) {
    ExtraChannelBlendData channels;
    channels.type = kind;
    SetExtraChannelBlendData(skel, overlay, result, &channels);
    const uint32_t count_skel = channels.count[0];
    const uint32_t count_overlay = channels.count[1];
    const uint32_t count_result = channels.count[2];
    if (count_result != 0) {
      const float inverse = 1.0f - blendValue;
      const float* skel_data = channels.data[0];
      const float* overlay_data = channels.data[1];
      float* out = channels.data[2];
      for (uint32_t i = 0; i < count_result; ++i) {
        float skel_weight = inverse;
        float overlay_weight = blendValue;
        if (!(i < count_overlay && BitTest(overlay_bits, first_overlay + i))) {
          overlay_weight = 0.0f;
          skel_weight = 1.0f;
        }
        if (!(i < count_skel && BitTest(skel_bits, first_skel + i))) {
          skel_weight = 0.0f;
        }
        if (!(i < count_skel)) {
          skel_weight = 0.0f;
        }
        if (!(i < count_overlay)) {
          overlay_weight = 0.0f;
        }
        if (!(skel_weight == 0.0f)) {
          skel_weight *= skel_data[i];
        }
        if (!(overlay_weight == 0.0f)) {
          overlay_weight *= overlay_data[i];
        }
        out[i] = overlay_weight + skel_weight;
      }
    }
    first_skel += count_skel;
    first_overlay += count_overlay;
  }
}
DETIP_NATIVE(sub_82936378, OverlayExtraChannels);

// QuatBlendBuffers(skel1, skel2, blendValue, result): every joint of result is skel1's blended toward skel2's by
// blendValue (BlendJoint).
void QuatBlendBuffers(const skeleton* skel1, const skeleton* skel2, float blendValue, const skeleton* result) {
  const BlendWeights weights = MakeBlendWeights(blendValue);
  const uint32_t count = skeletonGetNumJoints(skel1);
  float* from;
  float* to;
  float* out;
  skeletonGetPoseBuffer(skel1, &from);
  skeletonGetPoseBuffer(skel2, &to);
  skeletonGetPoseBuffer(result, &out);
  for (uint32_t joint = 0; joint < count; ++joint, from += kPoseRecordFloats, to += kPoseRecordFloats, out += kPoseRecordFloats) {
    BlendJoint(from, to, out, weights);
  }
}
DETIP_NATIVE(sub_829357E8, QuatBlendBuffers);

// QuatConcatBuffers(skel1, skel2, blendValue, result): every joint of result is skel1's with skel2's concatenated onto
// it by blendValue (ConcatJoint).
void QuatConcatBuffers(const skeleton* skel1, const skeleton* skel2, float blendValue, const skeleton* result) {
  const BlendWeights weights = MakeBlendWeights(blendValue);
  const uint32_t count = skeletonGetNumJoints(skel1);
  float* base;
  float* added;
  float* out;
  skeletonGetPoseBuffer(skel1, &base);
  skeletonGetPoseBuffer(skel2, &added);
  skeletonGetPoseBuffer(result, &out);
  for (uint32_t joint = 0; joint < count; ++joint, base += kPoseRecordFloats, added += kPoseRecordFloats, out += kPoseRecordFloats) {
    ConcatJoint(base, added, out, weights);
  }
}
DETIP_NATIVE(sub_82935A18, QuatConcatBuffers);

// QuatOverlayAnimatedBuffers(skel, overlay, blendValue, result): every joint of result is skel's blended toward the
// overlay's by blendValue (BlendJoint) where the overlay animates the joint, else skel's copied. (The original leaves
// the last blend's squared reciprocal square root in v31, a register no native caller has.)
void QuatOverlayAnimatedBuffers(const skeleton* skel, const skeleton* overlay, float blendValue, const skeleton* result) {
  const uint32_t count = skeletonGetNumJoints(skel);
  uint8_t* animated;
  float* from;
  float* to;
  float* out;
  skeletonGetPoseAnimatedBuffer(overlay, &animated);
  skeletonGetPoseBuffer(skel, &from);
  skeletonGetPoseBuffer(overlay, &to);
  skeletonGetPoseBuffer(result, &out);
  const BlendWeights weights = MakeBlendWeights(blendValue);
  for (uint32_t joint = 0; joint < count; ++joint, from += kPoseRecordFloats, to += kPoseRecordFloats, out += kPoseRecordFloats) {
    if (BitTest(animated, joint)) {
      BlendJoint(from, to, out, weights);
    } else {
      const Vec quat = Load(from);
      const Vec translation = Load(from + kJointTranslation);
      const Vec scale = Load(from + kJointScale);
      Store(out, quat);
      Store(out + kJointTranslation, translation);
      Store(out + kJointScale, scale);
    }
  }
}
DETIP_NATIVE(sub_82935CA0, QuatOverlayAnimatedBuffers);

// skeletonBlend(first, firstMove, second, secondMove, blendValue, result, resultMove): result is first blended into
// second by blendValue: the joints (when first has any), the move data (when there is a resultMove), the extra
// channels and the animated flags.
void skeletonBlend(const skeleton* first, const skeletonMoveData* firstMove, const skeleton* second, const skeletonMoveData* secondMove, float blendValue, const skeleton* result, skeletonMoveData* resultMove) {
  const float inverse = 1.0f - blendValue;
  if (skeletonGetNumJoints(first) != 0) {
    QuatBlendBuffers(first, second, blendValue, result);
  }
  if (resultMove != nullptr) {
    skeletonBlendMoveData(firstMove, secondMove, blendValue, resultMove);
  }
  BlendExtraChannels(first, second, inverse, blendValue, result);
  BlendAnimatedInfo(first, second, result);
}
DETIP_NATIVE(sub_829364F0, skeletonBlend);

// skeletonBlendConcat(first, firstMove, second, secondMove, blendValue, result, resultMove): result is second
// concatenated onto first, scaled by blendValue: the joints (when first has any), the move data (when there is a
// resultMove), the extra channels (first's in full plus second's times blendValue) and the animated flags.
void skeletonBlendConcat(const skeleton* first, const skeletonMoveData* firstMove, const skeleton* second, const skeletonMoveData* secondMove, float blendValue, const skeleton* result, skeletonMoveData* resultMove) {
  if (skeletonGetNumJoints(first) != 0) {
    QuatConcatBuffers(first, second, blendValue, result);
  }
  if (resultMove != nullptr) {
    skeletonBlendConcatMoveData(firstMove, secondMove, blendValue, resultMove);
  }
  BlendExtraChannels(first, second, 1.0f, blendValue, result);
  BlendAnimatedInfo(first, second, result);
}
DETIP_NATIVE(sub_829365A0, skeletonBlendConcat);

// skeletonBlendOverlayAnimated(skel, overlay, result, blendValue): result is overlay laid over skel by blendValue
// wherever overlay animates: the joints (when skel has any), the extra channels and the animated flags.
void skeletonBlendOverlayAnimated(const skeleton* skel, const skeleton* overlay, const skeleton* result, float blendValue) {
  if (skeletonGetNumJoints(skel) != 0) {
    QuatOverlayAnimatedBuffers(skel, overlay, blendValue, result);
  }
  OverlayExtraChannels(skel, overlay, blendValue, result);
  BlendAnimatedInfo(skel, overlay, result);
}
DETIP_NATIVE(sub_82936640, skeletonBlendOverlayAnimated);

}  // namespace detip::native::skeleton
