// entity_actor_fields, native only: see entity_actor_fields.h.

#include "game/entity/entity_actor_fields.h"

#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kEvolveTypeBurnt = 15;
constexpr int32_t kStrategyIdEvolve = 1093;

}  // namespace

int32_t entityActorGetStrategyId(const avatar::avatarInst_s* actor) {
  return static_cast<int32_t>(actor::ActorOf(actor)->strategy->strategyId);
}

uint8_t entityActorGetBodyFlag(avatar::avatarInst_s* actor, uint32_t flag) {
  return reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(actor)->body.get())->flags[flag];
}

const uint8_t* entityActorGetWantResident(avatar::avatarInst_s* actor) {
  const actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  if (body == nullptr) {
    return nullptr;
  }
  return &reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(body)->flags[pinataactor::kFlagWantResident];
}

uint32_t entityActorGetCanMate(const avatar::avatarInst_s* actor) {
  return pinataactor::PinataActorOf(actor)->canMate;
}

void entityActorQueueBurntEvolve(avatar::avatarInst_s* actor) {
  pinataactor::PinataActorOf(actor)->canEvolveType = kEvolveTypeBurnt;
  auto* strategy = reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(actor)->strategy.get());
  strategy->_selector.priorityNextStrategy = kStrategyIdEvolve;
}

}  // namespace detip::native::entity
