#pragma once

// XACT's own number conversions, as the retail XEX's XACT runtime does them (docs/native_audio.md 4.3; read in IDA):
//
// * A volume byte b is the gain 10^(6/20) * (b/255)^2 (the table at 0x820C65F0, which this formula gives exactly for
//   238 of its 256 entries and within 1.4e-6 for the rest): 0 silent, 180 about -0.05 dB, 255 +6 dB.
// * The same curve in whole millibels (0x820BAB48): round(2000 * log10(gain)), 0 giving -9600. A volume variation
//   draws a byte, goes through this table, then back to a gain with 10^(mB / 2000) (sub_82702CF8, which caps the
//   millibels at +6400).
// * Pitch in cents becomes octaves (cents / 1200), each part clamped to two octaves (XACTPitchToXACTRendererPitch).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace detip::native::cue {

inline constexpr float kMaxVolumeGain = 1.99526231f;  // +6 dB
inline constexpr int32_t kSilentMillibels = -9600;
inline constexpr int32_t kMaxMillibels = 6400;
inline constexpr float kMaxPitchCents = 2400.0f;

inline float VolumeGain(uint8_t volume) {
  const float share = static_cast<float>(volume) / 255.0f;
  return kMaxVolumeGain * share * share;
}

inline int32_t VolumeMillibels(uint8_t volume) {
  static const std::array<int32_t, 256> kTable = [] {
    std::array<int32_t, 256> table{};
    table[0] = kSilentMillibels;
    for (int b = 1; b < 256; ++b) table[b] = static_cast<int32_t>(std::lround(2000.0 * std::log10(static_cast<double>(VolumeGain(static_cast<uint8_t>(b))))));
    return table;
  }();
  return kTable[volume];
}

inline float MillibelsGain(int32_t millibels) {
  return static_cast<float>(std::pow(10.0, static_cast<double>(std::min(millibels, kMaxMillibels)) / 2000.0));
}

inline int32_t GainMillibels(float gain) {
  if (gain <= 0.0f) return kSilentMillibels;
  return std::max(kSilentMillibels, static_cast<int32_t>(2000.0 * std::log10(static_cast<double>(gain))));
}

inline float ClampCents(float cents) { return std::clamp(cents, -kMaxPitchCents, kMaxPitchCents); }

inline float CentsRatio(float cents) { return static_cast<float>(std::exp2(static_cast<double>(cents) / 1200.0)); }

}  // namespace detip::native::cue
