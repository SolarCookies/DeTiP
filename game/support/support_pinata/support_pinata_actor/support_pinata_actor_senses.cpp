// support_pinata_actor_senses, native: what a pinata can sense: whether a point is within its eyesight.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_actor;

// supportPinataActorSensesIsPointInEyesightRange(actor, point): nonzero unless the point is further from the actor than
// its eyesight range (a NaN distance counts as in range). Retail quirk: an actor without stats reads its range from
// guest address 1296; natively the accessor is handed the null stats.
uint32_t supportPinataActorSensesIsPointInEyesightRange(avatar::avatarInst_s* actor, const ml::mlVec* point) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const float distanceSqr = DistanceSq(pos, *point);
  const float range = stats::statsActorGetEyesightRange(AvatarStats(actor));
  return distanceSqr > range * range ? 0u : 1u;
}
DETIP_NATIVE(sub_82552570, supportPinataActorSensesIsPointInEyesightRange);

}  // namespace detip::native::support
