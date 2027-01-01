#pragma once

#include "game/support/support_pinata_msg.h"

// net_sync bif, native: what the bif net syncs call that has no native version yet. Declared only, with the guest
// symbol each stands for. Signatures repeat the ones other pending headers already have, word for word.

#include <cstdint>

namespace detip::native::model {

struct modelInst_s;  // a model instance

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelSetDoubleBufferedPoseDirty(model) (sub_82226C98): the model's pose rebuilt on its next draw. (As in
// entity_avatar_pinata_bifplant_pending.h.)
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::garden {

// CheckSpace() (the guest's): nonzero when the garden has no space for a new bif part's avatar.
int32_t CheckSpace();

}  // namespace detip::native::garden

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::bif {

struct bifPartInst_s;

}  // namespace detip::native::bif

namespace detip::native::entity {

// The bif part managers ("bifPart") a flora keeps before it has a trunk: a plant's (+0xF9C, entityAvatarPinataBifPlantInst_s
// .collaboration) and a tree's (+0xF90, entityAvatarPinataBifTreeInst_s.collaboration). Read inline.
bif::bifPartInst_s* entityAvatarPinataBifPlantGetCollaboration(const avatar::avatarInst_s* plant);
bif::bifPartInst_s* entityAvatarPinataBifTreeGetCollaboration(const avatar::avatarInst_s* tree);

}  // namespace detip::native::entity
