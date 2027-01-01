// entity_strategy_pinata_animal_id_pack, native: the Pack strategy: an animal stands while it is packed away.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyIdStand = 1215;
constexpr uint32_t kPropsPacked = 0x4;  // the juice's props: the pack holds the animal

}  // namespace

// entityStrategyPinataAnimalIdPackInit(strategy): the animal's goals replaced by a quick stand (GetStandingQuick).
void entityStrategyPinataAnimalIdPackInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  actor::actorMindGoalListClear(mind);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
}
DETIP_NATIVE(sub_82473690, entityStrategyPinataAnimalIdPackInit);

// entityStrategyPinataAnimalIdPackTick(strategy): unless the juice's props hold it (0x4), the animal tries to stand.
void entityStrategyPinataAnimalIdPackTick(entityStrategyPinataAnimalInst_s* strategy) {
  if ((JuiceOf(Actor(strategy))->props & kPropsPacked) != 0) {
    return;
  }
  entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdStand, &strategy->_selector);
}
DETIP_NATIVE(sub_824736F8, entityStrategyPinataAnimalIdPackTick);

}  // namespace detip::native::entity
