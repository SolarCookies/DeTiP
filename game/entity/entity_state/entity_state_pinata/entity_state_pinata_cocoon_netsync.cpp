// entity_state_pinata_cocoon_netsync, native: the cocoon state's live message: its mode, sent to the other boxes.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kLiveMsgMode = 137;  // the live message of the cocoon's mode

}  // namespace

// entityStatePinataCocoonNetSyncSendMode(state, mode): the state's new mode sent to every member of the session after
// the actor's game id. The pack reads the mode where the original keeps it, in its argument's home slot.
void entityStatePinataCocoonNetSyncSendMode(entityStatePinataCocoonInst_s* state, int32_t mode) {
  live::netPackInst_s* pack = net::netPackGetEntityStateCocoonModePack();
  const int32_t home = mode;
  uint8_t* buffer = GetDataBuffer(1);
  PackGameId(buffer, StateActor(&state->anim2Stand.state));
  net::netPackInstCompressTo(pack, buffer, &home, 0, kGameIdBits);
  SendToSessionMembers(kLiveMsgMode, buffer, net::netPackInstGetBits(pack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82417C28, entityStatePinataCocoonNetSyncSendMode);

}  // namespace detip::native::entity
