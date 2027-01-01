#pragma once

// ui_game_cando, native: the can do counters (stage 1 game/ui/ui_game/ui_game_cando.h), shared by the files of ui_game
// that take and release holds. A counter is named by its byte offset in a set, as the original adds it to the set's
// address; kCanDoTotal is the set's count of every hold.

#include <cstdint>

#include "game/support/support_core.h"
#include "game/ui/ui_game.h"

namespace detip::native::ui::cando {

// The counter at `offset` of a set.
inline int32_t& Counter(uiGameCanDoSet_s& set, uint32_t offset) {
  if (offset == kCanDoTotal) {
    return set.holdCount;
  }
  return set.counts[offset / sizeof(int32_t)];
}

// The counter at `offset` of a set, read.
inline int32_t Count(const uiGameCanDoSet_s& set, uint32_t offset) {
  if (offset == kCanDoTotal) {
    return set.holdCount;
  }
  return set.counts[offset / sizeof(int32_t)];
}

// The set in use, as the original indexes the sets by the word at +0x1F0 (whatever it holds).
inline uiGameCanDoSet_s& CurrentSet() {
  uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
  return sets->sets[sets->currentSet];
}

// One hold of a counter released in a set: the counter and the set's total drop by one, never below 0.
inline void ReleaseCanDoIn(uint32_t set, uint32_t offset) {
  uiGameCanDoSet_s& counters = uiGameCanDoGetSets()->sets[set];
  int32_t& count = Counter(counters, offset);
  if (count > 0) {
    count -= 1;
  }
  if (counters.holdCount > 0) {
    counters.holdCount -= 1;
  }
}

// One hold released in the current set, when that set is the first or the second.
inline void ReleaseCanDo(uint32_t offset) {
  const uint32_t set = static_cast<uint32_t>(uiGameCanDoGetSets()->currentSet);
  if (set != 0 && set != 1) {
    return;
  }
  ReleaseCanDoIn(set, offset);
}

// The set a scene's holds go to: the second for a sub garden scene, else the first. A sub garden's holds count only
// while the second set is current (false then).
inline bool SceneSet(const app::appScene_s* scene, uint32_t& set) {
  set = static_cast<uint32_t>(support::supportSceneIsThisASubGardenScene(scene));
  return set == 0 || uiGameCanDoGetSets()->currentSet == 1;
}

// One hold released for a scene, in its set.
inline void ReleaseCanDoForScene(const app::appScene_s* scene, uint32_t offset) {
  uint32_t set = 0;
  if (!SceneSet(scene, set)) {
    return;
  }
  ReleaseCanDoIn(set, offset);
}

// One hold taken for a scene: the counter and its set's total up by one.
inline void TakeCanDoForScene(const app::appScene_s* scene, uint32_t offset) {
  uint32_t set = 0;
  if (!SceneSet(scene, set)) {
    return;
  }
  uiGameCanDoSet_s& counters = uiGameCanDoGetSets()->sets[set];
  Counter(counters, offset) += 1;
  counters.holdCount += 1;
}

// A counter of the current set.
inline int32_t CanDo(uint32_t offset) {
  return Count(CurrentSet(), offset);
}

}  // namespace detip::native::ui::cando
