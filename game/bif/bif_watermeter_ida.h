#pragma once

// bif watermeter (from the IDB), native (stage 2): bifWatermeterSetLevel (retail 0x822BEB40, never decompiled in stage 1
// game/bif/bif_watermeter.cpp, converted straight from the IDB), and the calls it makes that are declared elsewhere.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"

namespace detip::native::bif {

void bifWatermeterSetLevel(bifWatermeter_s* watermeter, float level);

}  // namespace detip::native::bif

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said;
// returns the alert's handle. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game
