// debug algorithms, native only: the switch between the faster forms of some algorithms and the original ones, and the
// check comparing them (debug_algorithms.h).

#include "game/debug/debug_algorithms.h"

#include <array>
#include <atomic>
#include <cassert>
#include <cstdlib>
#include <string_view>

#include "platform/platform_log.h"

namespace detip::native::debug {

namespace {

// Differences of one kind logged in full; the rest are only counted.
constexpr uint64_t kDifferencesLogged = 8;
// When the comparisons of one kind are counted in the log: at each power of two from kFirstCount, then every
// kComparisonsPerCount.
constexpr uint64_t kFirstCount = 64;
constexpr uint64_t kComparisonsPerCount = 65536;

constexpr std::array<const char*, static_cast<size_t>(AlgorithmCheck::kCount)> kCheckNames = {"A* pick", "A* clear", "draw sort", "trigger pairs", "closest avatar"};

struct CheckCounts {
  std::atomic<uint64_t> comparisons{0};
  std::atomic<uint64_t> differences{0};
};

std::array<CheckCounts, static_cast<size_t>(AlgorithmCheck::kCount)>& Counts() {
  static std::array<CheckCounts, static_cast<size_t>(AlgorithmCheck::kCount)> counts;
  return counts;
}

AlgorithmMode ModeFromEnvironment() {
  const char* const value = std::getenv("DETIP_ALGORITHMS");
  const std::string_view text = value != nullptr ? value : "";
  if (text == "original") {
    return AlgorithmMode::kOriginal;
  }
  if (text == "check") {
    return AlgorithmMode::kCheck;
  }
#if defined(NDEBUG)
  return AlgorithmMode::kFast;
#else
  return AlgorithmMode::kCheck;
#endif
}

std::atomic<AlgorithmMode>& Mode() {
  static std::atomic<AlgorithmMode> mode{ModeFromEnvironment()};
  return mode;
}

}  // namespace

AlgorithmMode debugAlgorithmMode() {
  return Mode().load(std::memory_order_relaxed);
}

void debugAlgorithmModeSet(AlgorithmMode mode) {
  Mode().store(mode, std::memory_order_relaxed);
}

void debugAlgorithmCounted(AlgorithmCheck check, bool same, const std::string& detail) {
  CheckCounts& counts = Counts()[static_cast<size_t>(check)];
  const char* const name = kCheckNames[static_cast<size_t>(check)];
  const uint64_t comparisons = counts.comparisons.fetch_add(1, std::memory_order_relaxed) + 1;
  if (!same) {
    const uint64_t differences = counts.differences.fetch_add(1, std::memory_order_relaxed) + 1;
    if (differences <= kDifferencesLogged) {
      platform::LogError("algorithm check: {} differs from the original (comparison {}): {}", name, comparisons, detail);
    }
    assert(false && "a native algorithm gave another answer than the original");
  }
  const bool powerOfTwo = (comparisons & (comparisons - 1)) == 0;
  if ((powerOfTwo && comparisons >= kFirstCount) || comparisons % kComparisonsPerCount == 0) {
    platform::LogInfo("algorithm check: {}, {} comparisons, {} differences", name, comparisons, counts.differences.load(std::memory_order_relaxed));
  }
}

}  // namespace detip::native::debug
