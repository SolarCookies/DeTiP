#pragma once

// pinataobj, native: the pinata scene's objects (garden items an avatar carries, places and snaps), by the juice every
// pinata avatar keeps as its object data (stage 1 game/pinataobj/pinataobj_inst.cpp).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::pinataobj {

uint32_t pinataobjGetInteractionPossible(avatar::avatarInst_s* avatar);
void pinataobjSetInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible);
int32_t pinataobjPlaceHere(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
void pinataobjAffectAStar(avatar::avatarInst_s* avatar, uint32_t affect);
float pinataobjGetPickedUpYOffset(avatar::avatarInst_s* avatar);
garden::gardenMain_s* pinataobjGetGarden(avatar::avatarInst_s* avatar);
void pinataobjSnapToAxis(avatar::avatarInst_s* avatar, int32_t axis);
const char16_t* pinataobjGetLocName(int32_t tag);
void pinataobjPlaceHereFromCrate(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatajuice {

void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice
