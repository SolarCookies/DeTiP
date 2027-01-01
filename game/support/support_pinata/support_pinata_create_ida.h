#pragma once

// support pinata create (from the IDB), native (stage 2): the general creators (retail 0x82575AB8 and 0x82575C30,
// hooked by the tools overlay and so never decompiled in stage 1 game/support/support_pinata/support_pinata_create.cpp,
// converted straight from the IDB).
//
// Their arguments by the guest's registers: the scene, position and rotation (r3 to r5), the game scale (f1), the tag
// (r7), the age (f2), the creator (r9) and, for the Ex form, the owner (r10); r6 and r8 are not read. The marked
// definitions take the creator as an avatar; the other modules' pending headers mostly declare it as a word (and the
// bag and the views add the unread r6 and r8), so word forms forward to them with no creator: every caller of those
// passes 0 there.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

}  // namespace detip::native::app

namespace detip::native::spawn {

avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float age, avatar::avatarInst_s* creator);
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, avatar::avatarInst_s* creator, uint32_t owner, float gameScale, float age);

// The word forms other modules declare (creator 0 in every caller).
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float age, uint32_t creator);
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t creator, uint32_t owner, float gameScale, float age);
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t unusedR6, int32_t tag, uint32_t unusedR8, uint32_t creator, uint32_t owner, float gameScale, float age);

}  // namespace detip::native::spawn
