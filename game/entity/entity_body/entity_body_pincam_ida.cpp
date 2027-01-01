// entity_body_pincam_ida, native: the pincam's virtual camera placed and turned as its avatar, and the line of sight
// worked out from there while it is checked. Retail 0x8238E2E0, never decompiled in stage 1
// game/entity/entity_body/entity_body_pincam.cpp, so converted straight from the IDB.

#include "game/entity/entity_body/entity_body_pincam_ida.h"

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/entity/entity_body/entity_body_pincam.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// entityBodyPincamInstUpdateCamPosRot(body): the virtual camera takes the avatar's position and rotation; while the
// line of sight is checked (lineOfSight +0x678) it is worked out from them.
void entityBodyPincamInstUpdateCamPosRot(entityBodyPincamInst_s* body) {
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarInst_s* actor = body->pinataBody.actorBody.actor;
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarRotGetPYR(actor, &rot);
  body->virtualCamera.pos = pos;
  body->virtualCamera.rot = rot;
  if (body->lineOfSight.unknown_678 != 0) {
    entityBodyPincam_meCalculateLineOfSightStuff(body, &pos, &rot);
  }
}
DETIP_NATIVE(sub_8238E2E0, entityBodyPincamInstUpdateCamPosRot);

// Whether a camera goal is still blending in (+0x654, read inline by the frontend controller).
uint32_t entityBodyPincamGetBlending(const entityBodyPincamInst_s* body) {
  return body->blending;
}

// The line of sight's first word (+0x678, written inline by the frontend controller, which turns the line of sight off
// for the title screen's camera: that camera has no cursor camera to look from).
void entityBodyPincamSetLineOfSightUnknown678(entityBodyPincamInst_s* body, uint32_t value) {
  body->lineOfSight.unknown_678 = value;
}

}  // namespace detip::native::entity
