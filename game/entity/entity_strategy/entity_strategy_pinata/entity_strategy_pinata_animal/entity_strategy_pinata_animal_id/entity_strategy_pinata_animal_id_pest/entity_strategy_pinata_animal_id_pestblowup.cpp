// entity_strategy_pinata_animal_id_pestblowup, native: the PestBlowUp strategy: a pest lights its fuse and explodes,
// scattering items.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr uint32_t kStrategyPestBlowUp = 1152;
constexpr uint32_t kStateExplode = 49;
constexpr uint32_t kStateLightFuse = 151;

// The two item tags the explosion scatters.
constexpr int32_t kItemTagA = 1355;
constexpr int32_t kItemTagB = 1374;

// entityStrategyPinataAnimalIdPestBlowUp_meSetSubState(strategy, state): the fuse plays the time bomb transition; the
// explosion scatters the parameters' count of items of the two tags and rebuilds the pest.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const auto* params = reinterpret_cast<const PestBlowUpParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyPestBlowUp));
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateExplode) {
    const uint32_t count = params->itemCount;
    const int32_t tagA = kItemTagA;
    const int32_t tagB = kItemTagB;
    ds::dsList2_s tags;
    ds::dsList2ConstructX(&tags, sizeof(int32_t), 1, 0);
    ds::dsList2InsertAndSetBlock(&tags, &tagA);
    ds::dsList2InsertAndSetBlock(&tags, &tagB);
    // The original also loads 0.8 and 1.4 into f1 and f2, which meCreateItemsInsideAvatar does not read.
    support::meCreateItemsInsideAvatar(actor, 0, 0, &tags, count);
    ds::dsList2Destruct(&tags);
    support::supportPinataActorExplodeAndReconstruct(actor);
  } else if (state == kStateLightFuse) {
    AddTransitionThenStand(mind, kTransitionTimeBomb);
  }
}
DETIP_NATIVE(sub_824761A8, meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdPestBlowUpInit(strategy): lights the fuse.
void entityStrategyPinataAnimalIdPestBlowUpInit(entityStrategyPinataAnimalInst_s* strategy) {
  meSetSubState(strategy, kStateLightFuse);
}
DETIP_NATIVE(sub_82476170, entityStrategyPinataAnimalIdPestBlowUpInit);

// entityStrategyPinataAnimalIdPestBlowUpTick(strategy): once the fuse goals are done, explode.
void entityStrategyPinataAnimalIdPestBlowUpTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != static_cast<int32_t>(kStateLightFuse)) {
    return;
  }
  if (!GoalListEmpty(Mind(strategy))) {
    return;
  }
  meSetSubState(strategy, kStateExplode);
}
DETIP_NATIVE(sub_82476178, entityStrategyPinataAnimalIdPestBlowUpTick);

}  // namespace detip::native::entity
