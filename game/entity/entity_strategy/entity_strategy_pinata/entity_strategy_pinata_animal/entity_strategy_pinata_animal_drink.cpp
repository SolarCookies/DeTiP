// entity_strategy_pinata_animal_drink, native: a pinata animal drinking: the drink source it uses or means to use,
// walking to it, and the splash a drink makes.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_eat.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using scene::scenePinataFoodSource_s;

namespace {

// The drink's modes.
constexpr uint32_t kModeStand = 1;
constexpr uint32_t kModeClaim = 2;     // walking to the source
constexpr uint32_t kModeApproach = 3;  // the last steps to a safe spot at it, then the drink
constexpr uint32_t kModeDrink = 4;
constexpr uint32_t kModeDone = 5;

// The pinata body flag bytes the drink reads (their guest offset less 0x410).
constexpr uint32_t kFlagResident = 13;     // +1053
constexpr uint32_t kFlagThirstEvent = 41;  // +1081 the body asked for a happy thirst event
constexpr uint32_t kFlagTired = 80;        // +1120
constexpr uint32_t kFlagInGarden = 99;     // +1139

constexpr float kFirstSplash = 0.01f;      // 0x820E62A4
constexpr float kSplashInterval = 0.6f;    // 0x820CC430
constexpr float kFrontFactor = 1.4f;       // 0x8212D028
constexpr float kNearFactor = 1.5f;        // 0x820F5AA8
constexpr float kClaimDistance = 0.7f;     // 0x8204E438
constexpr float kClaimRange = 1.5f;        // 0x820F5AA8
constexpr float kSplashAhead = 0.25f;      // 0x8212F904
constexpr float kWaterHeight = -2.95f;     // 0x821611F0
constexpr double kSplashSize = 0.05;       // 0x82161350

constexpr int32_t kTagPlainObject = 1;      // supportPinataTag: a plain object, never walked to
constexpr int32_t kTagClassAnyKind = 46;    // the class always walked to
constexpr int32_t kClassTypeSurface = 2;    // a class of kind 2 is not walked to
constexpr uint32_t kTargetTypeWater = 3;    // a target of this state is drunk from near, in the water

constexpr uint32_t kHappyEventThirst = 16;
constexpr uint32_t kHappyEventOwnValue = 32000;

// The animal's scale for drinking: its model's scale (+0x250) times its model's first volume record's value at the
// cylinder's axis (+36, modelFirst) or radius (+16) times its own scale (+0xB8), made positive; 0 without a model.
float DrinkScale(avatar::avatarInst_s* actor, bool axis) {
  const db::dbModel_s* model = actor->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* volume = model->runtime->unit5;
    if (volume != nullptr) {
      const float scale = actor->_model.scale.z;
      if (axis) {
        return std::fabs(scale * volume->boundingCylinderRadius * actor->scale.z);
      }
      return std::fabs(scale * actor->scale.z * volume->boundingSphereRadius);
    }
  }
  return 0.0f;
}

// The food source's use count (5 bits at 0x0F800000 of its flags) goes one up.
void FoodSourceAddUse(scenePinataFoodSource_s* food) {
  const uint32_t bits = food->flags;
  food->flags = (bits & ~scene::kFoodSourceRefCount) | ((bits + (1u << scene::kFoodSourceRefCountShift)) & scene::kFoodSourceRefCount);
}

void SetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  entityStrategyPinataAnimalDrink_meSetMode(strategy, mode);
}

// A timer run down by the actor's step, never below 0 (a NaN stays): the time left.
float RunDown(float& timer, avatar::avatarInst_s* actor) {
  const float left = timer - actor->_timer.secs;
  timer = -left >= 0.0f ? 0.0f : left;
  return timer;
}

// The animal's own stats through its juice pointer (+120), null without them.
const stats::statsCommon_s* OwnerStats(avatar::avatarInst_s* actor) {
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

}  // namespace

