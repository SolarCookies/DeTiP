#include "cue/cue_x3d.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>

#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cue {

namespace {

// X3DAudio's constants, as the XEX loads them.
constexpr float kEpsilon = 1.1920929e-7f;            // FLT_EPSILON
constexpr float kInnerRadiusFloor = 3.5762787e-7f;   // three epsilons: the least half inner radius
constexpr float kThreeQuarterPi = 2.3561945f;
constexpr float kEighthPi = 0.39269909f;

// The speaker masks X3DAudio pans over.
constexpr uint32_t kMaskMono = 0x4;
constexpr uint32_t kMaskStereo = 0x3;
constexpr uint32_t kMaskTwoPointOne = 0xB;
constexpr uint32_t kMaskQuad = 0x33;
constexpr uint32_t kMaskFourPointOne = 0x3B;
constexpr uint32_t kMaskFivePointOne = 0x3F;
constexpr uint32_t kMaskSurround = 0x107;
constexpr uint32_t kMaskSevenPointOne = 0xFF;
constexpr uint32_t kMaskFivePointOneSurround = 0x60F;
constexpr uint32_t kMaskSevenPointOneSurround = 0x63F;
constexpr uint32_t kSpeakerFrontCentre = 0x4;
constexpr uint32_t kCentreSpeaker = 2;

// The speakers' azimuths of each layout (radians, clockwise from the front), without the LFE, with and without the
// centre (the zero centre flag). The order is the speakers' order in the mask with the LFE and, when left out, the
// centre skipped; Pan puts the indices back.
constexpr float kStereoAngles[] = {-ml::kHalfPi, ml::kHalfPi};
constexpr float kQuadAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, -kThreeQuarterPi, kThreeQuarterPi};
constexpr float kFivePointOneAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, 0.0f, -kThreeQuarterPi, kThreeQuarterPi};
constexpr float kSurroundAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, 0.0f, ml::kPi};
constexpr float kSurroundNoCentreAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, ml::kPi};
constexpr float kSevenPointOneAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, 0.0f, -kThreeQuarterPi, kThreeQuarterPi, -kEighthPi, kEighthPi};
constexpr float kSevenPointOneNoCentreAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, -kThreeQuarterPi, kThreeQuarterPi, -kEighthPi, kEighthPi};
constexpr float kSideAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, 0.0f, -ml::kHalfPi, ml::kHalfPi};
constexpr float kSideNoCentreAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, -ml::kHalfPi, ml::kHalfPi};
constexpr float kSevenPointOneSideAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, 0.0f, -kThreeQuarterPi, kThreeQuarterPi, -ml::kHalfPi, ml::kHalfPi};
constexpr float kSevenPointOneSideNoCentreAngles[] = {-ml::kQuarterPi, ml::kQuarterPi, -kThreeQuarterPi, kThreeQuarterPi, -ml::kHalfPi, ml::kHalfPi};

float& At(const X3DDspSettings* settings, uint32_t destination, uint32_t source) { return settings->matrix[destination * settings->sourceChannels + source]; }

// A distance curve's setting at a distance (0x826EFEB8): the distance over the scaler, between the first point past it
// and the one before, linearly; the last point's setting past the end.
float CurveAt(const X3DDistanceCurve& curve, float scaler, float distance) {
  const X3DDistanceCurvePoint* points = curve.points;
  const uint32_t count = curve.pointCount;
  const float x = distance / scaler;
  uint32_t i = 1;
  while (i < count && !(points[i].distance > x)) ++i;
  if (i >= count) return points[count - 1].setting;
  const X3DDistanceCurvePoint& a = points[i - 1];
  const X3DDistanceCurvePoint& b = points[i];
  return (b.setting - a.setting) / (b.distance - a.distance) * (distance / scaler - a.distance) + a.setting;
}

// The setting of a curve, or of X3DAudio's default when the emitter gives none.
float CurveOr(const X3DDistanceCurve* curve, const X3DDistanceCurvePoint (&fallback)[2], float scaler, float distance) {
  if (curve != nullptr) return CurveAt(*curve, scaler, distance);
  const X3DDistanceCurve made{fallback, 2};
  return CurveAt(made, scaler, distance);
}

// The volume of a volume or LFE curve, or the default's: 1 up to a distance of 1, the inverse of the distance past it
// (the distance as it is, not scaled).
float VolumeOr(const X3DDistanceCurve* curve, float scaler, float distance) {
  if (curve != nullptr) return CurveAt(*curve, scaler, distance);
  return distance > 1.0f ? 1.0f / distance : 1.0f;
}

