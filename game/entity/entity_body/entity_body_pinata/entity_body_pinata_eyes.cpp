// entity_body_pinata_eyes, native: a pinata's eyes: their open and close states, the mood they show, and the model
// switches that draw them.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_eyes.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

// entityBodyPinataEyes_s.state: opening (1, then 2 open), closing (3 and 7, then 0 shut), a blink opening (5, then 6
// which closes again as 7).
constexpr int32_t kEyesOpening = 1;
constexpr int32_t kEyesOpen = 2;
constexpr int32_t kEyesClosing = 3;
constexpr int32_t kEyesBlinkOpening = 5;
constexpr int32_t kEyesBlinkOpen = 6;
constexpr int32_t kEyesBlinkClosing = 7;

constexpr uint32_t kSwitchClosed = 30;     // the model switch of the closed eyes
constexpr uint32_t kSwitchMoodFirst = 29;  // the mood switches, 29 down to 26
constexpr uint32_t kMoodSwitches = 4;
constexpr float kLidSteps = std::bit_cast<float>(0x407FFFD6u);  // 3.99999 (82161870)
constexpr int32_t kLidsShut = 3;

// The avatar's drawn model, null for none.
model::modelInst_s* DrawnModel(const avatar::avatarInst_s* avatar) {
  return avatar->_model.draw;
}

}  // namespace

// entityBodyPinataAvatarPointer_Serialise(stream, element): an avatar pointer (4 bytes): avatar. Returns 1.
int32_t entityBodyPinataAvatarPointer_Serialise(serialise::serialiseStream_s* stream, Ptr<avatar::avatarInst_s>* element) {
  using namespace serialise;
  SetSize<Ptr<avatar::avatarInst_s>>(stream);
  RWPointer(stream, element, "avatar");
  return 1;
}
DETIP_NATIVE(sub_82385CC8, entityBodyPinataAvatarPointer_Serialise);

// meSetMoodSwitches(actor, a, b, c, d): the four mood switches (29 to 26) set to a, b, c and d, each
// one the model has.
static void meSetMoodSwitches(avatar::avatarInst_s* actor, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  const uint32_t values[kMoodSwitches] = {a, b, c, d};
  for (uint32_t i = 0; i < kMoodSwitches; ++i) {
    model::modelInst_s* model = DrawnModel(actor);
    const uint32_t index = kSwitchMoodFirst - i;
    if (model != nullptr && avatar::avatarModelIsSwitchPresent(model, index) != 0) {
      avatar::avatarModelSetSwitchState(actor, index, values[i] & 0xFFu);
    }
  }
}
DETIP_NATIVE(sub_82385D48, meSetMoodSwitches);

// meSetSwitches(body, eyes): with a closed eyes switch on the model, the lids' step (1 to 3, from how
// far the eyes have closed): fully closed sets the closed switch and clears the moods, otherwise the mood's switch gets
// the step.
static void meSetSwitches(entityBodyPinataInst_s* body, entityBodyPinataEyes_s* eyes) {
  avatar::avatarInst_s* actor = ActorOf(body);
  model::modelInst_s* model = DrawnModel(actor);
  if (model == nullptr || avatar::avatarModelIsSwitchPresent(model, kSwitchClosed) == 0) {
    return;
  }
  const float step = ml::mlMap(eyes->pos, 0.0f, 1.0f, 1.0f, kLidSteps);
  const uint32_t lids = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(step));
  if (static_cast<int32_t>(lids) == kLidsShut) {
    avatar::avatarModelSetSwitchState(actor, kSwitchClosed, 1u);
    meSetMoodSwitches(actor, 0u, 0u, 0u, 0u);
    return;
  }
  avatar::avatarModelSetSwitchState(actor, kSwitchClosed, 0u);
  switch (static_cast<uint32_t>(eyes->mood)) {
    case 0:
      meSetMoodSwitches(actor, lids, 0u, 0u, 0u);
      break;
    case 1:
      meSetMoodSwitches(actor, 0u, lids, 0u, 0u);
      break;
    case 2:
      meSetMoodSwitches(actor, 0u, 0u, lids, 0u);
      break;
    case 3:
      meSetMoodSwitches(actor, 0u, 0u, 0u, lids);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82385E28, meSetSwitches);

// entityBodyPinataEyesTick(body, eyes): the eyes' lids moved at their speed (opening in states 1 and 5, closing in 3
// and 7), each state moving on at its end, the next mood taken on in states 2 and 6; then the model's switches.
void entityBodyPinataEyesTick(entityBodyPinataInst_s* body, entityBodyPinataEyes_s* eyes) {
  const float step = TimeStep(ActorOf(body));
  auto takeMood = [eyes] {
    const int32_t next = eyes->nextMood;
    if (next != eyes->mood) {
      eyes->mood = next;
    }
  };
  auto open = [&](int32_t nextState) {
    const float pos = eyes->pos + eyes->speed * step;
    eyes->pos = pos;
    if (pos > 1.0f) {
      eyes->pos = 1.0f;
      eyes->state = nextState;
    }
  };
  auto close = [&] {
    const float pos = eyes->pos - eyes->speed * step;
    eyes->pos = pos;
    if (pos < 0.0f) {
      eyes->pos = 0.0f;
      eyes->state = 0;
    }
  };
  switch (eyes->state) {
    case kEyesOpening:
      open(kEyesOpen);
      break;
    case kEyesOpen:
      takeMood();
      break;
    case kEyesClosing:
    case kEyesBlinkClosing:
      close();
      break;
    case kEyesBlinkOpening:
      open(kEyesBlinkOpen);
      break;
    case kEyesBlinkOpen:
      eyes->state = kEyesBlinkClosing;
      takeMood();
      break;
    default:
      break;
  }
  meSetSwitches(body, eyes);
}
DETIP_NATIVE(sub_82385F50, entityBodyPinataEyesTick);

// entityBodyPinataEyesSetMood(body, eyes, mood): the mood the eyes go to next, when the model has its switch (29 less
// the mood); no mood otherwise.
void entityBodyPinataEyesSetMood(entityBodyPinataInst_s* body, entityBodyPinataEyes_s* eyes, int32_t mood) {
  model::modelInst_s* model = DrawnModel(ActorOf(body));
  if (model != nullptr && avatar::avatarModelIsSwitchPresent(model, (kSwitchMoodFirst - static_cast<uint32_t>(mood)) & 0xFFu) != 0) {
    eyes->nextMood = mood;
    return;
  }
  eyes->nextMood = 0;
}
DETIP_NATIVE(sub_82386050, entityBodyPinataEyesSetMood);

// entityBodyPinataEyes_Serialise(stream, eyes): the eyes (20 bytes): state, mood, nextMood, speed, pos. Returns 1.
int32_t entityBodyPinataEyes_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataEyes_s* eyes) {
  using namespace serialise;
  SetSize<entityBodyPinataEyes_s>(stream);
  RWInt(stream, &eyes->state, "state");
  RWInt(stream, &eyes->mood, "mood");
  RWInt(stream, &eyes->nextMood, "nextMood");
  RWFloat(stream, &eyes->speed, "speed");
  RWFloat(stream, &eyes->pos, "pos");
  return 1;
}
DETIP_NATIVE(sub_823860B8, entityBodyPinataEyes_Serialise);

}  // namespace detip::native::entity
