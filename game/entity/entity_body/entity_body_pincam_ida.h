#pragma once

// entity body pincam (from the IDB), native (stage 2): entityBodyPincamInstUpdateCamPosRot (retail 0x8238E2E0, never
// decompiled in stage 1 game/entity/entity_body/entity_body_pincam.cpp, converted straight from the IDB).

#include "game/entity/entity_pincam_types.h"

namespace detip::native::entity {

void entityBodyPincamInstUpdateCamPosRot(entityBodyPincamInst_s* body);

// Whether a camera goal is still blending in (+0x654). Native only (read inline).
uint32_t entityBodyPincamGetBlending(const entityBodyPincamInst_s* body);

// The line of sight's first word (+0x678): nonzero while the line of sight is worked out. Native only (written inline).
void entityBodyPincamSetLineOfSightUnknown678(entityBodyPincamInst_s* body, uint32_t value);

}  // namespace detip::native::entity