// The levels by distance (0x826F0010): the low pass and reverb levels from their curves, and the attenuation put in the
// matrix's first row, one entry a source channel (the channels marked for the LFE in the LFE's row instead), every
// other entry of the channel cleared, for the cones to scale and the panning to spread.
void Attenuate(const X3DHandle* handle, const X3DEmitter* emitter, uint32_t flags, X3DDspSettings* settings) {
  static constexpr X3DDistanceCurvePoint kLpfDirect[2] = {{0.0f, 1.0f}, {1.0f, 0.75f}};
  static constexpr X3DDistanceCurvePoint kLpfReverb[2] = {{0.0f, 0.75f}, {1.0f, 0.75f}};
  static constexpr X3DDistanceCurvePoint kReverb[2] = {{0.0f, 1.0f}, {1.0f, 0.0f}};
  const float scaler = emitter->curveDistanceScaler;
  const float distance = settings->emitterToListenerDistance;
  if (flags & kCalculateLpfDirect) settings->lpfDirect = CurveOr(emitter->lpfDirectCurve, kLpfDirect, scaler, distance);
  if (flags & kCalculateLpfReverb) settings->lpfReverb = CurveOr(emitter->lpfReverbCurve, kLpfReverb, scaler, distance);
  if (flags & kCalculateReverb) settings->reverbLevel = CurveOr(emitter->reverbCurve, kReverb, scaler, distance);
  if (!(flags & kCalculateMatrix)) return;

  const float volume = VolumeOr(emitter->volumeCurve, scaler, distance);
  const uint32_t channels = emitter->channelCount;
  if (channels == 1) {
    settings->matrix[0] = volume;
    for (uint32_t d = 1; d < settings->destinationChannels; ++d) At(settings, d, 0) = 0.0f;
    if (flags & kCalculateRedirectToLfe) settings->matrix[handle->lfeIndex] = VolumeOr(emitter->lfeCurve, scaler, distance);
    return;
  }

  // Each channel's column cleared and its attenuation in the first row, up to the first channel marked for the LFE
  // when the layout has one.
  uint32_t channel = 0;
  for (; channel < channels; ++channel) {
    for (uint32_t d = 0; d < settings->destinationChannels; ++d) At(settings, d, channel) = 0.0f;
    if (emitter->channelAzimuths[channel] == ml::kTwoPi) {
      if (handle->lfeIndex != -1) break;
    } else {
      settings->matrix[channel] = volume;
    }
  }
  if (channel >= channels) {
    // No channel feeds the LFE: with the redirect, every source channel feeds it a share.
    if (flags & kCalculateRedirectToLfe) {
      const float lfe = VolumeOr(emitter->lfeCurve, scaler, distance);
      const uint32_t sources = settings->sourceChannels;
      for (uint32_t s = 0; s < sources; ++s) At(settings, static_cast<uint32_t>(handle->lfeIndex), s) = lfe / static_cast<float>(sources);
    }
    return;
  }
  // The channels from the first LFE channel on: an LFE channel feeds the LFE, any other its attenuation.
  const float lfe = VolumeOr(emitter->lfeCurve, scaler, distance);
  At(settings, static_cast<uint32_t>(handle->lfeIndex), channel) = lfe;
  for (uint32_t next = channel + 1; next < channels; ++next) {
    for (uint32_t d = 0; d < settings->destinationChannels; ++d) At(settings, d, next) = 0.0f;
    if (emitter->channelAzimuths[next] == ml::kTwoPi) {
      At(settings, static_cast<uint32_t>(handle->lfeIndex), next) = lfe;
    } else {
      settings->matrix[next] = volume;
    }
  }
}

// Where `cosine` (the cosine of the angle off the cone's axis) falls in a cone: its inner values, its outer values, or
// between them by the cosines of the half angles (0x826F05B0 and 0x826F09B0 share this). A cone with no outer angle is
// all outer; one with an inner angle of 2 pi, or a listener on the emitter, all inner.
struct ConeLevels {
  float volume;
  float lpf;
  float reverb;
};

