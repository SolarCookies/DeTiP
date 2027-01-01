// actor_state_netsync, native: a body state's update message: which of the actor's pad controls it carries (by the
// state's net sync characteristics: the buttons, all or four, and the two sticks and triggers), packed from the pad and
// fed back to a remote actor's virtual pad.

#include "core/native.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_netsync/actor_netsync_pending.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "game/actor/actor_pending.h"
#include "game/net/net_pack.h"

namespace detip::native::actor {

namespace {

// actorStateNetSyncCharacteristics_e: what the update carries.
constexpr uint32_t kSyncStick = 1;
constexpr uint32_t kSyncSubStick = 2;
constexpr uint32_t kSyncTriggers = 4;
constexpr uint32_t kSyncButtons4 = 8;
constexpr uint32_t kSyncButtonsAll = 16;
constexpr uint32_t kSyncMask = 0x1F;

constexpr uint32_t kButtonsAll = 32;  // the bits of the masks -1 and 15 (the original counts them)
constexpr uint32_t kButtons4 = 4;
constexpr uint32_t kMaskAll = 0xFFFFFFFFu;
constexpr uint32_t kMask4 = 15;

// One stick of the pad's current frame (two floats) packed at *bitOffset, which moves past it.
void PackStick(const float* values, uint8_t* buffer, uint32_t* bitOffset) {
  const ml::mlVec2 stick = {values[0], values[1]};
  const uint32_t bits = net::netPackCommonInputStickTo(&stick, buffer, *bitOffset);
  *bitOffset += bits;
}

// A stick read from the buffer when the sender sent it, skipped by its size otherwise.
void PullStick(const actorStateNetSyncUpdateControlsParams_s* controls, ml::mlVec2* stick, uint32_t characteristics, uint32_t bit, const uint8_t* buffer, uint32_t* bitOffset) {
  if ((controls->characteristics & bit) == 0) {
    return;
  }
  if ((characteristics & bit) != 0) {
    const uint32_t bits = net::netPackCommonInputStickFrom(stick, buffer, *bitOffset);
    *bitOffset += bits;
  } else {
    *bitOffset += net::netPackCommonGetWorkspace()->inputStick.sizeInBits;
  }
}

actorStateInst_s* StateOf(obj::objInst_s* inst) {
  return reinterpret_cast<actorStateInst_s*>(inst);
}

}  // namespace

// actorStateNetSyncPackUpdate(state, buffer, bitOffset): what the update carries, then the buttons (all, or the four;
// the four are written but not counted, as in the original) and the sticks and triggers of the pad's current frame.
void actorStateNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  actorStateInst_s* state = StateOf(inst);
  const actorBodyInst_s* body = state->body;
  uint32_t value = state->netSyncCharacteristics & kSyncMask;
  pad::padInfo_s* pad = ActorOf(body->actor)->_vpad.pad;
  const net::netPackInst_s* pack = actorStateNetSyncGetPack();
  net::netPackInstCompressTo(pack, buffer, &value, 0u, *bitOffset);
  const uint32_t offset = *bitOffset + pack->sizeInBits;
  *bitOffset = offset;
  const uint32_t characteristics = state->netSyncCharacteristics;
  if ((characteristics & kSyncButtonsAll) != 0) {
    const uint32_t bits = net::netPackCommonInputButtonsTo(kMaskAll, pad::padInfoGetCurrentFrameButtons(pad), buffer, offset);
    *bitOffset += bits;
  } else if ((characteristics & kSyncButtons4) != 0) {
    net::netPackCommonInputButtonsTo(kMask4, pad::padInfoGetCurrentFrameButtons(pad), buffer, offset);
  }
  if ((state->netSyncCharacteristics & kSyncStick) != 0) {
    PackStick(pad::padInfoGetCurrentFrameSticks(pad), buffer, bitOffset);
  }
  if ((state->netSyncCharacteristics & kSyncSubStick) != 0) {
    PackStick(pad::padInfoGetCurrentFrameSticks(pad) + 2, buffer, bitOffset);
  }
  if ((state->netSyncCharacteristics & kSyncTriggers) != 0) {
    PackStick(pad::padInfoGetCurrentFrameTriggers(pad), buffer, bitOffset);
  }
}
DETIP_NATIVE(sub_821BE700, actorStateNetSyncPackUpdate);

// actorStateNetSyncUnpackUpdate(state, params, buffer, bitOffset): the update's controls read into its parameters.
void actorStateNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  actorStateNetSyncUpdateParams_s* update = reinterpret_cast<actorStateNetSyncUpdateParams_s*>(params);
  meActorStateNetSyncPullOutTheControlsFromTheBuff(&update->controls, StateOf(inst)->netSyncCharacteristics, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BE8F8, actorStateNetSyncUnpackUpdate);

