#pragma once

// desc, native: what the desc files share: the player a component executes for (inlined in every execute function).

#include "game/player/player.h"
#include "game/player/player_types.h"

namespace detip::native::desc {

// The player the game treats as this machine's own: the tutorial player while the tutorial or the just for fun mode
// runs and one exists, else the local player.
inline player::playerInst_s* DescPlayer() {
  const player::playerInstWorkspace_s* workspace = player::playerGetWorkspace();
  if ((workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0) && workspace->tutorialPlayer.get() != nullptr) {
    return workspace->tutorialPlayer.get();
  }
  return workspace->localPlayer.get();
}

// A word of a component, at its byte offset (components are packed bytes).
template <typename T>
inline T& At(uint8_t* desc, uint32_t offset) {
  return *reinterpret_cast<T*>(desc + offset);
}

template <typename T>
inline const T& At(const uint8_t* desc, uint32_t offset) {
  return *reinterpret_cast<const T*>(desc + offset);
}

}  // namespace detip::native::desc