ConeLevels ConeAt(const X3DCone& cone, float distance, float cosine) {
  if (cone.outerAngle == 0.0f) return {cone.outerVolume, cone.outerLpf, cone.outerReverb};
  if (cone.innerAngle == ml::kTwoPi || distance <= kEpsilon) return {cone.innerVolume, cone.innerLpf, cone.innerReverb};
  const float inner = std::cos(cone.innerAngle * 0.5f);
  if (!(cosine < inner)) return {cone.innerVolume, cone.innerLpf, cone.innerReverb};
  const float outer = std::cos(cone.outerAngle * 0.5f);
  if (!(cosine > outer)) return {cone.outerVolume, cone.outerLpf, cone.outerReverb};
  const float t = (cosine - inner) / (outer - inner);
  return {(cone.outerVolume - cone.innerVolume) * t + cone.innerVolume, (cone.outerLpf - cone.innerLpf) * t + cone.innerLpf, (cone.outerReverb - cone.innerReverb) * t + cone.innerReverb};
}

// The emitter's cone (0x826F05B0, a mono emitter only): by the angle between its front and the listener, the volume
// scales the channel's attenuation (and its LFE entry), the low pass levels and the reverb level are scaled.
void ApplyEmitterCone(const X3DHandle* handle, const X3DListener* listener, const X3DEmitter* emitter, uint32_t flags, X3DDspSettings* settings) {
  const float distance = settings->emitterToListenerDistance;
  const float cosine = distance > kEpsilon ? Dot(emitter->front, listener->position - emitter->position) / distance : 0.0f;
  const ConeLevels levels = ConeAt(*emitter->cone, distance, cosine);
  if (flags & kCalculateMatrix) {
    settings->matrix[0] = settings->matrix[0] * levels.volume;
    if (handle->lfeIndex != -1) settings->matrix[handle->lfeIndex] = settings->matrix[handle->lfeIndex] * levels.volume;
  }
  if (flags & kCalculateLpfDirect) settings->lpfDirect = levels.lpf * settings->lpfDirect;
  if (flags & kCalculateLpfReverb) settings->lpfReverb = settings->lpfReverb * levels.lpf;
  if (flags & kCalculateReverb) settings->reverbLevel = settings->reverbLevel * levels.reverb;
}

// The listener's cone (0x826F09B0): by the angle between the listener's front and the emitter, the volume scales every
// channel's attenuation and the LFE entries, the low pass levels are lowered by the cone's (not below 0) and the reverb
// level is scaled.
void ApplyListenerCone(const X3DHandle* handle, const X3DListener* listener, const X3DEmitter* emitter, uint32_t flags, X3DDspSettings* settings) {
  const float distance = settings->emitterToListenerDistance;
  const float cosine = distance > kEpsilon ? Dot(listener->front, emitter->position - listener->position) / distance : 0.0f;
  const ConeLevels levels = ConeAt(*listener->cone, distance, cosine);
  if (flags & kCalculateMatrix) {
    const uint32_t channels = emitter->channelCount;
    for (uint32_t channel = 0; channel < channels; ++channel) settings->matrix[channel] = settings->matrix[channel] * levels.volume;
    if (handle->lfeIndex != -1) {
      if (channels == 1) {
        settings->matrix[handle->lfeIndex] = settings->matrix[handle->lfeIndex] * levels.volume;
      } else {
        for (uint32_t channel = 0; channel < channels; ++channel) {
          if (emitter->channelAzimuths[channel] == ml::kTwoPi) At(settings, static_cast<uint32_t>(handle->lfeIndex), channel) *= levels.volume;
        }
      }
    }
  }
  if (flags & kCalculateLpfDirect) {
    const float lpf = settings->lpfDirect - levels.lpf;
    settings->lpfDirect = std::max(lpf, 0.0f);
  }
  if (flags & kCalculateLpfReverb) {
    const float lpf = settings->lpfReverb - levels.lpf;
    settings->lpfReverb = std::max(lpf, 0.0f);
  }
  if (flags & kCalculateReverb) settings->reverbLevel = settings->reverbLevel * levels.reverb;
}

// The layout's speaker azimuths (0x826F0F90's tables): none for a layout X3DAudio does not pan over.
std::span<const float> SpeakerAngles(uint32_t mask, bool zeroCentre) {
  switch (mask) {
    case kMaskStereo:
    case kMaskTwoPointOne:
      return kStereoAngles;
    case kMaskQuad:
    case kMaskFourPointOne:
      return kQuadAngles;
    case kMaskFivePointOne:
      return zeroCentre ? std::span<const float>(kQuadAngles) : std::span<const float>(kFivePointOneAngles);
    case kMaskSurround:
      return zeroCentre ? std::span<const float>(kSurroundNoCentreAngles) : std::span<const float>(kSurroundAngles);
    case kMaskSevenPointOne:
      return zeroCentre ? std::span<const float>(kSevenPointOneNoCentreAngles) : std::span<const float>(kSevenPointOneAngles);
    case kMaskFivePointOneSurround:
      return zeroCentre ? std::span<const float>(kSideNoCentreAngles) : std::span<const float>(kSideAngles);
    case kMaskSevenPointOneSurround:
      return zeroCentre ? std::span<const float>(kSevenPointOneSideNoCentreAngles) : std::span<const float>(kSevenPointOneSideAngles);
    default:
      return {};
  }
}

