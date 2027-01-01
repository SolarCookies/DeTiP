// entity_mind_pinata_basic_achievegoal_getstanding, native: what a basic pinata mind does to get standing: the scripts
// its body's flags call for, else a go to state goal with the transition asked for.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_getstanding.h"

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"

namespace detip::native::entity {

namespace {

constexpr int32_t kMaxAttempts = 10;
constexpr uint32_t kFlagNoScripts = 0x1E;  // the pinata body flag that keeps the scripts off

// actorMindGoal_Status_e as this goal reports it: standing already counts as achieved (aborted).
constexpr uint32_t kStatusSucceeded = basic::kStatusAchievedAbort;

}  // namespace

// entityMindPinataBasic_meGetStandingCommon(mind, goal, runtime, flagToScript, numFlagToScripts, transition): done when
// the body stands (actor body flag 50, byte 6 bit 2 of its flags); else the script of the first flag the body has
// (failing after 10 attempts, and not while scripts are off); else a go to state goal with the transition
// (supportPinataActorMindGoalAdd_GoToStateX, inlined).
uint32_t entityMindPinataBasic_meGetStandingCommon(actor::actorMindInst_s* mind, [[maybe_unused]] actor::actorMindGoal_s* goal, actor::actorMindGoal_GetStanding_Runtime_Common_s* runtime, const entityMindPinataBasicFlagToScript_s* flagToScript, int32_t numFlagToScripts, uint32_t transition) {
  entityBodyPinataInst_s* body = basic::MindBody(mind);
  if ((body->pinataBody.actorBody._flag.bitArray.base[6] & 4) != 0) {
    return kStatusSucceeded;
  }
  if (BodyFlag(body, kFlagNoScripts) == 0 && numFlagToScripts > 0) {
    for (int32_t i = 0; i < numFlagToScripts; ++i) {
      const entityMindPinataBasicFlagToScript_s& entry = flagToScript[i];
      if (BodyFlag(body, entry.flag) != 0) {
        ++runtime->attempts;
        if (runtime->attempts > kMaxAttempts) {
          return basic::kStatusFailed;
        }
        actor::actorMindScriptPush(mind, entry.script);
        return basic::kStatusPushedGoals;
      }
    }
  }
  basic::AddGoToStateGoal(mind, transition);
  return basic::kStatusPushedGoals;
}
DETIP_NATIVE(sub_8239AAA0, entityMindPinataBasic_meGetStandingCommon);

}  // namespace detip::native::entity
