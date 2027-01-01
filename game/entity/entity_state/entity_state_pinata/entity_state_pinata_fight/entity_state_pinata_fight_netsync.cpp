// entity_state_pinata_fight_netsync, native: the fight state's net sync (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight/entity_state_pinata_fight_netsync.cpp): its
// mode and fight state packed into updates and applied on the other boxes, and the callout message a fighter sends.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kLiveMsgFightCallout = 159;
constexpr uint32_t kCalloutChannel = 2;

}  // namespace

// entityStatePinataFightNetSyncGetUpdateSize(state): the bits of an update, both packs.
uint32_t entityStatePinataFightNetSyncGetUpdateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return net::netPackInstGetBits(net::netPackGetEntityStateFightStatePack()) + net::netPackInstGetBits(net::netPackGetEntityStateFightModePack());
}
DETIP_NATIVE(sub_8241B510, entityStatePinataFightNetSyncGetUpdateSize);

// entityStatePinataFightNetSyncPackUpdate(state, buffer, offset): the mode and the fight state packed at *offset,
// which moves past each.
void entityStatePinataFightNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  auto* state = reinterpret_cast<entityStatePinataFightInst_s*>(inst);
  live::netPackInst_s* modePack = net::netPackGetEntityStateFightModePack();
  live::netPackInst_s* fightStatePack = net::netPackGetEntityStateFightStatePack();
  net::netPackInstCompressTo(modePack, buffer, &state->mode, 0, *offset);
  *offset += net::netPackInstGetBits(modePack);
  net::netPackInstCompressTo(fightStatePack, buffer, &state->fightState, 0, *offset);
  *offset += net::netPackInstGetBits(fightStatePack);
}
DETIP_NATIVE(sub_8241B528, entityStatePinataFightNetSyncPackUpdate);

// entityStatePinataFightNetSyncUnpackUpdate(state, params, buffer, offset): the mode and the fight state unpacked from
// *offset into the parameters, *offset moving past each.
void entityStatePinataFightNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams, const uint8_t* buffer, uint32_t* offset) {
  auto* params = reinterpret_cast<entityStatePinataFightNetSyncUpdateParams_s*>(objParams);
  live::netPackInst_s* modePack = net::netPackGetEntityStateFightModePack();
  live::netPackInst_s* fightStatePack = net::netPackGetEntityStateFightStatePack();
  net::netPackInstCompressFrom(modePack, buffer, &params->mode, 0, *offset);
  *offset += net::netPackInstGetBits(modePack);
  net::netPackInstCompressFrom(fightStatePack, buffer, &params->fightState, 0, *offset);
  *offset += net::netPackInstGetBits(fightStatePack);
}
DETIP_NATIVE(sub_8241B598, entityStatePinataFightNetSyncUnpackUpdate);

// entityStatePinataFightNetSyncExecuteUpdate(state, params): the unpacked mode and fight state applied. Returns the
// state.
obj::objInst_s* entityStatePinataFightNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams) {
  auto* state = reinterpret_cast<entityStatePinataFightInst_s*>(inst);
  const auto* params = reinterpret_cast<const entityStatePinataFightNetSyncUpdateParams_s*>(objParams);
  entityStatePinataFightSetMode(state, EntityPinataBodyOf(state->state.body.get()), params->mode);
  entityStatePinataFightSetFightState(state, params->fightState, 0);
  return inst;
}
DETIP_NATIVE(sub_8241B610, entityStatePinataFightNetSyncExecuteUpdate);

// The size of the fight's update parameters: the guest's table points at a constant getter the linker shares with
// other classes (0x8229C2D8). Native only, unmarked.
uint32_t entityStatePinataFightNetSyncGetUpdateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return sizeof(entityStatePinataFightNetSyncUpdateParams_s);
}

// entityStatePinataFightNetSyncSendCallout(actor): the actor's game id sent to every connected box of the session on
// channel 2.
void entityStatePinataFightNetSyncSendCallout(avatar::avatarInst_s* actor) {
  uint8_t* buffer = GetDataBuffer(1);
  PackGameId(buffer, actor);
  SendToSessionMembers(kLiveMsgFightCallout, buffer, kGameIdBits, kCalloutChannel);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8241B668, entityStatePinataFightNetSyncSendCallout);

}  // namespace detip::native::entity