// entityStrategyPinataAnimalDrink_meClaimDrink(strategy): the animal walks to its drink source: to the front of its
// target when the source sits on an avatar that is not a plain object (tag 1) or a class of kind 2, else to the
// source's position at a distance its size gives. 1 when the move started.
int32_t entityStrategyPinataAnimalDrink_meClaimDrink(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t state = actor->_pinata.tagClass;
  uint32_t flag = 1;
  if (state == 0 || state == 2) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (body != nullptr && pinataactor::PinataBodyOf(body)->flags[kFlagTired] == 0) {
      flag = 0;
    }
  }
  scenePinataFoodSource_s* source = strategy->_drink.foodSource;
  const ml::mlVec pos = source->partition.cylinder.base;
  bool toOwner = false;
  if ((source->flags & scene::kFoodSourceTagIsOnAvatar) != 0 && source->avatar != nullptr && source->avatar->_pinata.tag != kTagPlainObject) {
    avatar::avatarInst_s* owner = (source->flags & scene::kFoodSourceTagIsOnAvatar) != 0 ? source->avatar.get() : nullptr;
    const int32_t tag = owner != nullptr ? owner->_pinata.tag : kTagPlainObject;
    const int32_t kind = support::supportPinataTagClassify(tag);
    toOwner = kind == kTagClassAnyKind || support::supportPinataTagClassObjType(static_cast<uint32_t>(kind)) != kClassTypeSurface;
  }
  int32_t result;
  if (toOwner) {
    result = support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, strategy->_drink.target, 1, 0, flag, &strategy->_drink.hasToMoveToTarget);
  } else {
    const float size = DrinkScale(actor, true);
    result = support::supportPinataActorStrategyMoveToFrontOfTargetPos(strategy, &pos, flag, &strategy->_drink.hasToMoveToTarget, size * kClaimDistance, size * kClaimRange);
    strategy->_drink.hasToMoveToTarget = 1;
  }
  return result != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82438770, entityStrategyPinataAnimalDrink_meClaimDrink);

// entityStrategyPinataAnimalDrinkSetFoodSource(strategy, food): the source drunk from becomes food (its use counted;
// the reference to the old one closed).
void entityStrategyPinataAnimalDrinkSetFoodSource(entityStrategyPinataAnimalInst_s* strategy, scenePinataFoodSource_s* food) {
  scenePinataFoodSource_s* old = strategy->_drink.foodSource;
  if (old != nullptr) {
    scene::scenePinataFoodSourceCloseRef(old);
  }
  if (food != nullptr) {
    FoodSourceAddUse(food);
    strategy->_drink.foodSource = food;
  } else {
    strategy->_drink.foodSource = nullptr;
  }
}
DETIP_NATIVE(sub_82438BB8, entityStrategyPinataAnimalDrinkSetFoodSource);

// entityStrategyPinataAnimalDrinkSetIntendedFoodSource(strategy, food): the source the animal means to drink from
// becomes food (its use counted; the reference to the old one closed).
void entityStrategyPinataAnimalDrinkSetIntendedFoodSource(entityStrategyPinataAnimalInst_s* strategy, scenePinataFoodSource_s* food) {
  scenePinataFoodSource_s* old = strategy->_drink.intendedFoodSource;
  if (old != nullptr) {
    scene::scenePinataFoodSourceCloseRef(old);
  }
  strategy->_drink.intendedFoodSource = food;
  if (food != nullptr) {
    FoodSourceAddUse(food);
  }
}
DETIP_NATIVE(sub_82438C28, entityStrategyPinataAnimalDrinkSetIntendedFoodSource);

