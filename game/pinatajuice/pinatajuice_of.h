#pragma once

// pinatajuice_of, native: the juice of an avatar.

#include "game/avatar/avatar_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::pinatajuice {

// The juice an avatar points at (_teamData, guest +120), null for none. An actor's is the pinata actor's own part.
inline pinatajuiceInst_s* JuiceOf(const avatar::avatarInst_s* avatar) {
  return static_cast<pinatajuiceInst_s*>(avatar->_teamData.get());
}

}  // namespace detip::native::pinatajuice
