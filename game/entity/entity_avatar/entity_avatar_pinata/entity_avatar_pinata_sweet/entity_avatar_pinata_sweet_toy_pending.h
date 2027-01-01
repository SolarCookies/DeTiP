#pragma once

// entity_avatar_pinata_sweet_toy, native: what the toy's functions call that has no native version yet and the trap's
// pending header (entity_avatar_pinata_trap/entity_avatar_pinata_trap_pending.h, which the toy's main file includes)
// does not declare. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native. Declarations other pending headers already have are repeated word for word.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720): the cursor carrying the avatar, null for none. (As in
// entity_scenecontrol_misc_pending.h.)
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

// gardenPavingGetPavingFactorAtPos(garden, pos) (sub_824E3BF0): the paving's height factor at a position. (As in
// diggablesurface_pending.h.)
float gardenPavingGetPavingFactorAtPos(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelSetDoubleBufferedPoseDirty(model) (sub_82226C98). (As in entity_avatar_pinata_bifplant_pending.h.)
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model);

// glStringCompareWithExtendedWildcards(string, pattern) (sub_822272B0): 0 when the string matches the pattern. (As in
// requirements_pending.h.)
int32_t glStringCompareWithExtendedWildcards(const char* string, const char* pattern);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598) and strstr(haystack, needle) (sub_82ADEBD8): the guest CRT's
// own. (As in avatar_pending.h and bif_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
const char* strstr(const char* haystack, const char* needle);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataObjIsDecoy(object) (sub_8258D258), copied from the native support_pinata_msg.h for the net sync file,
// which cannot include that header beside entity_avatar_pending.h.
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);

}  // namespace detip::native::support