// actorStateNetSyncGetUpdateSize(state): the update's bits: what it carries, the buttons it carries and the sticks and
// triggers.
uint32_t actorStateNetSyncGetUpdateSize(const obj::objInst_s* inst) {
  const uint32_t characteristics = reinterpret_cast<const actorStateInst_s*>(inst)->netSyncCharacteristics;
  const net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  uint32_t bits = actorStateNetSyncGetPack()->sizeInBits;
  if ((characteristics & kSyncButtonsAll) != 0) {
    bits += packs->inputButton.sizeInBits * kButtonsAll;
  } else if ((characteristics & kSyncButtons4) != 0) {
    bits += packs->inputButton.sizeInBits * kButtons4;
  }
  const uint32_t stickBits = packs->inputStick.sizeInBits;
  if ((characteristics & kSyncStick) != 0) {
    bits += stickBits;
  }
  if ((characteristics & kSyncSubStick) != 0) {
    bits += stickBits;
  }
  if ((characteristics & kSyncTriggers) != 0) {
    bits += stickBits;
  }
  return bits;
}
DETIP_NATIVE(sub_821BE940, actorStateNetSyncGetUpdateSize);

// meActorStateNetSyncPullOutTheControlsFromTheBuff(controls, characteristics, buffer, bitOffset): what the update
// carries, then each control it carries read (or skipped by its size when this state does not take it); the buttons
// and sticks not read are zero.
void meActorStateNetSyncPullOutTheControlsFromTheBuff(actorStateNetSyncUpdateControlsParams_s* controls, uint32_t characteristics, const uint8_t* buffer, uint32_t* bitOffset) {
  const net::netPackInst_s* pack = actorStateNetSyncGetPack();
  const uint32_t buttonBits = net::netPackCommonGetWorkspace()->inputButton.sizeInBits;
  net::netPackInstCompressFrom(pack, buffer, &controls->characteristics, 0u, *bitOffset);
  *bitOffset += pack->sizeInBits;
  const uint32_t sent = controls->characteristics;
  controls->buttons = 0;
  if ((sent & kSyncButtonsAll) != 0) {
    if ((characteristics & kSyncButtonsAll) != 0) {
      const uint32_t bits = static_cast<uint32_t>(net::netPackCommonInputButtonsFrom(kMaskAll, &controls->buttons, buffer, *bitOffset));
      *bitOffset += bits;
    } else {
      *bitOffset += buttonBits * kButtonsAll;
    }
  } else if ((sent & kSyncButtons4) != 0) {
    if ((characteristics & kSyncButtons4) != 0) {
      const uint32_t bits = static_cast<uint32_t>(net::netPackCommonInputButtonsFrom(kMask4, &controls->buttons, buffer, *bitOffset));
      *bitOffset += bits;
    } else {
      *bitOffset += buttonBits * kButtons4;
    }
  }
  controls->stick = {0.0f, 0.0f};
  PullStick(controls, &controls->stick, characteristics, kSyncStick, buffer, bitOffset);
  controls->subStick = {0.0f, 0.0f};
  PullStick(controls, &controls->subStick, characteristics, kSyncSubStick, buffer, bitOffset);
  controls->triggers = {0.0f, 0.0f};
  PullStick(controls, &controls->triggers, characteristics, kSyncTriggers, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BEA78, meActorStateNetSyncPullOutTheControlsFromTheBuff);

// actorStateNetSyncExecuteUpdate(state, params): the update's controls fed to the actor's virtual pad.
void actorStateNetSyncExecuteUpdate(actorStateInst_s* state, actorStateNetSyncUpdateParams_s* params) {
  actorBodyInst_s* body = state->body;
  actorStateNetSyncExecuteUpdateControls(body->actor, &params->controls, body);
}
DETIP_NATIVE(sub_821BE908, actorStateNetSyncExecuteUpdate);

// actorStateNetSyncExecuteUpdateControls(actor, controls, body): the controls set as the virtual pad's manual values,
// fed to the pad on its next tick. (The original zeroes a stick whose address is null, which an address inside the
// controls never is.)
void actorStateNetSyncExecuteUpdateControls(avatar::avatarInst_s* actor, const actorStateNetSyncUpdateControlsParams_s* controls, [[maybe_unused]] actorBodyInst_s* body) {
  const float trigger2 = controls->triggers.y;
  const float trigger1 = controls->triggers.x;
  const uint32_t buttons = controls->buttons;
  actorNetSync_s* netsync = &ActorOf(actor)->_netsync;
  netsync->manual = 1;
  netsync->manualSticks[0] = controls->stick.x;
  netsync->manualSticks[1] = controls->stick.y;
  netsync->manualSticks[2] = controls->subStick.x;
  netsync->manualSticks[3] = controls->subStick.y;
  netsync->manualButtons = buttons;
  netsync->manualTriggers[0] = trigger1;
  netsync->manualTriggers[1] = trigger2;
}
DETIP_NATIVE(sub_821BE9F0, actorStateNetSyncExecuteUpdateControls);

}  // namespace detip::native::actor
