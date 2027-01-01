#pragma once

// fwaudio_overdrive_limits, native: the overdrive effect's twelve parameter limits (AudioOverdriveFilter.h). Every
// fwaudio object file that includes that header has its own copy of the twelve floats, each set at start up by a
// dynamic initializer of its own as pow(10, dB / 20) folded to pow(10, exponent). Natively each file keeps its block
// and its twelve marked initializers, which run this.

#include <bit>
#include <cmath>
#include <cstdint>

namespace detip::native::fwaudio {

// The order of the twelve limits in each file's block.
enum OverdriveLimit : uint32_t {
  kInputGainMin,
  kInputGainMax,
  kInputGainDefault,
  kOutputGainMin,
  kOutputGainMax,
  kOutputGainDefault,
  kLowerThresholdMin,
  kLowerThresholdMax,
  kLowerThresholdDefault,
  kUpperThresholdMin,
  kUpperThresholdMax,
  kUpperThresholdDefault,
  kOverdriveLimitCount,
};

// The exponents, doubles of the XEX: -4.8 (-96 dB, 0x82094178), 0.3 (+6 dB, 0x82094180), -1.0 (-20 dB, 0x820070C0),
// -4.795 as a float widened (about -95.9 dB, 0x82094188), -1.2 (-24 dB, 0x82094190) and 0 (0 dB, 0x82161220).
inline constexpr double kMinus96Db = std::bit_cast<double>(0xC013333333333334ull);
inline constexpr double kPlus6Db = std::bit_cast<double>(0x3FD3333333333334ull);
inline constexpr double kMinus20Db = std::bit_cast<double>(0xBFF0000000000000ull);
inline constexpr double kMinus95Db = std::bit_cast<double>(0xC0132E1480000000ull);
inline constexpr double kMinus24Db = std::bit_cast<double>(0xBFF3333333333334ull);
inline constexpr double kZeroDb = 0.0;
inline constexpr double kOverdriveExponents[kOverdriveLimitCount] = {kMinus96Db, kPlus6Db, kMinus20Db, kMinus96Db, kPlus6Db, kPlus6Db, kMinus95Db, kZeroDb, kMinus24Db, kMinus96Db, kZeroDb, kZeroDb};

struct fwOverdriveLimits_s {
  float limits[kOverdriveLimitCount];
};

// The overdrive filter's own block (audiooverdrivefilter.cpp's, 0x82C11528), the one block anything reads.
const fwOverdriveLimits_s& AudioOverdriveFilterLimits();

// One dynamic initializer: limit `which` of the block set to pow(10.0, exponent) rounded to a float.
inline void InitOverdriveLimit(fwOverdriveLimits_s& block, OverdriveLimit which) {
  block.limits[which] = static_cast<float>(std::pow(10.0, kOverdriveExponents[which]));
}

}  // namespace detip::native::fwaudio
