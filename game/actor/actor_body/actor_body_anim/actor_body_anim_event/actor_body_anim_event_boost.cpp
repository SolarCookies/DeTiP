// actor_body_anim_event_boost, native: the anim event that boosts a body along a yaw.

#include "game/actor/actor_body/actor_body_support.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

constexpr int32_t kDefaultBoost = 40;

}  // namespace

// meApplyVelocityBoostToYaw(body, boost, yaw): the actor's velocity plus boost (40 when it is 0) along yaw.
void meApplyVelocityBoostToYaw(actorBodyInst_s* body, int32_t boost, float yaw) {
  if (static_cast<float>(boost) == 0.0f) {
    boost = kDefaultBoost;
  }
  ml::mlVec delta{0.0f, 0.0f, 0.0f};
  const avatar::avatarInst_s* avatar = body->actor;
  const float dist = static_cast<float>(boost);
  const ml::mlVec* current = avatar::avatarInstGetVelocity(avatar);
  ml::mlVecMeAddYawDist(&delta, yaw, dist);
  const ml::mlVec velocity = *current + delta;
  avatar::avatarVelocitySet(body->actor, &velocity);
}
DETIP_NATIVE(sub_821A0380, meApplyVelocityBoostToYaw);

}  // namespace detip::native::actor
