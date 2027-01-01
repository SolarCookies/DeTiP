#pragma once

// replay fingerprint, native only: a checksum of the game state that matters, taken at the end of every frame of a
// recorded or replayed run, so a replay that goes its own way is caught at the frame it does (docs/native_replay.md,
// Fingerprints). Pointers never go in: objects are named by what stays the same from run to run and from one memory
// layout to another (their class, their tag, their game id and their place in their scene's list), so a replay with the
// memory laid out differently (--pointer-debug) gives the same fingerprints while it does the same things.
//
// Each system is hashed on its own, so a difference names the system; a system is added by adding a kind below and
// its part in replay_fingerprint.cpp (Compute and Dump).

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace detip::native::replay {

enum class FingerprintSystem : uint8_t {
  kGame,     // the frame clock, the tick count, the main thread's random seed, the scenes loaded and their timers
  kPinatas,  // every actor: its place, facing, strategy, body state and goal
  kPlayer,   // the garden's player: coins, points, level, time played, and the garden's own clock
  kObjects,  // every other avatar of the scenes: its place, facing and size
  kCount,
};
inline constexpr size_t kFingerprintSystems = static_cast<size_t>(FingerprintSystem::kCount);

std::string_view FingerprintSystemName(FingerprintSystem system);

struct Fingerprint {
  std::array<uint32_t, kFingerprintSystems> systems{};
  uint32_t objects = 0;  // the avatars it went over
  // The systems folded into 16 bits, the part a recording keeps for every frame.
  uint16_t Combined() const;
  bool operator==(const Fingerprint& other) const { return systems == other.systems; }
};

// The state now (the game's thread, between frames).
Fingerprint FingerprintTake();

// The same state as text, an object a line with its values, for finding which object of a system differs between two
// runs (two dumps compared line by line).
std::string FingerprintDump();

}  // namespace detip::native::replay