// meCreateSplash(actor, inWater): a water splash in front of the animal's mouth, a quarter of its size ahead (at the
// water's height, -2.95, when it stands in water), sized by the animal; told to the other boxes when the animal is
// this box's. The original returns nothing; the pinata actor module's declaration takes a word, 0 here.
uint32_t meCreateSplash(avatar::avatarInst_s* actor, uint32_t inWater) {
  ml::mlVec pos;
  support::supportPinataAvatarEatGetMouthWp(actor, &pos);
  const float size = DrinkScale(actor, false);
  ml::mlVec direction;
  avatar::avatarRotGetDirectionVector(actor, &direction);
  const float ahead = size * kSplashAhead;
  pos += direction * ahead;
  if (inWater != 0) {
    pos.y = kWaterHeight;
  }
  app::appScene_s* scene = actor->scene;
  if (scene != nullptr) {
    scene::scenePinataEffectCreateWaterSplash(scene, &pos, static_cast<float>(static_cast<double>(size) * kSplashSize));
  }
  if (pinataactor::IsLocal(actor)) {
    pinataactor::pinataactorNetSyncSendSplash(actor, inWater);
  }
  return 0;
}
DETIP_NATIVE(sub_82438F68, meCreateSplash);

// entityStrategyPinataAnimalDrink_Serialise(stream, drink): the Drink strategy's state (28 bytes on the guest):
// foodSource, intendedFoodSource, mode, target, hasToMoveToTarget, wasDirected, splashTimer.
int32_t entityStrategyPinataAnimalDrink_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDrink_s* drink) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalDrink_s));
  serialise::RWPointer(stream, &drink->foodSource, "foodSource");
  serialise::RWPointer(stream, &drink->intendedFoodSource, "intendedFoodSource");
  serialise::RWInt(stream, &drink->mode, "mode");
  serialise::RWPointer(stream, &drink->target, "target");
  serialise::RWBool(stream, &drink->hasToMoveToTarget, "hasToMoveToTarget");
  serialise::RWBool(stream, &drink->wasDirected, "wasDirected");
  serialise::RWFloat(stream, &drink->splashTimer, "splashTimer");
  return 1;
}
DETIP_NATIVE(sub_824390B8, entityStrategyPinataAnimalDrink_Serialise);

