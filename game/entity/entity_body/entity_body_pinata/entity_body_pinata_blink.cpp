// entity_body_pinata_blink, native: a pinata's blinking: loops of eyelid steps, each a time and a rate, played until a
// loop ends.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_blink.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

// One step of a blink loop: how long it lasts and the rate the eyes then move at. A rate of -1 ends a loop (its time
// 0 there ends the blinking, any other time starts the loop again).
struct BlinkStep {
  float time;
  float rate;
};

// The blink loops (0x82BD4A0C, constant data of the executable): loop 2 at step 0, loop 1 at step 3, loop 0 at step 9.
constexpr BlinkStep kBlinkSteps[] = {
    {0.3f, 0.1f}, {0.3f, 0.1f}, {1.0f, -1.0f},                                                   // loop 2
    {2.0f, 0.1f}, {5.0f, 0.06f}, {0.2f, 0.09f}, {1.0f, 0.1f}, {5.0f, 0.1f}, {1.0f, -1.0f},     // loop 1
    {0.0f, 0.1f}, {0.0f, -1.0f},                                                               // loop 0
};

// The first step of the blink's loop: loop 2, 1 and 0 start at steps 0, 3 and 9 (below 1 counts as 0). The original
// reads guest address 0 for any other loop; natively there is none (null), and no caller asks for one.
const BlinkStep* BlinkLoop(const entityBodyPinataBlink_s* blink) {
  const int32_t loop = static_cast<int8_t>(blink->blink);
  if (loop < 1) {
    return &kBlinkSteps[9];
  }
  if (loop == 1) {
    return &kBlinkSteps[3];
  }
  if (loop < 3) {
    return &kBlinkSteps[0];
  }
  return nullptr;
}

constexpr int32_t kEyesStateBlink = 5;  // the eyes close and open again at the step's rate

}  // namespace

// entityBodyPinataBlinkStartLoop(blink, loop): the loop started from its first step's time.
void entityBodyPinataBlinkStartLoop(entityBodyPinataBlink_s* blink, uint32_t loop) {
  blink->blink = static_cast<uint8_t>(loop);
  blink->pos = 0;
  const BlinkStep* first = BlinkLoop(blink);
  blink->mode = kBlinkModePlaying;
  blink->timer = first->time;
}
DETIP_NATIVE(sub_82385678, entityBodyPinataBlinkStartLoop);

// entityBodyPinataBlinkTick(blink, eyes, body): the blink's timer run down by the frame's step; each step that ends
// gives the eyes its rate (1 / the step's rate, state 5) and moves to the next step, or back to the loop's first, or
// ends the blinking.
void entityBodyPinataBlinkTick(entityBodyPinataBlink_s* blink, entityBodyPinataEyes_s* eyes, entityBodyPinataInst_s* body) {
  if (blink->mode == kBlinkModeEnded) {
    return;
  }
  float left = TimeStep(ActorOf(body));
  if (!(left > 0.0f)) {
    return;
  }
  for (;;) {
    const float timer = blink->timer - left;
    blink->timer = timer;
    if (timer > 0.0f) {
      return;
    }
    left = std::fabs(timer);
    const BlinkStep* step = BlinkLoop(blink) + static_cast<int8_t>(blink->pos);
    eyes->speed = 1.0f / step->rate;
    eyes->state = kEyesStateBlink;
    const BlinkStep* next = step + 1;
    const BlinkStep* from;
    if (next->rate != -1.0f) {
      blink->pos = static_cast<uint8_t>(blink->pos + 1);
      from = next;
    } else if (next->time == 0.0f) {
      blink->mode = kBlinkModeEnded;
      return;
    } else {
      from = BlinkLoop(blink);
      blink->pos = 0;
    }
    blink->timer = from->time;
    if (!(left > 0.0f)) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82385718, entityBodyPinataBlinkTick);

// entityBodyPinataBlink_Serialise(stream, blink): the blink (8 bytes): timer, blink, pos, mode. Returns 1.
int32_t entityBodyPinataBlink_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataBlink_s* blink) {
  using namespace serialise;
  SetSize<entityBodyPinataBlink_s>(stream);
  RWFloat(stream, &blink->timer, "timer");
  RWByte(stream, &blink->blink, "blink");
  RWByte(stream, &blink->pos, "pos");
  RWByte(stream, &blink->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_82385868, entityBodyPinataBlink_Serialise);

}  // namespace detip::native::entity
