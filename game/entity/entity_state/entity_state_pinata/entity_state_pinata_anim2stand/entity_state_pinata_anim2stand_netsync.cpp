// entity_state_pinata_anim2stand_netsync, native: the anim to stand state's live message: the weighted anim the owning
// box picked, sent to the other boxes and stored on their bodies.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The live message of the anim pick.
constexpr uint32_t kMsgAnim = 141;

}  // namespace

// entityStatePinataAnim2StandNetSyncSendAnim(state): the anim the owning box picked (its number and loops) sent to
// every member of the session after the actor's game id.
void entityStatePinataAnim2StandNetSyncSendAnim(entityStatePinataAnim2StandInst_s* state) {
  live::netPackInst_s* pack = net::netPackGetEntityStateAnim2StandAnimPack();
  uint8_t* buffer = GetDataBuffer(0);
  PackGameId(buffer, StateActor(&state->state));
  net::netPackInstCompressTo(pack, buffer, &state->animationNumber, 0, kGameIdBits);
  net::netPackInstCompressTo(pack, buffer, &state->numberOfLoops, 1, kGameIdBits);
  SendToSessionMembers(kMsgAnim, buffer, net::netPackInstGetBits(pack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82416210, entityStatePinataAnim2StandNetSyncSendAnim);

// entityStatePinataAnim2StandNetSyncHandleAnim(body, msg, offset): the owning box's anim pick unpacked into the body's
// live anim (its state anim's +8 and +12), for the state to play when it starts.
void entityStatePinataAnim2StandNetSyncHandleAnim(entityBodyPinataInst_s* body, live::liveMsg_s* msg, uint32_t offset) {
  live::netPackInst_s* pack = net::netPackGetEntityStateAnim2StandAnimPack();
  obj::gameIdComplete_s id;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &id, 0, 1);
  support::supportPinataActorStateAnim_s* stateAnim = &body->pinataBody.stateAnim;
  net::netPackInstCompressFrom(pack, buffer, support::supportPinataActorStateAnimGetLiveAnimationNumber(stateAnim), 0, kGameIdBits);
  net::netPackInstCompressFrom(pack, buffer, support::supportPinataActorStateAnimGetLiveNumLoops(stateAnim), 1, kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824163A0, entityStatePinataAnim2StandNetSyncHandleAnim);

}  // namespace detip::native::entity
