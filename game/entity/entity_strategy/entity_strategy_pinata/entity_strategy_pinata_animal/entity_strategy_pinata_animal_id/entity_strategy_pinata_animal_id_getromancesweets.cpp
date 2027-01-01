// entity_strategy_pinata_animal_id_getromancesweets, native: the GetRomanceSweets strategy: an animal fetches romance
// sweets (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_getromancesweets.cpp).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdGetRomanceSweets = 1106;
constexpr int32_t kSubStateFetch = 34;
constexpr int32_t kTagStatsFetcher = 97;     // marks the player stat as it fetches
constexpr uint32_t kStatRomanceSweets = 9101;
constexpr float kSecondsPerMinute = 60.0f;  // 0x821611C0

}  // namespace

// entityStrategyPinataAnimalIdGetRomanceSweetsInit(strategy): the animal stands and coughs up the sweets, then waits
// until it stands again; the strategy stays blocked for its parameters' minutes.
void entityStrategyPinataAnimalIdGetRomanceSweetsInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  const auto* params = reinterpret_cast<const GetRomanceSweetsParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGetRomanceSweets));
  strategy->subState = kSubStateFetch;
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionCoughUp);
  BlockForTime(strategy, kStrategyIdGetRomanceSweets, params->blockMinutes * kSecondsPerMinute);
}
DETIP_NATIVE(sub_8245DE00, entityStrategyPinataAnimalIdGetRomanceSweetsInit);

// entityStrategyPinataAnimalIdGetRomanceSweetsTick(strategy): once the fetch (sub state 34) is done the animal does
// something else; tag 97 marks the player stat 9101 first.
void entityStrategyPinataAnimalIdGetRomanceSweetsTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != kSubStateFetch) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  if (!GoalListEmpty(ActorMind(actor))) {
    return;
  }
  if (actor->_pinata.tag == kTagStatsFetcher) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatRomanceSweets, 1);
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8245DEB8, entityStrategyPinataAnimalIdGetRomanceSweetsTick);

}  // namespace detip::native::entity