// entityStrategyPinataAnimalDrinkTick(strategy, result): the drink goes on. A source no longer edible where it is, or
// no target, ends it (5). 1 stands and then claims the source (2); 2 walks there (3 on arriving, the goals cleared and
// 5 when the walk fails); 3 starts drinking (4) once the goals ran out; 4 splashes every 0.6 seconds and ends when its
// time is up or the goals ran out (5 when the source stopped being edible). *result starts at 1 and gets the walk's
// result. 1 once the drink is over, else 0.
int32_t entityStrategyPinataAnimalDrinkTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* result) {
  avatar::avatarInst_s* actor = Actor(strategy);
  *result = 1;
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenePinataFoodSource_s* source = strategy->_drink.foodSource;
  if (source != nullptr) {
    const uint32_t flags = source->flags;
    if ((flags & scene::kFoodSourceExists) == 0 || (flags & scene::kFoodSourceValid) == 0 || (flags & scene::kFoodSourceEnabled) == 0) {
      SetMode(strategy, kModeDone);
    }
  }
  if (strategy->_drink.target == nullptr) {
    SetMode(strategy, kModeDone);
  }
  switch (static_cast<uint32_t>(strategy->_drink.mode)) {
    case kModeStand:
      if (GoalListEmpty(mind)) {
        SetMode(strategy, strategy->_drink.foodSource == nullptr ? kModeDone : kModeClaim);
      }
      return 0;
    case kModeClaim: {
      const int32_t finished = entityStrategyPinataAnimalMoveTickX(strategy, result);
      const uint32_t succeeded = *result;
      if (finished != 0 && succeeded != 0) {
        SetMode(strategy, kModeApproach);
        return 0;
      }
      if (finished == 0 && succeeded != 0) {
        return 0;
      }
      actor::actorMindGoalListClear(mind);
      SetMode(strategy, kModeDone);
      return 0;
    }
    case kModeApproach:
      if (GoalListEmpty(mind)) {
        SetMode(strategy, kModeDrink);
        strategy->_drink.splashTimer = kFirstSplash;
      }
      return 0;
    case kModeDrink:
      // The timers are tested as words, so -0 runs down as well.
      if (std::bit_cast<uint32_t>(strategy->_drink.splashTimer) != 0 && RunDown(strategy->_drink.splashTimer, actor) == 0.0f) {
        meCreateSplash(actor, strategy->_drink.target->_pinata.tagClass == kTargetTypeWater ? 1 : 0);
        strategy->_drink.splashTimer = kSplashInterval;
      }
      if (std::bit_cast<uint32_t>(strategy->generalTimer) != 0 && RunDown(strategy->generalTimer, actor) == 0.0f) {
        return 1;
      }
      if (GoalListEmpty(mind)) {
        return 1;
      }
      if ((strategy->_drink.foodSource->flags & scene::kFoodSourceEnabled) == 0) {
        SetMode(strategy, kModeDone);
      }
      return 0;
    case kModeDone:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82438930, entityStrategyPinataAnimalDrinkTick);

// entityStrategyPinataAnimalDrink_meSetMode(strategy, mode): 1 stands; 2 claims the source (3 when the move needs no
// walk, 5 when it fails); 3 finds a safe spot at the source (in front of it, or near it when the target is of type 3),
// notes a happy thirst event (16) when the body asked for one, and drinks there for the owner's time: the animal turns
// to the source and plays the drink transition (5 without a spot); 4 waits until it stands; 5 lets go of the source.
// Always 1.
int32_t entityStrategyPinataAnimalDrink_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  pinataactor::pinataactorBodyInst_s* pinataBody = pinataactor::PinataBodyOf(body);
  strategy->_drink.mode = static_cast<int32_t>(mode);
  switch (mode) {
    case kModeStand:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return 1;
    case kModeClaim:
      if (entityStrategyPinataAnimalDrink_meClaimDrink(strategy) == 0) {
        SetMode(strategy, kModeDone);
      } else if (strategy->_drink.hasToMoveToTarget == 0) {
        SetMode(strategy, kModeApproach);
      }
      return 1;
    case kModeApproach: {
      ml::mlVec pos = strategy->_drink.foodSource->partition.cylinder.base;
      uint32_t a = 1;
      uint32_t b = 0;
      if (pinataBody->flags[kFlagResident] != 0 && pinataactor::PinataBodyOf(ActorBody(actor))->flags[kFlagInGarden] == 0) {
        b = 3;
        a = 0;
      }
      avatar::avatarInst_s* target = strategy->_drink.target;
      const float size = body->actor->scale.z * body->radius;
      int32_t found;
      if (target->_pinata.tagClass != kTargetTypeWater) {
        // The original leaves r7 as it was and passes a in r8 as well; the search reads neither.
        found = support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, nullptr, target, a, b, 0.0f, size * kFrontFactor);
      } else {
        found = support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &pos, &pos, a, b, 1, 0, 0.0f, size * kNearFactor);
      }
      if (pinataBody->flags[kFlagThirstEvent] != 0) {
        pinataBody->flags[kFlagThirstEvent] = 0;
        entityBodyPinataInst_s* entityBody = &reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->pinataBody;
        entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), &entityBody->_happyMeter, kHappyEventThirst, kHappyEventOwnValue);
      }
      if (found == 0) {
        SetMode(strategy, kModeDone);
        return 1;
      }
      strategy->generalTimer = stats::statsCommonGetDrinkTime(OwnerStats(actor));
      pinataactor::pinataactorBodyInst_s* drinkBody = pinataactor::PinataBodyOf(ActorBody(actor));
      mind->destinationPositionStack[mind->destinationPositionIndex] = pos;
      drinkBody->targetPosition = pos;
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &strategy->_drink.foodSource->partition.cylinder.base, 0);
      AddTransitionGoal(mind, kTransitionDrink);
      return 1;
    }
    case kModeDrink:
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return 1;
    case kModeDone: {
      scenePinataFoodSource_s* source = strategy->_drink.foodSource;
      if (source != nullptr) {
        scene::scenePinataFoodSourceCloseRef(source);
        strategy->_drink.foodSource = nullptr;
      }
      return 1;
    }
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_82438C90, entityStrategyPinataAnimalDrink_meSetMode);

}  // namespace detip::native::entity
