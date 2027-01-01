// support_pinata_diggablesurface, native: the height of the ground at a point, the dug surface and the garden (or sub
// garden) under it together.

#include <cstdint>

#include "core/native.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// The scene id a scene no unit runs has.
constexpr int32_t kSubGardenDefault = 29;

// The ground height at pos without the dug surface: the garden's paving, or a sub garden's traps by the id of its scene
// unit.
float GroundHeight(garden::gardenMain_s* garden, const ml::mlVec* pos) {
  const app::appScene_s* const scene = garden::gardenMainGetScene(garden);
  if (supportSceneIsThisASubGardenScene(scene) == 0) {
    return garden::gardenPavingGetPavingFactorAtPos(garden, pos);
  }
  return traps::trapsManagerIsTrapHere(SceneIdOf(scene, kSubGardenDefault), pos);
}

// The dug height at pos plus the ground height under it.
float SurfaceHeight(garden::gardenMain_s* garden, const diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* pos) {
  const float dug = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, pos);
  const float ground = GroundHeight(garden, pos);
  return ground + dug;
}

}  // namespace

// supportPinataDiggableSurfaceGetSurfaceHeightAtWp(pos, garden): the ground's height at pos, dug surface included.
float supportPinataDiggableSurfaceGetSurfaceHeightAtWp(const ml::mlVec* pos, garden::gardenMain_s* garden) {
  return SurfaceHeight(garden, SceneDiggableSurface(garden::gardenMainGetScene(garden)), pos);
}
DETIP_NATIVE(sub_82576C18, supportPinataDiggableSurfaceGetSurfaceHeightAtWp);

// supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(avatar, garden): the ground's height at the avatar, in the
// given garden or else the pinata avatar's own; 0 without one.
float supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(avatar::avatarInst_s* avatar, garden::gardenMain_s* garden) {
  if (garden == nullptr) {
    garden = entity::avatar_support::PinataAvatarOf(avatar)->juice.garden;
  }
  if (garden == nullptr) {
    return 0.0f;
  }
  const diggablesurface::diggablesurfaceInst_s* const surface = SceneDiggableSurface(garden::gardenMainGetScene(garden));
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return SurfaceHeight(garden, surface, &pos);
}
DETIP_NATIVE(sub_82576CF8, supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp);

}  // namespace detip::native::support