// An angle brought into -pi to pi (once each way, as X3DAudio does).
float Wrap(float angle) {
  if (angle > ml::kPi) return angle - ml::kTwoPi;
  if (angle < -ml::kPi) return angle + ml::kTwoPi;
  return angle;
}

// A gain panned to an azimuth (0x826F0F90): between the speaker at or just clockwise of it and the one just
// anticlockwise, by the tangent of the share of the angle between them, added to the source channel's entries. A mono
// layout takes the whole gain on its one speaker.
void Pan(const X3DHandle* handle, float gain, float azimuth, uint32_t flags, X3DDspSettings* settings, uint32_t source) {
  const uint32_t mask = handle->speakerChannelMask;
  if (mask == kMaskMono) {
    settings->matrix[source] = settings->matrix[source] + gain;
    return;
  }
  const bool zeroCentre = (flags & kCalculateZeroCenter) != 0;
  const std::span<const float> angles = SpeakerAngles(mask, zeroCentre);
  int32_t at = -1;      // the speaker at or past the azimuth, and how far back it is (0 or less)
  float atGap = -4.0f;
  int32_t before = -1;  // the speaker before it, and how far (more than 0)
  float beforeGap = 4.0f;
  for (uint32_t speaker = 0; speaker < angles.size(); ++speaker) {
    const float gap = Wrap(azimuth - angles[speaker]);
    if (gap > 0.0f || gap <= atGap) {
      if (gap >= 0.0f && gap < beforeGap) {
        before = static_cast<int32_t>(speaker);
        beforeGap = gap;
      }
    } else {
      at = static_cast<int32_t>(speaker);
      atGap = gap;
    }
  }
  if (atGap < 0.0f) atGap = -atGap;
  if (beforeGap < 0.0f) beforeGap = -beforeGap;
  if (at == -1 || before == -1) {
    before = 0;
    at = 0;
  }
  // The tables skip the centre (zero centre) and the LFE; their indices become the layout's.
  if (zeroCentre) {
    if (at > 1) ++at;
    if (before > 1) ++before;
  }
  if (handle->lfeIndex != -1) {
    const int32_t past = (mask & kSpeakerFrontCentre) ? 2 : 1;
    if (at > past) ++at;
    if (before > past) ++before;
  }
  if (!(atGap >= kEpsilon)) {
    At(settings, static_cast<uint32_t>(at), source) = At(settings, static_cast<uint32_t>(at), source) + gain;
  } else if (!(beforeGap >= kEpsilon)) {
    At(settings, static_cast<uint32_t>(before), source) = gain + At(settings, static_cast<uint32_t>(before), source);
  } else {
    const float t = std::tan(atGap * ml::kHalfPi / (beforeGap + atGap));
    At(settings, static_cast<uint32_t>(at), source) = At(settings, static_cast<uint32_t>(at), source) + gain / (t + 1.0f);
    At(settings, static_cast<uint32_t>(before), source) = t * (gain / (t + 1.0f)) + At(settings, static_cast<uint32_t>(before), source);
  }
}

// The speakers a gain spread evenly over shares it with: all but the LFE and, with the zero centre flag, the centre.
float SpreadSpeakers(const X3DHandle* handle, uint32_t flags, const X3DDspSettings* settings) {
  uint32_t count = settings->destinationChannels;
  if (handle->lfeIndex != -1) --count;
  if (flags & kCalculateZeroCenter) --count;
  return static_cast<float>(count);
}

bool Spreads(const X3DHandle* handle, uint32_t flags, uint32_t speaker) {
  return static_cast<int32_t>(speaker) != handle->lfeIndex && (speaker != kCentreSpeaker || !(flags & kCalculateZeroCenter));
}

