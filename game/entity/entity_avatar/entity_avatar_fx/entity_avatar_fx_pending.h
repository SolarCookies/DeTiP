#pragma once

// entity_avatar_fx, native: what the avatar effects (stage 1 game/entity/entity_avatar/entity_avatar_fx) call that has
// no native version yet. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native. Declarations other pending headers already have are repeated word for word (game/avatar/
// avatar_pending.h is not included: it declares support calls with other return types than the native
// game/support/support_avatar/support_avatar.h, which has the avatar clone and explode the effect calls).

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelReleaseTextureOverides(model) (sub_82226478): every texture override of a model released. (As in
// support_pinata_garden_pending.h.)
void glModelReleaseTextureOverides(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in
// avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt
