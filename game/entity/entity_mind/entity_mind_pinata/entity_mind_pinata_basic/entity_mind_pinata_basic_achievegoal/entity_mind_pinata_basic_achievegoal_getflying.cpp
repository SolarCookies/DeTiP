// entity_mind_pinata_basic_achievegoal_getflying, native: what a basic pinata mind does to get flying: the scripts its
// body's flags call for, else a take off goal.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_getflying.h"

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"

namespace detip::native::entity {

namespace {

constexpr int32_t kMaxAttempts = 10;
constexpr uint32_t kFlagFlying = 0x12;  // the pinata body flag of a flying body

// actorMindGoal_Status_e as this goal reports it: flying already counts as achieved (aborted).
constexpr uint32_t kStatusSucceeded = basic::kStatusAchievedAbort;

}  // namespace

// entityMindPinataBasic_meGetFlyingCommon(mind, goal, runtime, flagToScript, numFlagToScripts, quick): done when the
// body flies; else the script of the first flag the body has (failing after 10 attempts); else a take off goal (quick
// or not) once. The original reads the file's own table whatever flagToScript and numFlagToScripts say.
uint32_t entityMindPinataBasic_meGetFlyingCommon(actor::actorMindInst_s* mind, [[maybe_unused]] actor::actorMindGoal_s* goal, actor::actorMindGoal_GetFlying_Runtime_s* runtime, [[maybe_unused]] const entityMindPinataBasicFlagToScript_s* flagToScript, [[maybe_unused]] int32_t numFlagToScripts, uint32_t quick) {
  entityBodyPinataInst_s* body = basic::MindBody(mind);
  if (BodyFlag(body, kFlagFlying) != 0) {
    return kStatusSucceeded;
  }
  for (const entityMindPinataBasicFlagToScript_s& entry : kFlyingFlagToScripts) {
    if (BodyFlag(body, entry.flag) != 0) {
      actor::actorMindScriptPush(mind, entry.script);
      ++runtime->attempts;
      return runtime->attempts <= kMaxAttempts ? basic::kStatusPushedGoals : basic::kStatusFailed;
    }
  }
  if (runtime->addedTakeOffGoal != 0) {
    return basic::kStatusFailed;
  }
  // supportPinataActorMindGoalAdd_TakeOffX, inlined
  auto* takeOff = basic::GoalAs<actor::actorMindGoal_TakeOff_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_TakeOff));
  takeOff->extra.getFlyingQuick = quick;
  runtime->addedTakeOffGoal = 1;
  return basic::kStatusPushedGoals;
}
DETIP_NATIVE(sub_8239A9C0, entityMindPinataBasic_meGetFlyingCommon);

}  // namespace detip::native::entity