// The matrix (0x826F1680): each channel's attenuation (the first row, left by Attenuate and the cones) panned by where
// the channel is from the listener. A multichannel emitter's channels sit on a circle of its channel radius about its
// top axis, at their azimuths from its front. Inside the inner radius (widened by the inner radius angle with height)
// part of the gain goes to the opposite side; within half the inner radius the pan fades into an even spread; at the
// listener's own place the gain is spread evenly. Channels marked for the LFE are left as Attenuate put them.
void Matrix(const X3DHandle* handle, const X3DListener* listener, const X3DEmitter* emitter, uint32_t flags, X3DDspSettings* settings) {
  const ml::mlVec front = listener->front;
  const ml::mlVec& top = listener->top;
  // The listener's right (top across front) and its up made square to the front.
  const ml::mlVec right = Cross(top, front);
  const ml::mlVec up = Cross(front, right);
  ml::mlVec radius{0.0f, 0.0f, 0.0f};
  uint32_t channels = emitter->channelCount;
  if (channels > 1) radius = emitter->front * emitter->channelRadius;
  const ml::mlVec& axis = emitter->top;
  for (uint32_t channel = 0; channel < channels; channel = channel + 1, channels = emitter->channelCount) {
    const bool lfe = channels > 1 && emitter->channelAzimuths[channel] == ml::kTwoPi;
    if (lfe) continue;
    ml::mlVec position = emitter->position;
    if (channels > 1) {
      // The radius turned by the channel's azimuth about the emitter's top (Rodrigues' rotation).
      const float c = std::cos(emitter->channelAzimuths[channel]);
      const float s = std::sin(emitter->channelAzimuths[channel]);
      const float k = 1.0f - c;
      position.x = ((axis.y * s + axis.x * axis.z * k) * radius.z + ((axis.x * axis.x * k + c) * radius.x + (axis.y * axis.x * k - axis.z * s) * radius.y)) + emitter->position.x;
      position.y = ((axis.z * s + axis.y * axis.x * k) * radius.x + ((axis.y * axis.y * k + c) * radius.y + (axis.y * axis.z * k - axis.x * s) * radius.z)) + emitter->position.y;
      position.z = ((axis.x * axis.z * k - axis.y * s) * radius.x + ((axis.z * axis.z * k + c) * radius.z + (axis.x * s + axis.y * axis.z * k) * radius.y)) + emitter->position.z;
    }
    const ml::mlVec d = position - listener->position;
    const float gain = settings->matrix[channel];
    settings->matrix[channel] = 0.0f;
    const float side = Dot(d, right);
    const float ahead = Dot(front, d);
    const float height = Dot(up, d);
    const float flat = std::sqrt(ahead * ahead + side * side);
    if (!(flat > kEpsilon)) {
      const float share = gain / SpreadSpeakers(handle, flags, settings);
      for (uint32_t speaker = 0; speaker < settings->destinationChannels; ++speaker) {
        if (Spreads(handle, flags, speaker)) At(settings, speaker, channel) = share;
      }
      continue;
    }
    const float azimuth = std::atan2(side, ahead);
    const float inner = std::sin(emitter->innerRadiusAngle) * height + emitter->innerRadius;
    if (flat < inner) {
      const float t = std::tan((inner - flat) * ml::kHalfPi / (inner * 2.0f));
      const float near = gain / (t + 1.0f);
      Pan(handle, near, azimuth, flags, settings, channel);
      Pan(handle, near * t, azimuth + ml::kPi, flags, settings, channel);
    } else {
      Pan(handle, gain, azimuth, flags, settings, channel);
    }
    float half = emitter->innerRadius * 0.5f;
    if (half < kInnerRadiusFloor) half = kInnerRadiusFloor;
    if (flat <= half) {
      const float spread = SpreadSpeakers(handle, flags, settings);
      const float mix = (flat - kEpsilon) / half;
      for (uint32_t speaker = 0; speaker < settings->destinationChannels; ++speaker) {
        if (!Spreads(handle, flags, speaker)) continue;
        float& entry = At(settings, speaker, channel);
        entry = entry * mix;
        entry = (1.0f - mix) * (gain / spread) + entry;
      }
    }
  }
}

// The delay of each ear (0x826F1C10): the sine of the emitter's azimuth on the side it is on, 0 on the other.
void Delay(const X3DListener* listener, const X3DEmitter* emitter, X3DDspSettings* settings) {
  const ml::mlVec& front = listener->front;
  const ml::mlVec& top = listener->top;
  const ml::mlVec right = Cross(top, front);
  const ml::mlVec d = emitter->position - listener->position;
  const float ahead = Dot(front, d);
  const float side = Dot(d, right);
  if (side > kEpsilon || ahead > kEpsilon || side < -kEpsilon || ahead < -kEpsilon) {
    const float azimuth = std::atan2(side, ahead);
    if (side <= 0.0f) {
      settings->delayTimes[0] = 0.0f;
      settings->delayTimes[1] = std::sin(-azimuth);
    } else {
      settings->delayTimes[0] = std::sin(azimuth);
      settings->delayTimes[1] = 0.0f;
    }
  } else {
    settings->delayTimes[0] = 0.0f;
    settings->delayTimes[1] = 0.0f;
  }
}

