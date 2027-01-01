// entity_strategy_pinata_animal_id_getcaught, native: the GetCaught strategy: an animal in a sub garden lets itself be
// caught (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_getcaught.cpp).

#include <bit>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/stats/stats_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdGetCaught = 1103;
constexpr uint32_t kInterrupts = 0x10000200;

// The sub states.
constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateStart = 91;
constexpr int32_t kSubStateShrink = 129;   // the animal moves to the catch point and shrinks into the net
constexpr int32_t kSubStateCaught = 134;
constexpr int32_t kSubStateCaughtIdle = 139;
constexpr int32_t kSubStateRegrow = 142;   // it grows back to its size

constexpr uint32_t kMsgCatchAt = 712;      // +4 the point to be caught at
constexpr uint32_t kMsgReleased = 713;
constexpr uint32_t kAbilityCaught = 18;
constexpr uint32_t kBodyBeingCaught = 1177;

constexpr float kScaredSeconds = 5.0f;  // 0x820E6E90

// objMsg_e 712: where to be caught.
struct MsgCatchAt_s {
  obj::objMsg_s header;
  ml::mlVec pos;  // +0x04
};

const GetCaughtParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const GetCaughtParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGetCaught));
}

// meSetAnimalPosAndScale(strategy, actor, fraction): the animal placed and scaled `fraction` of the way through the
// catch (start + delta * fraction).
void meSetAnimalPosAndScale(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, float fraction) {
  const entityStrategyPinataAnimalGetCaught_s& caught = strategy->_getCaught;
  ml::mlVec pos;
  pos = caught.startPos + caught.deltaPos * fraction;
  ml::mlVec scale;
  scale = caught.startScale + caught.deltaScale * fraction;
  actor::actorPosSet(actor, &pos);
  avatar::avatarScaleSetVec(actor, &scale);
}
DETIP_NATIVE(sub_8245D178, meSetAnimalPosAndScale);

// One step of the shrink or the regrow (of `duration` seconds): placed and scaled along the way, and at the end the
// next sub state. Retail quirk: a timer whose word is already 0 is not run down, so the step stays at the end without
// moving on.
void StepCatch(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, float duration, int32_t next) {
  float& timer = strategy->_getCaught.timer;
  if (std::bit_cast<uint32_t>(timer) == 0 || (timer = RunDown(timer, actor->_timer.secs)) != 0.0f) {
    meSetAnimalPosAndScale(strategy, actor, (duration - timer) / duration);
    return;
  }
  meSetAnimalPosAndScale(strategy, actor, 1.0f);
  entityStrategyPinataAnimalIdGetCaught_meSetSubState(strategy, static_cast<uint32_t>(next));
}

}  // namespace

// entityStrategyPinataAnimalIdGetCaughtCanDo(strategy): 1 in a sub garden, else 0.
float entityStrategyPinataAnimalIdGetCaughtCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return support::supportSceneIsThisASubGardenScene(Actor(strategy)->scene) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8245CB58, entityStrategyPinataAnimalIdGetCaughtCanDo);

// entityStrategyPinataAnimalIdGetCaughtInit(strategy): ability 18 off, the body's being caught flag (+1177) set; it
// starts (91).
void entityStrategyPinataAnimalIdGetCaughtInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityCaught, 0);
  BodyFlagAt(body, kBodyBeingCaught) = 1;
  entityStrategyPinataAnimalIdGetCaught_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_8245CBA8, entityStrategyPinataAnimalIdGetCaughtInit);

// entityStrategyPinataAnimalIdGetCaughtRelease(strategy): the body's being caught flag and the sub state cleared.
void entityStrategyPinataAnimalIdGetCaughtRelease(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlagAt(Body(strategy), kBodyBeingCaught) = 0;
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8245CC00, entityStrategyPinataAnimalIdGetCaughtRelease);

// entityStrategyPinataAnimalIdGetCaughtMessage(strategy, msg): 712 gives where to be caught (sub state 129), 713 moves
// on (142).
void entityStrategyPinataAnimalIdGetCaughtMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const int32_t id = static_cast<int32_t>(msg->id);
  if (id <= 317) {
    return;
  }
  if (id == static_cast<int32_t>(kMsgCatchAt)) {
    strategy->_getCaught.endPos = reinterpret_cast<const MsgCatchAt_s*>(msg)->pos;
    entityStrategyPinataAnimalIdGetCaught_meSetSubState(strategy, kSubStateShrink);
  } else if (id == static_cast<int32_t>(kMsgReleased)) {
    entityStrategyPinataAnimalIdGetCaught_meSetSubState(strategy, kSubStateRegrow);
  }
}
DETIP_NATIVE(sub_8245CDA0, entityStrategyPinataAnimalIdGetCaughtMessage);

// entityStrategyPinataAnimalIdGetCaughtTick(strategy): an interrupt ends a finished catch (the animal picks something
// to do). The start goes to caught; the shrink and the regrow step until their timers run out, then go on to caught
// idle and done.
void entityStrategyPinataAnimalIdGetCaughtTick(entityStrategyPinataAnimalInst_s* strategy) {
  const GetCaughtParams_s* params = Params(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterrupts) != 0 && strategy->subState == kSubStateDone) {
    DoSomething(strategy);
    return;
  }
  switch (strategy->subState) {
    case kSubStateStart:
      entityStrategyPinataAnimalIdGetCaught_meSetSubState(strategy, kSubStateCaught);
      return;
    case kSubStateShrink:
      StepCatch(strategy, actor, params->shrinkTime, kSubStateCaughtIdle);
      return;
    case kSubStateRegrow:
      StepCatch(strategy, actor, params->regrowTime, kSubStateDone);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8245CC18, entityStrategyPinataAnimalIdGetCaughtTick);

// entityStrategyPinataAnimalIdGetCaught_meSetSubState(strategy, subState): done scares the animal off the catch point
// for 5 seconds; caught clears its goals. The shrink starts from where the animal is towards the catch point, to its
// scale times its stats' caught scale; the regrow stays in place and grows from the current scale back to the scale
// it had. Retail quirk: without stats the caught scale is read from guest address 2356; natively that reads as 0.
void entityStrategyPinataAnimalIdGetCaught_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  const GetCaughtParams_s* params = Params(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalGetCaught_s& caught = strategy->_getCaught;
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateDone:
      support::supportPinataMsg_Send_SetScared(actor, &caught.endPos, 0, 1, kScaredSeconds);
      return;
    case kSubStateCaught:
      actor::actorMindGoalListClear(mind);
      return;
    case kSubStateShrink: {
      caught.timer = params->shrinkTime;
      const stats::statsManagerUnit_s* unit = Juice(actor)->statsUnit;
      const stats::statsActorCommon_s* stats = unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(static_cast<const stats::statsCommon_s*>(unit->common)) : nullptr;
      const float caughtScale = stats != nullptr ? stats::statsActorCommonGetCaughtScale(stats) : 0.0f;
      avatar::avatarPosGet(actor, &caught.startPos);
      caught.startScale = actor->scale;
      caught.endScale = caught.startScale * caughtScale;
      caught.deltaPos = caught.endPos - caught.startPos;
      caught.deltaScale = caught.endScale - caught.startScale;
      return;
    }
    case kSubStateRegrow:
      caught.timer = params->regrowTime;
      caught.endScale = caught.startScale;
      caught.startScale = actor->scale;
      caught.deltaPos = {0.0f, 0.0f, 0.0f};
      caught.deltaScale = caught.endScale - caught.startScale;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8245CDF0, entityStrategyPinataAnimalIdGetCaught_meSetSubState);

}  // namespace detip::native::entity
