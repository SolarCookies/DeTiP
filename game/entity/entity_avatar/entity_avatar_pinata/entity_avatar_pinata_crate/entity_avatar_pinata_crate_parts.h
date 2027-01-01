#pragma once

// entity_avatar_pinata_crate_parts, native: the crate's model blown into parts as it breaks or opens. It reads the
// model's database types, which clash with game/avatar/avatar_pending.h, so the net sync files do not include it.

#include <cstdint>

#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scenegraph/scenegraph_types.h"

namespace detip::native::entity::crate {

// Whether the crate's model has parts to blow into (its scenegraph, the runtime's type 0 unit, with extended joints).
inline bool HasExplodeParts(const avatarInst_s* crate) {
  const db::dbModel_s* model = crate->_model.model;
  const scenegraph::dbScenegraph_s* parts = model != nullptr ? static_cast<const scenegraph::dbScenegraph_s*>(model->runtime->scenegraph) : nullptr;
  return parts != nullptr && parts->numExtendedJoints != 0;
}

// The crate's model blown into parts (when it has them), the usual burst at the crate's scale. The original fills the
// params on its stack; natively they are allocated, as the factory may keep them.
inline void BlowIntoParts(avatarInst_s* crate) {
  if (!HasExplodeParts(crate)) {
    return;
  }
  auto* params = static_cast<entityAvatarFxExplodePartsParams_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarFxExplodePartsParams_s))));
  entityAvatarFxExplodePartsParamsInit(params, crate);
  ExplodePartsSetBurst(params, crate->_model.scale.z);
  obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
  gl::glMemFree(params);
}

}  // namespace detip::native::entity::crate
