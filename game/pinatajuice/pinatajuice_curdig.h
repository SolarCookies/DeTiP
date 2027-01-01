#pragma once

// pinatajuice_curdig, native: what the juice's net sync files share (stage 1 game/pinatajuice/pinatajuice_curdig.h)
// that does not pack network bits: the value bonuses and multipliers a create message carries, applied to the juice.
// The rest of the stage 1 header (the session sends, the game id copy, the packs, the label) serves the bit packing
// and has no native version.

#include <cstdint>

#include "game/pinatajuice/pinatajuice_support.h"

namespace detip::native::pinatajuice::curdig {

// The value bonuses of a create message set on the juice, then each value multiplier the juice does not have yet taken
// when this box owns the juice's avatar, the change announced and the relations synced.
inline void ExecuteExtraValues(pinatajuiceInst_s* juice, const int32_t* bonuses, uint32_t bonusCount, const float* multipliers, uint32_t multiplierCount) {
  for (uint32_t bonus = 0; bonus < bonusCount; ++bonus) {
    pinatajuiceSetValueBonus(juice, bonus, bonuses[bonus]);
  }
  for (uint32_t index = 0; index < multiplierCount; ++index) {
    const avatar::avatarInst_s* avatar = juice->avatar;
    const float value = multipliers[index];
    if (!IsLocal(avatar)) {
      continue;
    }
    float& multiplier = juice->extraValueBreakdown.multiply[index];
    if (multiplier == value) {
      continue;
    }
    multiplier = value;
    support::supportPinataMsg_Send_ValueChanged(juice->avatar);
    pinatajuice_meSyncDirtyRelations(juice);
  }
}

}  // namespace detip::native::pinatajuice::curdig
