#pragma once

// avatar, native: the db volume functions on the avatar's volume units. A model's volume record has two native names:
// db::dbModelVolume_s (game/db, the functions that walk and place them) and avatar::avatarVolumeUnit_s (the fields the
// avatar code reads, game/avatar/avatar_types.h). These call the db functions with an avatar volume unit, so callers
// outside db keep one type.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/db/db.h"

namespace detip::native::avatar {

// The volume after unit in the avatar's model with a surface in mask and the switch id (0xFFFFFFFF for any) whose joint
// has one of mask's surfaces in the model, null for none (db::avatarVolumeFindUnit, sub_821EEB00; the callers' extra
// argument after the id is a register the original never reads).
inline const avatarVolumeUnit_s* avatarVolumeFindNextUnit(const avatarInst_s* avatar, const avatarVolumeUnit_s* unit, uint32_t mask, uint32_t switchId) {
  return reinterpret_cast<const avatarVolumeUnit_s*>(db::avatarVolumeFindUnit(avatar, unit, mask, 0, switchId));
}

// A sphere volume placed in the world by the matrix and pose: its centre written, its radius returned
// (db::meSphereTransform, sub_82200210).
inline float avatarVolumeUnitSphereTransform(const avatarVolumeUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* centre) {
  return db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(unit), mtx, pose, centre);
}

}  // namespace detip::native::avatar
