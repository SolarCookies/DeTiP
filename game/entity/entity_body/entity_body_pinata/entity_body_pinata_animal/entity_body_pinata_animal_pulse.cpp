// entity_body_pinata_animal_pulse, native: an animal's colour pulse: a cosine wave whose rate blends from a start to an
// end number of pulses a second, giving the colour amount the body draws with.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_pulse.h"

#include <algorithm>

#include "core/native.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/serialise/serialise.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr uint32_t kNodePulse = 9043;                         // mlPulse_s

}  // namespace

// entityBodyPinataAnimalPulsePreAnimUpdate(body): while the pulse is active: its timer advanced, the wave's value from
// the cosine of the time left in its period, and at the end of each period a new period from the rate the blend has
// reached (mlMap from the start to the end rate). The colour amount follows the wave. The wave is the pulse's
// mlPulse_s: scale (its value), baseScale, pulseScalar (the amplitude), pulseTimer and pulseDuration (the period).
void entityBodyPinataAnimalPulsePreAnimUpdate(entityBodyPinataAnimalInst_s* body) {
  entityBodyPinataAnimalPulse_s* pulse = &body->_pulse;
  const avatar::avatarInst_s* actor = Actor(body);
  if (pulse->pulseActive == 0) {
    return;
  }
  pulse->timer += actor->_timer.secs;
  ml::mlPulse_s& wave = pulse->pulse;
  const float timer = wave.pulseTimer;
  const float step = actor->_timer.secs;
  if (timer > 0.0f) {
    const float angle = (1.0f - timer / wave.pulseDuration) * ml::kTwoPi;
    const float cosine = math::mathCos(angle);
    const float base = wave.baseScale;
    const float amplitude = wave.pulseScalar;
    wave.scale = base + amplitude * base * cosine;
  } else {
    wave.scale = wave.baseScale;
  }
  const float left = wave.pulseTimer - step;
  wave.pulseTimer = left;
  if (!(left > 0.0f)) {
    const float period = wave.pulseDuration;
    wave.pulseTimer = left + period;
    const float rate = ml::mlMap(pulse->timer, 0.0f, pulse->blendTime, pulse->startPulsePerSecond, pulse->endPulsePerSecond);
    const float next = 1.0f / rate;
    wave.pulseTimer = std::min(wave.pulseTimer, next);
    wave.pulseDuration = next;
  }
  pulse->colourAmount = wave.scale;
}
DETIP_NATIVE(sub_82381190, entityBodyPinataAnimalPulsePreAnimUpdate);

// entityBodyPinataAnimalPulse_Serialise(stream, pulse): the pulse (44 bytes): pulseActive, colourAmount, timer,
// startPulsePerSecond, endPulsePerSecond, blendTime, pulse.
int32_t entityBodyPinataAnimalPulse_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalPulse_s* pulse) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalPulse_s>(stream);
  RWBool(stream, &pulse->pulseActive, "pulseActive");
  RWFloat(stream, &pulse->colourAmount, "colourAmount");
  RWFloat(stream, &pulse->timer, "timer");
  RWFloat(stream, &pulse->startPulsePerSecond, "startPulsePerSecond");
  RWFloat(stream, &pulse->endPulsePerSecond, "endPulsePerSecond");
  RWFloat(stream, &pulse->blendTime, "blendTime");
  SerialiseMember(stream, &pulse->pulse, "pulse", kNodePulse, 1, ml::mlPulse_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823812A0, entityBodyPinataAnimalPulse_Serialise);

}  // namespace detip::native::entity
