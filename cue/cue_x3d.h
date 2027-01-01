#pragma once

// X3DAudio, the part of the console's sound library fwaudio's 3D submix voices hand their emitters to
// (docs/native_audio.md 1.8): X3DAudioInitialize and X3DAudioCalculate as the retail XEX has them (0x826EFE40 and
// 0x826F1D80 with its helpers), read in IDA and kept operation for operation. An emitter heard by a listener gives a
// matrix from the emitter's channels to the speakers, the low pass and reverb levels, the doppler factor, the emitter's
// angle and the delay of each ear.
//
// The structs keep X3DAudio's layouts field for field, since fwaudio fills them in its frame: fwaudio's
// AudioX3DHandle_s (AudioSystem_c +0xD0) is X3DHandle and its AudioX3DListener_s is X3DListener.

#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::cue {

// X3DAUDIO_CONE (32): angles in radians, the levels inside the inner cone and outside the outer one.
struct X3DCone {
  float innerAngle;
  float outerAngle;    // +0x04
  float innerVolume;   // +0x08
  float outerVolume;   // +0x0C
  float innerLpf;      // +0x10
  float outerLpf;      // +0x14
  float innerReverb;   // +0x18
  float outerReverb;   // +0x1C
};

// X3DAUDIO_DISTANCE_CURVE_POINT (8): a normalised distance and the setting there.
struct X3DDistanceCurvePoint {
  float distance;
  float setting;  // +0x04
};

// X3DAUDIO_DISTANCE_CURVE (8): the points, in order of distance.
struct X3DDistanceCurve {
  Ptr<const X3DDistanceCurvePoint> points;
  uint32_t pointCount;  // +0x04
};

// X3DAUDIO_LISTENER (52): its frame (front and top, unit length and at right angles), where it is and how it moves, and
// its cone (null for none).
struct X3DListener {
  ml::mlVec front;
  ml::mlVec top;            // +0x0C
  ml::mlVec position;       // +0x18
  ml::mlVec velocity;       // +0x24
  Ptr<const X3DCone> cone;  // +0x30
};

// X3DAUDIO_EMITTER (100). A null curve is X3DAudio's default; fwaudio leaves the LFE, low pass and reverb curves null.
struct X3DEmitter {
  Ptr<const X3DCone> cone;
  ml::mlVec front;                         // +0x04
  ml::mlVec top;                           // +0x10
  ml::mlVec position;                      // +0x1C
  ml::mlVec velocity;                      // +0x28
  float innerRadius;                       // +0x34
  float innerRadiusAngle;                  // +0x38
  uint32_t channelCount;                   // +0x3C
  float channelRadius;                     // +0x40
  Ptr<const float> channelAzimuths;        // +0x44: radians, one a channel; 2 pi marks a channel for the LFE
  Ptr<const X3DDistanceCurve> volumeCurve;     // +0x48
  Ptr<const X3DDistanceCurve> lfeCurve;        // +0x4C
  Ptr<const X3DDistanceCurve> lpfDirectCurve;  // +0x50
  Ptr<const X3DDistanceCurve> lpfReverbCurve;  // +0x54
  Ptr<const X3DDistanceCurve> reverbCurve;     // +0x58
  float curveDistanceScaler;               // +0x5C
  float dopplerScaler;                     // +0x60
};

// X3DAUDIO_DSP_SETTINGS (48): the caller's matrix (sourceChannels times destinationChannels coefficients, source channel
// s to destination d at [d * sourceChannels + s]) and delay times (one an ear), and the results.
struct X3DDspSettings {
  Ptr<float> matrix;
  Ptr<float> delayTimes;              // +0x04
  uint32_t sourceChannels;            // +0x08
  uint32_t destinationChannels;       // +0x0C
  float lpfDirect;                    // +0x10
  float lpfReverb;                    // +0x14
  float reverbLevel;                  // +0x18
  float dopplerFactor;                // +0x1C
  float emitterToListenerAngle;       // +0x20
  float emitterToListenerDistance;    // +0x24
  float emitterVelocityComponent;     // +0x28
  float listenerVelocityComponent;    // +0x2C
};

// X3DAUDIO_HANDLE as X3DAudioInitialize fills it (20): the speaker mask, the speaker count, the LFE's place among the
// speakers (-1 without one), the speed of sound and the float just below it (the doppler's limit).
struct X3DHandle {
  uint32_t speakerChannelMask;
  uint32_t speakerCount;      // +0x04
  int32_t lfeIndex;           // +0x08
  float speedOfSound;         // +0x0C
  float speedOfSoundLimit;    // +0x10
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(X3DCone) == 32 && sizeof(X3DDistanceCurvePoint) == 8 && sizeof(X3DDistanceCurve) == 8 && sizeof(X3DListener) == 52 && sizeof(X3DEmitter) == 100 && sizeof(X3DDspSettings) == 48);
#endif
static_assert(sizeof(X3DHandle) == 20);

// What Calculate3D works out (X3DAUDIO_CALCULATE_*, read from the branches of 0x826F1D80). fwaudio asks for 61: the
// matrix, both low pass levels, the reverb level and the doppler factor.
inline constexpr uint32_t kCalculateMatrix = 0x01;
inline constexpr uint32_t kCalculateDelay = 0x02;
inline constexpr uint32_t kCalculateLpfDirect = 0x04;
inline constexpr uint32_t kCalculateLpfReverb = 0x08;
inline constexpr uint32_t kCalculateReverb = 0x10;
inline constexpr uint32_t kCalculateDoppler = 0x20;
inline constexpr uint32_t kCalculateEmitterAngle = 0x40;
inline constexpr uint32_t kCalculateZeroCenter = 0x10000;     // the centre speaker left out of the panning
inline constexpr uint32_t kCalculateRedirectToLfe = 0x20000;  // the LFE fed from the emitter's channels

// X3DAudioInitialize(speakerChannelMask, speedOfSound, instance): the handle Calculate3D works with, for the speaker
// layout of the mask (SPEAKER_5POINT1 is 0x3F) and a speed of sound in game units a second.
void Initialize3D(uint32_t speakerChannelMask, float speedOfSound, X3DHandle* instance);

// X3DAudioCalculate(instance, listener, emitter, flags, settings): the settings' results for what flags asks.
void Calculate3D(const X3DHandle* instance, const X3DListener* listener, const X3DEmitter* emitter, uint32_t flags, X3DDspSettings* settings);

}  // namespace detip::native::cue
