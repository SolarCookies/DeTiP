// entity_state_pinata_timebomb, native: the time bomb state, an anim to stand state whose body pulses its colour while
// it runs. The anim to stand state's message handler sits here, as on the guest.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_rest.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_timebomb.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The pulse a time bomb starts: from a quarter to two pulses a second, and its mlPulse_s.
constexpr float kStartPulsePerSecond = 0.25f;
constexpr float kEndPulsePerSecond = 2.0f;
constexpr float kPulseScale = 0.5f;
constexpr float kPulseBaseScale = 0.5f;
constexpr float kPulseScalar = 1.0f;
constexpr float kPulseTimer = 4.0f;
constexpr float kPulseDuration = 4.0f;

// The time bomb state's table (0x83EDDB78) and its ready byte (0x83EDDC28).
actor::ClassFuncTable<actor::actorStateFunc_s>& TimeBombFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

}  // namespace

// entityStatePinataAnim2Stand_meInstMessage(inst, msg): the state transition message goes to the anim to stand state's
// transition code; any other message is not handled here. Returns the transition code's answer; the original leaves
// the state in r3 otherwise, which is 0 here.
uint32_t entityStatePinataAnim2Stand_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  return entityStatePinataAnim2Stand_meProcessTransitionMsg(Anim2StandOf(inst), reinterpret_cast<entityMsgStateTransition_s*>(msg));
}
DETIP_NATIVE(sub_8242C458, entityStatePinataAnim2Stand_meInstMessage);

// entityStatePinataTimeBombClassFuncGet(): the time bomb state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots (the rest state's pre anim step).
obj::objFunc_s* entityStatePinataTimeBombClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = TimeBombFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataAnim2Stand_meGetSize;
    funcs->obj.constructor = entityStatePinataTimeBomb_meInstConstruct;
    funcs->obj.destructor = entityStatePinataTimeBomb_meInstDestruct;
    funcs->obj.message = entityStatePinataAnim2Stand_meInstMessage;
    funcs->preAnim = entityStatePinataRest_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82432890, entityStatePinataTimeBombClassFuncGet);

// entityStatePinataTimeBomb_meInstConstruct(inst, params, fromStream): a new time bomb state starts the body's colour
// pulse (entityBodyPinataAnimalPulseActivate, inlined): from 0.25 to 2 pulses a second over the parameters' blend time
// (the anim to stand parameters' loop time, +0xE8). Always succeeds.
int32_t entityStatePinataTimeBomb_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    entityBodyPinataAnimalPulse_s* pulse = &EntityAnimalBodyOf(Anim2StandOf(inst)->state.body.get())->_pulse;
    pulse->colourAmount = 0.0f;
    pulse->startPulsePerSecond = kStartPulsePerSecond;
    pulse->pulseActive = 1;
    pulse->endPulsePerSecond = kEndPulsePerSecond;
    pulse->blendTime = reinterpret_cast<const entityStatePinataAnim2StandParams_s*>(params)->loopTime;
    pulse->pulse.scale = kPulseScale;
    pulse->pulse.baseScale = kPulseBaseScale;
    pulse->pulse.pulseScalar = kPulseScalar;
    pulse->pulse.pulseTimer = kPulseTimer;
    pulse->pulse.pulseDuration = kPulseDuration;
  }
  return 1;
}
DETIP_NATIVE(sub_82432920, entityStatePinataTimeBomb_meInstConstruct);

// entityStatePinataTimeBomb_meInstDestruct(inst): the body's colour pulse stops (entityBodyPinataAnimalPulseDeactivate,
// inlined).
void entityStatePinataTimeBomb_meInstDestruct(obj::objInst_s* inst) {
  EntityAnimalBodyOf(Anim2StandOf(inst)->state.body.get())->_pulse.pulseActive = 0;
}
DETIP_NATIVE(sub_82432998, entityStatePinataTimeBomb_meInstDestruct);

}  // namespace detip::native::entity
