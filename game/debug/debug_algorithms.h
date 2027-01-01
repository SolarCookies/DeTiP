#pragma once

// debug algorithms, native only: the switch between the native program's faster forms of some of the game's algorithms
// and the original forms they replace, and the check that runs both and compares them (docs/native_threading.md 13.4
// and 16.3). Each faster form gives the very answer the original gives (the same node expanded, the same list order, the
// same messages, the same avatar found); the check mode is how that is shown on real play.
//
// The forms: the A* open list as a binary heap and the node states cleared by what a search wrote
// (game/astar/astar_inst.cpp), the draw list sorted as an array (scene_obj_draw_shadow.cpp), the triggers' broad phase
// (scene_pinata_trigger.cpp), and the closest avatar search's matches tested nearest first (scene_pinata_search.cpp).
//
// The mode comes from the environment variable DETIP_ALGORITHMS when the program starts (`original` or `check`; the
// faster forms otherwise), so every copy of a replayed playthrough takes it, and debug builds check by default. A
// difference the check finds is logged with its details (the first few of each kind) and stops a debug build; the
// comparisons of each kind are counted in the log at every power of two from 64, then every 65,536.

#include <cstdint>
#include <string>

namespace detip::native::debug {

enum class AlgorithmMode : uint8_t {
  kFast,      // the native forms only (the default)
  kOriginal,  // the original forms only, for measuring against
  kCheck,     // both, the original's answer compared with the native one's, which is the one used
};

// The kinds of comparison the check makes, for its counts.
enum class AlgorithmCheck : uint8_t {
  kAStarPick,       // each node an A* search expands: the heap's against the open list scan's
  kAStarClear,      // each node state clear: every state the search's graph has, all zero after it
  kDrawSort,        // each camera list sort: the order and the distances against the insertion sort's
  kTriggerPairs,    // each trigger tick: every pair the broad phase left out, far apart and not touching
  kClosestAvatar,   // each closest avatar search tested nearest first: the avatar the full walk finds
  kCount,
};

AlgorithmMode debugAlgorithmMode();
void debugAlgorithmModeSet(AlgorithmMode mode);

inline bool debugAlgorithmsOriginal() {
  return debugAlgorithmMode() == AlgorithmMode::kOriginal;
}

inline bool debugAlgorithmsCheck() {
  return debugAlgorithmMode() == AlgorithmMode::kCheck;
}

// One comparison of the check made: counted, and when the answers differ (same is false) logged with `detail`.
void debugAlgorithmCounted(AlgorithmCheck check, bool same, const std::string& detail);

// The same, with the details made (detail(), a std::string) only when the answers differ.
template <typename Detail>
void debugAlgorithmChecked(AlgorithmCheck check, bool same, Detail&& detail) {
  debugAlgorithmCounted(check, same, same ? std::string() : detail());
}

}  // namespace detip::native::debug
