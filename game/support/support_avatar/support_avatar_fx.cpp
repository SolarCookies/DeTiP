// support_avatar_fx, native: avatar effects: an avatar blown into parts (from its own state, or from a point with a speed
// and a spread), and the cheap fade out effect.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_pending.h"

namespace detip::native::support {

namespace {

// Whether the avatar can explode: it has a model asset whose scene graph has extended joints to explode into (its
// +0x5C), and it is in a scene.
bool CanExplode(const avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return false;
  }
  const scenegraph::dbScenegraph_s* sg = db::dbModelGetScenegraph(model);
  if (sg == nullptr || sg->numExtendedJoints == 0) {
    return false;
  }
  return avatar->scene != nullptr;
}

// A new explode parts instance from its parameters, as the avatar it is.
avatar::avatarInst_s* NewExplodeParts(entity::entityAvatarFxExplodePartsParams_s* params) {
  return reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params->avatar.objParams));
}

}  // namespace

// supportAvatarFxExplode(avatar): the avatar's explode parts instance made from its own state; the instance, null when
// the avatar cannot explode.
avatar::avatarInst_s* supportAvatarFxExplode(avatar::avatarInst_s* avatar) {
  if (!CanExplode(avatar)) {
    return nullptr;
  }
  entity::entityAvatarFxExplodePartsParams_s params;
  entity::entityAvatarFxExplodePartsParamsInit(&params, avatar);
  return NewExplodeParts(&params);
}
DETIP_NATIVE(sub_82289488, supportAvatarFxExplode);

// supportAvatarFxExplodeFrom(avatar, speed, spread, unused, count, from, callout): as supportAvatarFxExplode, the parts
// thrown with a speed and a spread, at the avatar's model scale, in its scene, from a point when one is given; count and
// callout go to the parameters' count and callout id. The unused word is never read.
avatar::avatarInst_s* supportAvatarFxExplodeFrom(avatar::avatarInst_s* avatar, float speed, float spread, [[maybe_unused]] uint32_t a, uint32_t b, const ml::mlVec* from, uint32_t kind) {
  if (!CanExplode(avatar)) {
    return nullptr;
  }
  entity::entityAvatarFxExplodePartsParams_s params;
  entity::entityAvatarFxExplodePartsParamsInit(&params, avatar);
  app::appScene_s* scene = avatar->scene;
  params.count = b;
  params.speed = speed;
  params.calloutId = static_cast<int32_t>(kind);
  params.spread = spread;
  params.avatar.modelScale = avatar->_model.scale.z;
  params.avatar.objParams.scene = scene;
  if (from != nullptr) {
    params.avatar.position = *from;
  }
  return NewExplodeParts(&params);
}
DETIP_NATIVE(sub_82289500, supportAvatarFxExplodeFrom);

// supportAvatarFxInsertCheapFadeOut(avatar, time, flags): a new effectFadeOut on the avatar in its scene, fading over
// time; the effect, null when it could not be allocated.
fx::effectBase* supportAvatarFxInsertCheapFadeOut(avatar::avatarInst_s* avatar, float time, uint32_t flags) {
  auto* effect = static_cast<fx::effectFadeOut*>(Allocate(sizeof(fx::effectFadeOut)));
  if (effect == nullptr) {
    return nullptr;
  }
  fx::effectBase__effectBase(&effect->base, avatar->scene, 0);
  effect->duration = time;
  effect->avatar = avatar;
  effect->timeLeft = time;
  effect->removeAfter = flags;
  effect->base.vtable = fx::effectFadeOutGetFuncs();
  return &effect->base;
}
DETIP_NATIVE(sub_822895D8, supportAvatarFxInsertCheapFadeOut);

}  // namespace detip::native::support
