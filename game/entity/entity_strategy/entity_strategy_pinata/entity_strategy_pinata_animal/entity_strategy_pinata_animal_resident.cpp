// entity_strategy_pinata_animal_resident, native: whether a visiting animal can become a resident of the garden.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodyFlagTired = 13;           // body +1053 (pinataactorBodyInst_s.flags)
constexpr uint32_t kMsgCanBecomeResident = 477;   // +4 set to 1, cleared by an animal that cannot
constexpr int32_t kStrategyIdBecomeResident = 1096;
constexpr uint32_t kGardenRegionGarden = 3;

// The requirements of becoming resident (index 5 of the tag's requirements unit, its just for fun one at +104).
constexpr uint32_t kRequirementResident = 5;

struct entityStrategyMsgCanBecomeResident_s {
  obj::objMsg_s header;
  int32_t answer;
};

}  // namespace

// entityStrategyPinataAnimalResidentCanBecomeResident(strategy, force): 1 for an animal no player owns, of a garden
// tag, not tired, that agrees (message 477), standing in the garden and meeting its resident requirements (the just
// for fun ones when that mode is on and they exist). Unless forced, an animal already becoming resident cannot.
int32_t entityStrategyPinataAnimalResidentCanBecomeResident(entityStrategyPinataAnimalInst_s* strategy, int32_t force) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinatajuice::pinatajuiceInst_s* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(actor->_teamData));
  garden::gardenMain_s* garden = juice->garden;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const obj::gameIdComplete_s& id = actor::AsObj(actor)->_id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
    return 0;
  }
  if (support::supportPinataTagClassify(actor->_pinata.tag) != 0) {
    return 0;
  }
  if (reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(ActorBody(actor))->flags[kBodyFlagTired] != 0) {
    return 0;
  }
  entityStrategyMsgCanBecomeResident_s msg;
  obj::objMsgInit(&msg.header, kMsgCanBecomeResident);
  msg.answer = 1;
  actor::SendMsg(actor, &msg.header);
  if (msg.answer == 0) {
    return 0;
  }
  if (force == 0 && static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdBecomeResident) {
    return 0;
  }
  if (garden::gardenRegionContainsPositionMutuallyExclusive(garden, kGardenRegionGarden, &pos) == 0) {
    return 0;
  }
  const requirements::requirementsManagerUnit_s* unit = juice->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = nullptr;
  if (unit != nullptr) {
    requirement = player::playerInstGetJustForFunFlag() != 0 ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->justForFun5) : nullptr;
    if (requirement == nullptr) {
      requirement = unit->requirements[kRequirementResident];
    }
  }
  return requirements::requirementsMet(juice->garden, requirement, nullptr, 0, actor, nullptr) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824AFD70, entityStrategyPinataAnimalResidentCanBecomeResident);

}  // namespace detip::native::entity