// The doppler factor (0x826F0E68): the listener's and the emitter's speeds along the line between them, each scaled by
// the emitter's doppler scaler and held within the speed of sound, give (c - listener) / (c - emitter). 1 with the
// listener on the emitter.
void Doppler(const X3DHandle* handle, const X3DListener* listener, const X3DEmitter* emitter, X3DDspSettings* settings) {
  float emitterSpeed = 0.0f;
  float listenerSpeed = 0.0f;
  float factor = 1.0f;
  if (settings->emitterToListenerDistance > kEpsilon) {
    const float limit = handle->speedOfSoundLimit;
    const float scaler = emitter->dopplerScaler;
    const ml::mlVec line = listener->position - emitter->position;
    const float inverse = 1.0f / settings->emitterToListenerDistance;
    listenerSpeed = Dot(listener->velocity, line) * inverse;
    emitterSpeed = Dot(emitter->velocity, line) * inverse;
    float scaledListener = scaler * listenerSpeed;
    float scaledEmitter = scaler * emitterSpeed;
    if (scaledListener > limit) scaledListener = limit;
    else if (scaledListener < -limit) scaledListener = -limit;
    if (scaledEmitter > limit) scaledEmitter = limit;
    else if (scaledEmitter < -limit) scaledEmitter = -limit;
    factor = (handle->speedOfSound - scaledListener) / (handle->speedOfSound - scaledEmitter);
  }
  settings->dopplerFactor = factor;
  settings->listenerVelocityComponent = listenerSpeed;
  settings->emitterVelocityComponent = emitterSpeed;
}

}  // namespace

// X3DAudioInitialize (0x826EFE40): the mask, its speaker count, the LFE's place (the count of front left, front right
// and front centre speakers before it, -1 without an LFE), the speed of sound and the float just below it.
void Initialize3D(uint32_t speakerChannelMask, float speedOfSound, X3DHandle* instance) {
  instance->speakerChannelMask = speakerChannelMask;
  instance->lfeIndex = -1;
  if (speakerChannelMask & 0x8) instance->lfeIndex = static_cast<int32_t>(((speakerChannelMask >> 2) & 1) + ((speakerChannelMask >> 1) & 1) + (speakerChannelMask & 1));
  instance->speakerCount = static_cast<uint32_t>(std::popcount(speakerChannelMask));
  if (speakerChannelMask == 0) instance->speakerCount = 1;  // the guest's count loop runs once before it tests the mask
  instance->speedOfSound = speedOfSound;
  instance->speedOfSoundLimit = std::bit_cast<float>(std::bit_cast<uint32_t>(speedOfSound) - 1u);
}

// X3DAudioCalculate (0x826F1D80): the distance always; the emitter's angle; the levels by distance, the cones and the
// matrix; the ears' delays; the doppler factor.
void Calculate3D(const X3DHandle* instance, const X3DListener* listener, const X3DEmitter* emitter, uint32_t flags, X3DDspSettings* settings) {
  const ml::mlVec line = listener->position - emitter->position;
  const float distance = Length(line);
  settings->emitterToListenerDistance = distance;
  if (flags & kCalculateEmitterAngle) {
    const float cosine = distance > kEpsilon ? Dot(emitter->front, line) / distance : 0.0f;
    settings->emitterToListenerAngle = std::acos(cosine);
  }
  if (flags & (kCalculateMatrix | kCalculateLpfDirect | kCalculateLpfReverb | kCalculateReverb)) {
    Attenuate(instance, emitter, flags, settings);
    if (emitter->channelCount == 1 && emitter->cone != nullptr) ApplyEmitterCone(instance, listener, emitter, flags, settings);
    if (listener->cone != nullptr) ApplyListenerCone(instance, listener, emitter, flags, settings);
    if (flags & kCalculateMatrix) Matrix(instance, listener, emitter, flags, settings);
  }
  if (flags & kCalculateDelay) Delay(listener, emitter, settings);
  if (flags & kCalculateDoppler) Doppler(instance, listener, emitter, settings);
}

}  // namespace detip::native::cue
