// entity_mind_padcontrol_achievegoal, native: the pad control mind's goals: its interactive goal and the basic mind's
// others.

#include "game/entity/entity_mind/entity_mind_padcontrol/entity_mind_padcontrol_achievegoal.h"

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_pending.h"

namespace detip::native::entity {

namespace {

constexpr float kButtonTimerMax = 5.0f;  // 820E6E90

}  // namespace

// _entityMindPadControlAchieveGoal(mind, goal): goal 39 is the interactive one (entityMindPadControlAchieveGoal
// Interactive with actorVPadUpdateCache, inlined): each of the 32 button timers (the actor's virtual pad values) counts
// the time since its button was pressed, up to 5 seconds, and restarts while the body takes input and the button is
// pressed. Any other goal is the basic pinata mind's. 1 (running).
uint32_t _entityMindPadControlAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  if (goal->id != actor::actorMindGoalId_Interactive) {
    return _entityMindPinataBasicAchieveGoal(mind, goal);
  }
  avatar::avatarInst_s* actor = mind->actor;
  actor::actorInst_s* actorPart = actor::ActorOf(actor);
  const actor::actorBodyInst_s* body = actorPart->body;
  const float reactionTime = actor->_timer.secs;  // actorMindInstGetReactionTime
  // actorBodyInputIsEnabled
  const bool inputEnabled = body->_input.ignoreThisFrame == 0 && body->_input.disableCount == 0 && body->_input.disableTimer == 0.0f;
  for (uint32_t button = 0; button < actor::kVPadValueCount; ++button) {
    float& timer = actorPart->_vpad.values[button];
    // padInfoGetButtonsPressed: the pad's current frame, read again each time round
    if (inputEnabled && (pad::padInfoGetCurrentFrameButtonsPressed(actorPart->_vpad.pad) & (1u << button)) != 0) {
      timer = 0.0f;
      continue;
    }
    const float time = timer + reactionTime;
    timer = time;
    if (time > kButtonTimerMax) {
      timer = kButtonTimerMax;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8238F608, _entityMindPadControlAchieveGoal);

}  // namespace detip::native::entity
