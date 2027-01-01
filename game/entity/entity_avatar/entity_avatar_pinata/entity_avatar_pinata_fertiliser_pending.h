#pragma once

// entity_avatar_pinata_fertiliser, native: what the fertiliser calls that has no native version yet, or whose native
// header cannot sit beside the entity avatar pending headers. Declared only, with the guest symbol each stands for.
// The pinata avatar's functions, the model calls, objIdIsLocal and the live session come from entity_avatar_pending.h
// (game/avatar/avatar_pending.h); support_pinata_msg.h is not included, since its senders clash with
// avatar_pending.h's supportPinataMsg_Send_SetAnimDuration, so the two support functions it defines natively are
// repeated here word for word.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

struct gardenMain_s;  // the garden a pinata avatar lives in (its juice's garden)

}  // namespace detip::native::garden

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

// cursorInstGetPos(cursor): the cursor's position (+3924). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// The cursor's speed scale (+4000; stage 1 cursor_inst.cpp kCursorSpeedScale), which a fertiliser being poured sets
// to its strength and gives back afterwards. Read and written inline.
float* cursorInstGetSpeedScale(cursorInst_s* cursor);

// cursorNetSyncSendToolAction(cursor, action, target, pos, data, a, b) (sub_822E2F28): a tool action sent to the host
// (live message 299) while the cursor is in the active scene: the target's game id or the position, the action, then
// what the action carries.
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatar::avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b);

}  // namespace detip::native::cursor

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8, native in support_pinata_msg.h).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

// supportPinataFertiliseArea(garden, pos, unused, a, b, cursor, radius) (sub_825775A8, declared in support_pinata_msg.h):
// the fertilise message (398) sent to everything a pole of the radius at pos meets, on the host or a local game. Its c
// is the cursor that pours (stage 1 support_pinata_fertiliser.cpp stores it at +36 of the message), declared there as
// a word.
void supportPinataFertiliseArea(garden::gardenMain_s* garden, const ml::mlVec* pos, uint32_t unused, uint32_t a, uint32_t b, cursor::cursorInst_s* cursor, float radius);

}  // namespace detip::native::support
