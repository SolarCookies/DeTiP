#pragma once

// pinataobj, native: what the pinata objects read that has no native version or no named field yet.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

// The juice's object calls the native juice leaves as unknown bytes: the place here call (+0x1A8: avatar, position,
// rotation; whether it may be placed) and the A star call (+0x1B8: avatar, on). Null when unset. Read inline. (The
// plants set them through pinatajuiceInstSetPlaceHere and pinatajuiceInstSetAdjustOccupancy.)
using pinataobjPlaceHereFunc = int32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
using pinataobjAffectAStarFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t on);
pinataobjPlaceHereFunc pinatajuiceInstGetPlaceHere(const pinatajuiceInst_s* juice);
pinataobjAffectAStarFunc pinatajuiceInstGetAffectAStar(const pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataavatar {

// pinataavatarInstRunInsertionStuff(avatar) (sub_82512870): what a pinata avatar does on entering its scene.
void pinataavatarInstRunInsertionStuff(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::support {

// supportPinataActorGetStandSpaceForFreeSpace(actor): the room the actor needs to stand. (As support_pinata_actor.h
// declares it; that header cannot be included beside the live headers yet.)
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);

}  // namespace detip::native::support
