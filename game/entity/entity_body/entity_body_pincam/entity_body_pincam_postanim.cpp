// entity_body_pincam_postanim, native: the pincam body's post anim steps: facing its look at target and placing the
// camera.

#include "game/entity/entity_body/entity_body_pincam/entity_body_pincam_postanim.h"

#include "core/native.h"
#include "game/actor/actor_body.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pincam_pending.h"
#include "game/entity/entity_pincam_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_b1.h"

namespace detip::native::pinataactor {

// _pinataactorBodyPostAnimUpdate(body): the actor body's post anim update, which the pinata and pincam bodies use as
// their own.
void _pinataactorBodyPostAnimUpdate(actor::actorBodyInst_s* body) {
  actor::_actorBodyPostAnimUpdate(body);
}
DETIP_NATIVE(sub_8238D7A0, _pinataactorBodyPostAnimUpdate);

}  // namespace detip::native::pinataactor

namespace detip::native::entity {

// _entityBodyPincamPostAnimBuild(body): a pincam with a look at target turns the avatar to face it (pitch negated, yaw
// turned by pi, the body's roll) and drops its body's wanted rotation; then the camera's position and rotation follow
// and the actor body's post anim build runs.
void _entityBodyPincamPostAnimBuild(actor::actorBodyInst_s* body) {
  entityBodyPincamInst_s* pincam = EntityPincamBodyOf(body);
  avatar::avatarInst_s* actor = body->actor;
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  if (body->_lookAt.isValid != 0) {
    const ml::mlVec target = body->_lookAt.position;
    float pitch = 0.0f;
    float yaw = 0.0f;
    ml::mlVecGetPitchYawTo(&position, &target, &pitch, &yaw);
    ml::mlRot_s rotation{-pitch, yaw + ml::kPi, pincam->roll};
    avatar::avatarRotSetPYR(actor, &rotation);
    actor::actorBodyInst_s* actorBody = pincam::BodyOf(actor);
    if (actorBody != nullptr) {
      actor::actorBodyRotationClearWantedRotation(actorBody);
    }
  }
  entityBodyPincamInstUpdateCamPosRot(pincam);
  actor::_actorBodyPostAnimBuild(body);
}
DETIP_NATIVE(sub_8238D7A8, _entityBodyPincamPostAnimBuild);

}  // namespace detip::native::entity
