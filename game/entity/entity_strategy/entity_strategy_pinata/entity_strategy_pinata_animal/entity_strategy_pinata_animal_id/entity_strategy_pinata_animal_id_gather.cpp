// entity_strategy_pinata_animal_id_gather, native: the Gather strategy: an animal walks to something and gathers it up
// (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_gather.cpp).

#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kHasFlagsGather = 0x80;  // the juice's runtime flags: the kind gathers

constexpr float kAngleStep = std::bit_cast<float>(0x3EB2B8C2u);    // 0x82161A4C: 20 degrees
constexpr float kRadiusSlack = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kUrgency = 0.5f;                                    // 0x820CC70C
constexpr uint32_t kSectors = 8;

// The flags meFindClose tests the candidates with (0x820DA08C: none).
constexpr scene::scenePinataSearchFlags_s kNoSearchFlags = {0, 0, 0};

// scenePinataSearchFlagsGetPathState as meFindClose's extra test: the candidate's path state.
int32_t PathStateTest(void* context, avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(scene::scenePinataSearchFlagsGetPathState(context, avatar));
}

// meGoDestination(strategy, mind, actor): the animal heads for a free spot around the avatar it gathers, at its reach
// plus the target's radius, searched from a random direction in 20 degree steps; 1 when it found one and set off.
uint32_t meGoDestination(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  app::appScene_s* scene = actor->scene;
  actor::RandomUnit();  // Retail quirk: a random number drawn and never used
  actor::actorBodyInst_s* body = ActorBody(actor);
  float reach = BodyReach(body);
  avatar::avatarInst_s* target = strategy->_now.target;
  if (target != nullptr) {
    ml::mlVec centre;
    float radius = 0.0f;
    avatar::avatarExtentGetBoundingSphereTransformed(target, &centre, &radius);
    reach += radius;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(strategy->_now.target, &pos);
  const float extent = pinataactor::StandSpace(body);
  const astar::aStarSurfaceTable_s* surfaces = &actor->_pathObject.pathObject->aStarInstance->surfaces;
  const float angle = actor::RandomUnit() * ml::kTwoPi - ml::kPi;
  if (support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &pos, angle, kAngleStep, kSectors, reach - kRadiusSlack, reach + kRadiusSlack, 0.0f, extent, nullptr, nullptr, &pos, 0, 1, 0, surfaces, 1) == 0) {
    return 0;
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = kUrgency;
  context.allowClipping = 1;
  meMoveToPosition(&context, &pos);
  return 1;
}
DETIP_NATIVE(sub_8245C8E8, meGoDestination);

}  // namespace

// entityStrategyPinataAnimalIdGatherCanDo(strategy): 1 when the animal gathers (its kind's flag 0x80) and a small
// animal (state size 2) is close, else 0.
float entityStrategyPinataAnimalIdGatherCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kHasFlagsGather) == 0) {
    return 0.0f;
  }
  const int32_t anyClass = 0;
  scene::scenePinataSearchState_s state = {};
  state.size = 2;
  state.residency = 0;
  state.maturity = 1;
  avatar::avatarInst_s* found = scene::meFindClose(actor->scene, actor, nullptr, 1, scene::meMatchPinataClass, &anyClass, &kNoSearchFlags, 0, 0.0f, nullptr, 0, scene::meMatchPinataState, &state, nullptr);
  return found != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8245C6B0, entityStrategyPinataAnimalIdGatherCanDo);

// entityStrategyPinataAnimalIdGatherIntendToDo(strategy): the closest animal whose path state lets it be gathered is
// kept as the next target; 1 when there is one, else 0. The distance the search writes is not used.
float entityStrategyPinataAnimalIdGatherIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t anyClass = 0;
  float distance = 0.0f;
  avatar::avatarInst_s* found = scene::meFindClose(actor->scene, actor, nullptr, 1, scene::meMatchPinataClass, &anyClass, &kNoSearchFlags, 0, 0.0f, &distance, 1, PathStateTest, nullptr, nullptr);
  strategy->_next.target = found;
  return found != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8245C788, entityStrategyPinataAnimalIdGatherIntendToDo);

// entityStrategyPinataAnimalIdGatherInit(strategy): the animal sets off; with nowhere to go it does something else.
void entityStrategyPinataAnimalIdGatherInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (meGoDestination(strategy, ActorMind(actor), actor) == 0) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_8245C840, entityStrategyPinataAnimalIdGatherInit);

// entityStrategyPinataAnimalIdGatherTick(strategy): once the move is over the gathered avatar is removed from the
// scene and the animal does something else.
void entityStrategyPinataAnimalIdGatherTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  avatar::avatarInst_s* gathered = strategy->_now.target;
  if (gathered != nullptr) {
    scene::sceneAvatarRemoveInstX(gathered);
    strategy->_now.target = nullptr;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8245C888, entityStrategyPinataAnimalIdGatherTick);

}  // namespace detip::native::entity
