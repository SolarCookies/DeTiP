#pragma once

// avatar, native: what the callout files share: the callout records (db::dbCallout_s, game/db/db_types.h, which the
// callout loader fills) and the op code run time's position.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"

namespace detip::native::avatar::callout {

// The position a callout plays at: the run time's when it has one. False when the run time has none.
inline bool RunTimeWp(const dbOpCodeRunTime_s* runTime, mlVec* pos) {
  if (runTime == nullptr || (runTime->flags & kRunTimeHasWp) == 0) {
    return false;
  }
  *pos = runTime->wp;
  return true;
}

}  // namespace detip::native::avatar::callout
