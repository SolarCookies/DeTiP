// entity_state_pinata_path_netsync, native: the path state's update message: its mode, packed for remote boxes with
// the path state's update pack (0x83A58F58) and set on them.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h"

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_pending.h"
#include "game/entity/entity_support.h"

namespace detip::native::entity {

// entityStatePinataPathNetSyncGetUpdateSize(state): the bits of the update: the state's mode as the update pack takes
// it.
uint32_t entityStatePinataPathNetSyncGetUpdateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return net::netPackInstGetBits(net::netPackGetEntityStatePathUpdatePack());
}
DETIP_NATIVE(sub_82424700, entityStatePinataPathNetSyncGetUpdateSize);

// entityStatePinataPathNetSyncPackUpdate(state, buffer, bitOffset): the state's mode packed at the bit offset, which
// moves past it. The pack reads a copy of the mode, as the original does from its stack.
void entityStatePinataPathNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  const entityStatePinataPathInst_s* state = PathStateOf(inst);
  live::netPackInst_s* pack = net::netPackGetEntityStatePathUpdatePack();
  const int32_t mode = state->mode;
  net::netPackInstCompressTo(pack, buffer, &mode, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(pack);
}
DETIP_NATIVE(sub_82424710, entityStatePinataPathNetSyncPackUpdate);

// entityStatePinataPathNetSyncUnpackUpdate(state, params, buffer, bitOffset): the update's mode read into its
// parameters; the bit offset moves past it.
void entityStatePinataPathNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  auto* update = reinterpret_cast<entityStatePinataPathNetSyncUpdateParams_s*>(params);
  live::netPackInst_s* pack = net::netPackGetEntityStatePathUpdatePack();
  net::netPackInstCompressFrom(pack, buffer, &update->mode, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(pack);
}
DETIP_NATIVE(sub_82424778, entityStatePinataPathNetSyncUnpackUpdate);

// entityStatePinataPathNetSyncExecuteUpdate(state, params): a remote state takes the update's mode
// (entityStatePinataPath_meSetModeX). Returns the state.
obj::objInst_s* entityStatePinataPathNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  const auto* update = reinterpret_cast<const entityStatePinataPathNetSyncUpdateParams_s*>(params);
  entityStatePinataPath_meSetModeX(state, EntityPinataBodyOf(state->state.body.get()), update->mode);
  return inst;
}
DETIP_NATIVE(sub_824247E0, entityStatePinataPathNetSyncExecuteUpdate);

}  // namespace detip::native::entity
