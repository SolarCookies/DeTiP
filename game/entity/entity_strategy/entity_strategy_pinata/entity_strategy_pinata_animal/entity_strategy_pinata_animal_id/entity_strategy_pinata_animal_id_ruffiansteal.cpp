// entity_strategy_pinata_animal_id_ruffiansteal, native: the ruffian strategy that steals from the garden: it picks a
// target, heads for it, knocks it about and sucks up the sweets that fall out (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_ruffiansteal.cpp).

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_spline.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kTagRuffianBoss = 403;
constexpr int32_t kGardenRegionGarden = 3;
constexpr uint32_t kStrategyIdRuffianSteal = 1197;
constexpr int32_t kStrategyIdCowerFromRuffian = 1131;

constexpr uint32_t kBodyTrampling = 1114;  // body flag byte
constexpr uint32_t kMoveSneak = 16;        // the sneak move mask
constexpr uint32_t kLocatorMouth = 5;      // the locator the sweets are sucked in to

constexpr int32_t kTagFlowerTarget = 871;
constexpr int32_t kTagUnbreakableTarget = 757;
constexpr int32_t kTypeSweet = 21;
constexpr int32_t kTypeCoin = 35;

constexpr uint32_t kPropertyBeingStolen = 0x00100000;  // the target's juice properties: a ruffian is stealing from it

// The sub states.
constexpr int32_t kStateApproach = 3;
constexpr int32_t kStateKill = 8;
constexpr int32_t kStateGoOn = 21;
constexpr int32_t kStateFindSweets = 31;
constexpr int32_t kStateGiveUp = 43;
constexpr int32_t kStateCollect = 46;
constexpr int32_t kStateBreak = 49;
constexpr int32_t kStateSneak = 59;
constexpr int32_t kStateScareTarget = 100;
constexpr int32_t kStateSneakStep = 111;
constexpr int32_t kStateSneakWait = 151;

// The body events of message 11 (the kind of its action).
constexpr uint16_t kEventHit = 77;
constexpr uint16_t kEventLaugh = 91;
constexpr uint16_t kEventScared = 92;

constexpr uint32_t kMsgAction = 11;
constexpr uint32_t kMsgYoinkA = 160;
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;
constexpr uint32_t kMsgTargetQuery = 577;  // +4 the target asked about, +8 cleared when it is the ruffian's animal target
constexpr uint32_t kMsgIsBusy = 624;       // +4 the answer

constexpr float kTurnSeconds = 5.0f;          // 0x820E6E90
constexpr float kSneakUrgency = 0.5f;         // 0x820CC70C
constexpr float kAimUrgency = 1.5f;           // 0x820F5AA8
// The parts a broken target bursts into: the callout, speed, gravity and spin of the explosion.
constexpr uint32_t kPartsCallout = 21;
constexpr float kPartsSpeed = 0.7f;    // 0x8204E438 (0x3F333333)
constexpr float kPartsGravity = 0.2f;  // 0x820C92DC (0x3E4CCCCD)
constexpr float kPartsSpin = 0.3f;     // 0x8210AA10 (0x3E99999A)

// The classes the target searches look through (0x820DA098).
constexpr scene::scenePinataSearchFlags_s kTargetSearch = {0x800, 4, 0};

// The sweet search: unowned (2048) in the garden, any tag of any class.
constexpr scene::scenePinataSearchFlags_s kSweetSearch = {2048, 4, 0};

// objMsg_e 577: whether the avatar asked about is the ruffian's animal target (+8 cleared when it is).
struct MsgTargetQuery_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> target;  // +0x04
  uint32_t answer;                   // +0x08
};

// objMsg_e 624: whether the ruffian is busy (+4 the answer).
struct MsgIsBusy_s {
  obj::objMsg_s header;
  uint32_t answer;  // +0x04
};

const RuffianStealParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const RuffianStealParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdRuffianSteal));
}

avatar::avatarInst_s* Target(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_pickFight.target;
}

ml::mlVec AvatarPos(const avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return pos;
}

// A pinata body's flag byte by its guest offset (the flags start at body +1040).
uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return pinataactor::PinataBodyOf(body)->flags[offset - 1040];
}

// The sweets to collect, and where each one started, as the lists hold them.
Ptr<avatar::avatarInst_s>* SweetsBegin(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<Ptr<avatar::avatarInst_s>*>(strategy->_steal.sweetsToCollect.base.get());
}

Ptr<avatar::avatarInst_s>* SweetsEnd(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<Ptr<avatar::avatarInst_s>*>(strategy->_steal.sweetsToCollect.top.get());
}

ml::mlVec* StartsBegin(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<ml::mlVec*>(strategy->_steal.sweetsStartPos.base.get());
}

// The radius of an avatar's first volume by its scales (its model's and its own, z), or 0 without one; the ruffian
// works its own out in the other order.
float ShapeRadius(const avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr || static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5 == nullptr) {
    return 0.0f;
  }
  const db::dbExtent_s* shape = static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5;
  return std::fabs((avatar->_model.scale.z * avatar->scale.z) * shape->boundingSphereRadius);
}

float OwnShapeRadius(const avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr || static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5 == nullptr) {
    return 0.0f;
  }
  const db::dbExtent_s* shape = static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5;
  return std::fabs((shape->boundingSphereRadius * avatar->_model.scale.z) * avatar->scale.z);
}

// An avatar taken out of the scene: from its parent unless it waits in the delete list, then its instance removed.
void RemoveFromScene(avatar::avatarInst_s* avatar) {
  if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
  }
  scene::meRemoveInst(avatar);
}

// A turn to face pos within 5 (goal 83), then the pop state transition (retail names
// supportPinataActorStateTransition_PopState here); the turn's data written after the transition is added, as the
// original does.
void TurnAndPopState(actor::actorMindInst_s* mind, const ml::mlVec& pos) {
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  turn->extra.tolerance = kTurnSeconds;
  turn->extra.targetPosition = pos;
}

// The juice property "being stolen from" cleared on an avatar's juice, the hosting box telling the others.
void ClearBeingStolen(pinatajuice::pinatajuiceInst_s* juice) {
  const uint32_t properties = juice->props;
  const uint32_t cleared = properties & ~kPropertyBeingStolen;
  if (cleared == properties) {
    return;
  }
  juice->props = cleared;
  if (live::liveSessionInstIsHosting(0) != 0) {
    pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, cleared);
  }
}

// The target marked as being stolen from (set) or not, the hosting box telling the others. Retail quirk: marking reads
// the target's juice without a null test and only sends when the juice's avatar is in a scene; clearing tests the juice
// and sends whatever its avatar.
void MarkTargetStolenFrom(entityStrategyPinataAnimalInst_s* strategy, bool stolen) {
  avatar::avatarInst_s* target = Target(strategy);
  if (target == nullptr) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(target);
  if (!stolen && juice == nullptr) {
    return;
  }
  const uint32_t properties = juice->props;
  const uint32_t marked = stolen ? (properties | kPropertyBeingStolen) : (properties & ~kPropertyBeingStolen);
  if (marked == properties) {
    return;
  }
  juice->props = marked;
  if (live::liveSessionInstIsHosting(0) == 0) {
    return;
  }
  avatar::avatarInst_s* owner = juice->avatar;
  if (stolen && owner->scene == nullptr) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendProperty(owner, marked);
}

// meCheckSweet(search, avatar): whether the avatar is a sweet or a coin (the sweet search's extra test).
int32_t meCheckSweet([[maybe_unused]] void* search, avatar::avatarInst_s* avatar) {
  const int32_t type = static_cast<int32_t>(avatar->_pinata.tagClass);
  return (type == kTypeSweet || type == kTypeCoin) ? 1 : 0;
}
DETIP_NATIVE(sub_8248FDA8, meCheckSweet);

// meAimForMidPointToTarget(strategy): the ruffian sneaks (move mask 16, urgency 0.5, not decelerating) to the point a
// share of the way to its target, one over the sneak steps left plus 2.
void meAimForMidPointToTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec spot = AvatarPos(Target(strategy));
  const ml::mlVec here = AvatarPos(actor);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = kMoveSneak;
  context.urgency = kSneakUrgency;
  context.decel = 0;
  const int32_t steps = strategy->_steal.sneaksToDo + 2;
  const float share = 1.0f / static_cast<float>(steps);
  spot = (spot - here) * share + here;
  meMoveToPosition(&context, &spot);
}
DETIP_NATIVE(sub_8248F5F8, meAimForMidPointToTarget);

// mePrepareToCollectSweets(strategy): the sweets to collect are ignored in the ruffian's deflection, and where it
// sucks them in (its mouth locator, 5, on its posed model) and the scene's tick noted. The original inlines
// glModelGetPose (and reads through a null view when the scene workspace has none).
void mePrepareToCollectSweets(entityStrategyPinataAnimalInst_s* strategy) {
  Ptr<const db::dbLocatorUnit_s> mouth = nullptr;
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  if (strategy->_steal.sweetsToCollect.listSize != 0) {
    Ptr<avatar::avatarInst_s>* end = SweetsEnd(strategy);
    for (Ptr<avatar::avatarInst_s>* entry = SweetsBegin(strategy); entry < end; ++entry) {
      avatar::avatarDeflectAddIgnoreAvatar(actor, *entry);
    }
  }
  const db::dbLocator_s* locators = actor->_model.locators;
  if (locators != nullptr) {
    db::dbLocatorGetNextUnitWithId(locators, &mouth, kLocatorMouth);
  }
  model::modelInst_s* draw = actor->_model.draw;
  const anim::animPose_s* pose = draw != nullptr ? gl::glModelGetPose(draw) : nullptr;
  ml::mlVec pos;
  db::dbLocatorGetPosition(mouth, &actor->_mtx.basis, pose, &pos);
  strategy->_steal.mouthPos = pos;
  strategy->_steal.suckStartTick = static_cast<int32_t>(app::appSceneGetElapsedTicks(scene));
}
DETIP_NATIVE(sub_8248FB30, mePrepareToCollectSweets);

// meKillPinata(strategy): the target broken. An animal explodes and is rebuilt; anything else bursts into parts (when
// its model has them) and leaves the scene, and the target is forgotten. Either way the ruffian dances. The parts'
// parameters are a native allocation where the original keeps them on its stack; the accessors name the fields as
// support_pinata_actor_pending.h does (count, callout, speed, spread, gravity, spin and the model scale of
// entityAvatarFxExplodePartsParams_s, whose header cannot be included beside the actor pending headers yet).
void meKillPinata(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = Target(strategy);
  actor::actorMindInst_s* mind = Mind(strategy);
  if (target->_pinata.tagClass == 0) {
    support::supportPinataActorExplodeAndReconstruct(target);
    if (Target(strategy) != nullptr) {
      Target(strategy)->_fx.didExplosionLeadToItsRemoval = 1;
    }
  } else {
    const db::dbModel_s* model = target->_model.model;
    const scenegraph::dbScenegraph_s* parts = model != nullptr ? static_cast<const scenegraph::dbScenegraph_s*>(model->runtime->scenegraph) : nullptr;
    if (parts != nullptr && parts->numExtendedJoints != 0) {
      auto* params = static_cast<entityAvatarFxExplodePartsParams_s*>(gl::glMemAlloc(entityAvatarFxExplodePartsParamsSize()));
      entityAvatarFxExplodePartsParamsInit(params, target);
      *entityAvatarFxExplodePartsParamsGetWord472(params) = 0;
      *entityAvatarFxExplodePartsParamsGetKind(params) = kPartsCallout;
      *entityAvatarFxExplodePartsParamsGetSpeed(params) = kPartsSpeed;
      *entityAvatarFxExplodePartsParamsGetUnit(params) = 1.0f;
      *entityAvatarFxExplodePartsParamsGetSpin(params) = kPartsGravity;
      *entityAvatarFxExplodePartsParamsGetSpread(params) = kPartsSpin;
      *entityAvatarFxExplodePartsParamsGetScale(params) = target->_model.scale.z;
      obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
      gl::glMemFree(params);
    }
    Target(strategy)->_fx.didExplosionLeadToItsRemoval = 1;
    RemoveFromScene(Target(strategy));
    strategy->_pickFight.target = nullptr;
  }
  AddTransitionThenStand(mind, kTransitionDance);
}
DETIP_NATIVE(sub_8248F728, meKillPinata);

// meFindSweets(strategy): the sweets and coins around the ruffian (within the parameters' radius) listed. With none it
// goes on (sub state 21); else it plays the collect sweets transition and notes where each sweet starts and how far
// the farthest is.
void meFindSweets(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  ds::dsList2_s* sweets = &strategy->_steal.sweetsToCollect;
  const float radius = Params(strategy)->sweetRadius;
  ds::dsList2ConstructX(sweets, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  // The inlined match setup reads back tag 46 (any) and class 1, which take no match test.
  scene::meFindClose(scene, actor, nullptr, 0, nullptr, nullptr, &kSweetSearch, 0, radius, nullptr, 1, meCheckSweet, nullptr, sweets);
  const uint16_t count = sweets->listSize;
  if (count == 0) {
    entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGoOn);
    return;
  }
  AddTransitionGoal(mind, kTransitionCollectSweets);
  const ml::mlVec own = AvatarPos(actor);
  ds::dsList2_s* starts = &strategy->_steal.sweetsStartPos;
  ds::dsList2Destruct(starts);
  ds::dsList2ConstructX(starts, static_cast<int32_t>(sizeof(ml::mlVec)), count, 0);
  Ptr<avatar::avatarInst_s>* sweet = SweetsBegin(strategy);
  Ptr<avatar::avatarInst_s>* end = SweetsEnd(strategy);
  if (sweet >= end) {
    return;
  }
  for (; sweet < end; ++sweet) {
    ml::mlVec pos;
    avatar::avatarPosGet(*sweet, &pos);
    if (starts->top.get() == starts->max.get()) {
      ds::meRealloc(starts, starts->allocSize);
    }
    uint8_t* block = starts->top;
    starts->top = block + starts->blockSize;
    starts->listSize = static_cast<uint16_t>(starts->listSize + 1);
    *reinterpret_cast<ml::mlVec*>(block) = pos;
    strategy->_steal.furthestSweetDistance = std::max(strategy->_steal.furthestSweetDistance, Distance(own, pos));
  }
}
DETIP_NATIVE(sub_8248F8A8, meFindSweets);

// meGetNewSplinePosition(strategy, start, t, out): where a sweet sucked in from start is at t: on a quadratic curve
// from start to the ruffian's mouth, through a control point beside the ruffian: its facing turned toward the sweet's
// side by half the angle to it, the approach distance away, at half the mouth's height.
void meGetNewSplinePosition(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* start, float t, ml::mlVec* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec own;
  ml::mlVec facing;
  avatar::avatarPosGet(actor, &own);
  avatar::avatarRotGetDirectionVector(actor, &facing);
  ml::mlVec toSweet = *start - own;
  toSweet *= ml::mlFastInvSqrt(LengthSq(toSweet));
  const float angle = ml::mlVecAngleBetween(&facing, &toSweet);
  const float side = facing.z * toSweet.x - toSweet.z * facing.x;
  const float sign = side > 0.0f ? -1.0f : 1.0f;
  ml::mlVecRotateYaw(&facing, &toSweet, (angle * 0.5f) * sign);
  const float distance = strategy->_steal.approachDistance;
  const ml::mlVec control{own.x + facing.x * distance, strategy->_steal.mouthPos.y * 0.5f, own.z + facing.z * distance};
  ml::mlVecQuadraticBezier(out, t, start, &control, &strategy->_steal.mouthPos);
}
DETIP_NATIVE(sub_82490128, meGetNewSplinePosition);

// meSuckSweets(strategy): each listed sweet moves along its curve toward the ruffian's mouth by the ticks since the
// suck started over the ticks the farthest one takes (scaled to its own distance), its velocity zeroed; once there it
// leaves the scene. 0 when there are no sweets, else 1.
uint32_t meSuckSweets(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t elapsed = static_cast<int32_t>(app::appSceneGetElapsedTicks(actor->scene) - static_cast<uint32_t>(strategy->_steal.suckStartTick));
  ml::mlVec pos = AvatarPos(actor);
  if (strategy->_steal.sweetsToCollect.listSize == 0) {
    return 0;
  }
  Ptr<avatar::avatarInst_s>* sweet = SweetsBegin(strategy);
  Ptr<avatar::avatarInst_s>* end = SweetsEnd(strategy);
  ml::mlVec* startEntry = StartsBegin(strategy);
  if (sweet >= end) {
    return 1;
  }
  const ml::mlVec h = pos;
  const float time = static_cast<float>(elapsed);
  const ml::mlVec origin = {0.0f, 0.0f, 0.0f};
  for (; sweet < end; ++sweet, ++startEntry) {
    const float farthest = strategy->_steal.furthestSweetDistance;
    const float range = strategy->_steal.ticksToEat;
    avatar::avatarInst_s* avatar = *sweet;
    const ml::mlVec start = *startEntry;
    const float distance = Distance(start, h);
    const float t = time / (range / (farthest / distance));
    if (t < 1.0f) {
      meGetNewSplinePosition(strategy, &start, t, &pos);
      avatar::avatarPosSet(avatar, &pos);
      avatar::avatarVelocitySet(avatar, &origin);
      avatar::avatarMtxBuild(avatar);
    } else {
      RemoveFromScene(avatar);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8248FC30, meSuckSweets);

// meEntityStrategyPinataAnimalIdRuffianStealYoinkAvatar(strategy, avatar): an avatar taken from the ruffian. Its
// target: no longer marked as being stolen from, forgotten, and from the approach states the ruffian goes on (21). A
// sweet or coin: taken out of the sweet list (retail quirk: always with the first start position, and the walk then
// skips the sweet after it).
void meEntityStrategyPinataAnimalIdRuffianStealYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  if (avatar == Target(strategy)) {
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
    if (juice != nullptr) {
      ClearBeingStolen(juice);
    }
    const int32_t state = strategy->subState;
    strategy->_pickFight.target = nullptr;
    if (state == kStateApproach || state == kStateSneak || state == kStateScareTarget || state == kStateSneakStep || state == kStateSneakWait) {
      entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGoOn);
    }
    return;
  }
  const int32_t type = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (type != kTypeCoin && type != kTypeSweet) {
    return;
  }
  void* firstStart = strategy->_steal.sweetsStartPos.base;
  for (Ptr<avatar::avatarInst_s>* entry = SweetsBegin(strategy); entry < SweetsEnd(strategy); ++entry) {
    if (*entry == avatar) {
      ds::dsList2RemoveBlock(&strategy->_steal.sweetsToCollect, entry);
      ds::dsList2RemoveBlock(&strategy->_steal.sweetsStartPos, firstStart);
    }
  }
}
DETIP_NATIVE(sub_8248FDC8, meEntityStrategyPinataAnimalIdRuffianStealYoinkAvatar);

}  // namespace

// entityStrategyPinataAnimalIdRuffianStealCanDo(strategy): 1 for the ruffian boss, else 0.
float entityStrategyPinataAnimalIdRuffianStealCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tag == kTagRuffianBoss ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8248E100, entityStrategyPinataAnimalIdRuffianStealCanDo);

// entityStrategyPinataAnimalIdRuffianStealIntendToDo(strategy): 1 when the ruffian is in the garden and picked a
// target, else 0.
float entityStrategyPinataAnimalIdRuffianStealIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (support::supportPinataAvatarGetGardenRegionAtPosition(Actor(strategy)) != kGardenRegionGarden) {
    return 0.0f;
  }
  entityStrategyPinataAnimalIdRuffianSteal_mePickTarget(strategy);
  return Target(strategy) != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8248E128, entityStrategyPinataAnimalIdRuffianStealIntendToDo);

// entityStrategyPinataAnimalIdRuffianStealInit(strategy): the steal set up from the strategy parameters (the collect
// emitter, approach distance and eating ticks), nothing stolen yet, then the start state.
void entityStrategyPinataAnimalIdRuffianStealInit(entityStrategyPinataAnimalInst_s* strategy) {
  pinataactor::PinataActorOf(Actor(strategy))->rampageHits = 0;
  const RuffianStealParams_s* params = Params(strategy);
  CopyName(strategy->_steal.collectSweetEmitterAid, sizeof(strategy->_steal.collectSweetEmitterAid), params->collectSweetEmitterAid);
  strategy->_steal.approachDistance = params->approachDistance;
  strategy->_steal.furthestSweetDistance = 0.0f;
  strategy->_steal.isSmashing = 0;
  strategy->_steal.ticksToEat = params->ticksToEat;
  entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateScareTarget);
}
DETIP_NATIVE(sub_8248E198, entityStrategyPinataAnimalIdRuffianStealInit);

// entityStrategyPinataAnimalIdRuffianStealRelease(strategy): the target no longer marked as being stolen from (the
// hosting box tells the others), the body stops trampling and the sweet lists are destroyed.
void entityStrategyPinataAnimalIdRuffianStealRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = Target(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (target != nullptr) {
    ClearBeingStolen(pinatajuice::JuiceOf(target));
  }
  BodyFlag(body, kBodyTrampling) = 0;
  ds::dsList2Destruct(&strategy->_steal.sweetsToCollect);
  ds::dsList2Destruct(&strategy->_steal.sweetsStartPos);
}
DETIP_NATIVE(sub_8248E208, entityStrategyPinataAnimalIdRuffianStealRelease);

// entityStrategyPinataAnimalIdRuffianSteal_meHeadToTarget(strategy): the ruffian ignores its target in its deflection,
// laughs first when it already stole, turns to the target and pops its state, aims for it and does both again.
void entityStrategyPinataAnimalIdRuffianSteal_meHeadToTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  avatar::avatarDeflectAddIgnoreAvatar(actor, Target(strategy));
  const ml::mlVec pos = AvatarPos(Target(strategy));
  actor::actorMindGoalListClear(mind);
  if (strategy->_steal.isSmashing != 0) {
    AddTransitionThenStand(mind, kTransitionLaugh);
  }
  TurnAndPopState(mind, pos);
  entityStrategyPinataAnimalIdRuffianSteal_meAimForTarget(strategy);
  TurnAndPopState(mind, pos);
}
DETIP_NATIVE(sub_8248F2A8, entityStrategyPinataAnimalIdRuffianSteal_meHeadToTarget);

// entityStrategyPinataAnimalIdRuffianSteal_mePickTarget(strategy): the closest flower target (tag 871) if any, else
// the closest sturdy target (tag 757) or the most valuable one: the valuable one when there is no sturdy one, or a
// roll of 1 to 100 beats the parameters' chance. Stage 1 hands the searches the distance and the flags one register
// early; the searches take them as the original passes them.
void entityStrategyPinataAnimalIdRuffianSteal_mePickTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  strategy->_pickFight.target = nullptr;
  const ml::mlVec here = AvatarPos(actor);
  float distance = 0.0f;
  avatar::avatarInst_s* flower = scene::scenePinataSearchFindClosestPinataTag(scene, actor, &here, kTagFlowerTarget, 0, &distance, &kTargetSearch, 0, 0.0f);
  strategy->_pickFight.target = flower;
  if (flower != nullptr) {
    return;
  }
  avatar::avatarInst_s* sturdy = scene::scenePinataSearchFindClosestPinataTag(scene, actor, &here, kTagUnbreakableTarget, 0, &distance, &kTargetSearch, 0, 0.0f);
  avatar::avatarInst_s* valuable = scene::scenePinataSearchItemFindMostValuableRuffianTarget(scene, actor, &here, 0, 0, &distance);
  if (sturdy == nullptr) {
    strategy->_pickFight.target = valuable;
    return;
  }
  if (valuable != nullptr) {
    const RuffianStealParams_s* params = Params(strategy);
    const int32_t roll = static_cast<int32_t>(actor::RandomUnit() * 100.0f + 1.0f);
    if (roll > params->valuableChance) {
      strategy->_pickFight.target = valuable;
      return;
    }
  }
  strategy->_pickFight.target = sturdy;
}
DETIP_NATIVE(sub_8248F140, entityStrategyPinataAnimalIdRuffianSteal_mePickTarget);

// entityStrategyPinataAnimalIdRuffianSteal_meAimForTarget(strategy): the ruffian tramples, crosses reluctant
// surfaces, ignores what it can break through once it stole, and sneaks (move mask 16, urgency 1.5, not
// decelerating) at the target: an animal until their two shapes touch, another avatar to its own shape's radius.
uint32_t entityStrategyPinataAnimalIdRuffianSteal_meAimForTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  BodyFlag(ActorBody(actor), kBodyTrampling) = 1;
  // AdjustSurfaceCosts inlined: the boundary crossed, the exterior too unless an animal's body is not tired.
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  uint32_t tired = 1;
  const uint32_t tagClass = actor->_pinata.tagClass;
  if ((tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr) {
    tired = BodyFlag(ActorBody(actor), 1120);
  }
  entityMindPinataAnimal_meAdjustSurfaceCosts(mind, mind->willCrossReluctantSurfaces, 1, tired == 0 ? 1u : 0u);
  if (strategy->_steal.isSmashing != 0) {
    support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, 0.0f, 1);
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = kMoveSneak;
  context.urgency = kAimUrgency;
  context.decel = 0;
  avatar::avatarInst_s* target = Target(strategy);
  if (target->_pinata.tagClass == 0) {
    const float theirs = ShapeRadius(target);
    const float ours = OwnShapeRadius(actor);
    context.radiusThreshold = ours + theirs;
    return static_cast<uint32_t>(entityStrategyPinataAnimalMoveToActorX(&context, target));
  }
  context.radiusThreshold = ShapeRadius(target);
  return static_cast<uint32_t>(entityStrategyPinataAnimalMoveToAvatarX(&context, target));
}
DETIP_NATIVE(sub_8248F3F8, entityStrategyPinataAnimalIdRuffianSteal_meAimForTarget);

// entityStrategyPinataAnimalIdRuffianStealMessage(strategy, msg): yoinks go to the yoink handler; body events hit (77),
// laugh (91) or scare (92) it; a query about its animal target clears the query's +8; the busy query is answered 1 in
// the approach states and 0 in the stealing ones.
void entityStrategyPinataAnimalIdRuffianStealMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoinkA || id == kMsgYoinkB || id == kMsgYoinkC) {
    meEntityStrategyPinataAnimalIdRuffianStealYoinkAvatar(strategy, reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar);
    return;
  }
  if (id == kMsgAction) {
    const uint16_t event = static_cast<const actor::actorStrategyActionData_s*>(reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg)->action)->kind;
    if (event == kEventHit) {
      entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateBreak);
    } else if (event == kEventLaugh) {
      entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateSneak);
    } else if (event == kEventScared) {
      entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateCollect);
    }
    return;
  }
  if (id == kMsgTargetQuery) {
    if (strategy == nullptr) {
      return;
    }
    auto* query = reinterpret_cast<MsgTargetQuery_s*>(msg);
    avatar::avatarInst_s* target = Target(strategy);
    if (target == nullptr || target->_pinata.tagClass != 0 || query->target != target) {
      return;
    }
    query->answer = 0;
    return;
  }
  if (id != kMsgIsBusy) {
    return;
  }
  auto* busy = reinterpret_cast<MsgIsBusy_s*>(msg);
  switch (strategy->subState) {
    case kStateApproach:
    case kStateSneak:
    case kStateScareTarget:
    case kStateSneakStep:
      busy->answer = 1;
      return;
    case kStateKill:
    case kStateGoOn:
    case kStateFindSweets:
    case kStateGiveUp:
    case kStateCollect:
    case kStateBreak:
    case kStateSneakWait:
      busy->answer = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248E9C8, entityStrategyPinataAnimalIdRuffianStealMessage);

// entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, state): the sub state entered, following on when
// one has nothing to do. Without a target the ruffian stops trampling, and the states that need one give up (43).
// Scaring the target (100) makes an animal target cower (strategy 1131, given up when it cannot) before the sneak (59),
// which takes its steps from the parameters once; the approach heads to the target, the kill turns to it and plays the
// kill transition, the break and the sweets have their own steps, and going on laughs and celebrates.
void entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  for (;;) {
    avatar::avatarInst_s* actor = Actor(strategy);
    avatar::avatarInst_s* target = Target(strategy);
    actor::actorMindInst_s* mind = ActorMind(actor);
    strategy->subState = static_cast<int32_t>(state);
    if (target == nullptr) {
      BodyFlag(ActorBody(actor), kBodyTrampling) = 0;
    }
    switch (strategy->subState) {
      case kStateScareTarget: {
        avatar::avatarInst_s* scared = Target(strategy);
        if (scared == nullptr) {
          state = kStateGiveUp;
          continue;
        }
        if (scared->_pinata.tagClass == 0) {
          entityStrategyPinataAnimalInst_s* theirs = ActorStrategy(scared);
          theirs->_selectorTryToDoTargets.avatar = actor;
          const int32_t cowers = entityStrategyPinataSelectorTryToDo(theirs, kStrategyIdCowerFromRuffian, &theirs->_selector);
          theirs->_selectorTryToDoTargets.avatar = nullptr;
          if (cowers == 0) {
            state = kStateGiveUp;
            continue;
          }
        }
        strategy->_steal.startingSneak = 1;
        state = kStateSneak;
        continue;
      }
      case kStateSneak:
        if (Target(strategy) == nullptr) {
          state = kStateGiveUp;
          continue;
        }
        if (strategy->_steal.startingSneak != 0) {
          const RuffianStealParams_s* params = Params(strategy);
          strategy->_steal.startingSneak = 0;
          strategy->_steal.sneaksToDo = params->sneakSteps;
          return;
        }
        {
          uint32_t reached = 0;
          entityStrategyPinataAnimalMoveTickX(strategy, &reached);
        }
        return;
      case kStateApproach:
        if (Target(strategy) == nullptr) {
          state = kStateGiveUp;
          continue;
        }
        entityStrategyPinataAnimalIdRuffianSteal_meHeadToTarget(strategy);
        return;
      case kStateKill: {
        if (Target(strategy) == nullptr) {
          state = kStateGiveUp;
          continue;
        }
        actor::actorMindInst_s* killer = Mind(strategy);
        const ml::mlVec pos = AvatarPos(Target(strategy));
        TurnAndPopState(killer, pos);
        AddTransitionGoal(killer, kTransitionKillAnimal);
        return;
      }
      case kStateBreak:
        if (Target(strategy) == nullptr) {
          state = kStateGiveUp;
          continue;
        }
        meKillPinata(strategy);
        return;
      case kStateFindSweets:
        meFindSweets(strategy);
        return;
      case kStateCollect:
        mePrepareToCollectSweets(strategy);
        return;
      case kStateGoOn:
        AddTransitionGoal(mind, kTransitionLaugh);
        AddTransitionGoal(mind, kTransitionVictory);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_8248ED20, entityStrategyPinataAnimalIdRuffianSteal_meSetSubState);

// entityStrategyPinataAnimalIdRuffianStealTick(strategy): the target kept marked as being stolen from while the
// ruffian approaches or sneaks, and unmarked in the other states; then by sub state: the approach looks at the target
// and walks (an arrival kills it, a failed walk tries once more), the sneak steps toward the target's midpoint until
// its steps run out, and each other state waits for its goals to finish before it moves on.
void entityStrategyPinataAnimalIdRuffianStealTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  switch (strategy->subState) {
    case kStateApproach:
    case kStateKill:
    case kStateSneak:
    case kStateSneakStep:
    case kStateSneakWait:
      MarkTargetStolenFrom(strategy, true);
      break;
    case kStateGoOn:
    case kStateFindSweets:
    case kStateGiveUp:
    case kStateCollect:
    case kStateBreak:
    case kStateScareTarget:
      MarkTargetStolenFrom(strategy, false);
      break;
    default:
      break;
  }
  const int32_t now = strategy->subState;
  switch (now) {
    case kStateApproach: {
      avatar::avatarInst_s* target = Target(strategy);
      if (target == nullptr) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, target);
      if (strategy->_steal.isSmashing != 0) {
        support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, 0.0f, 1);
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached != 0) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateKill);
        return;
      }
      if (strategy->_steal.isSmashing != 0) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      strategy->_steal.isSmashing = 1;
      entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateApproach);
      return;
    }
    case kStateKill:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateSneakWait);
      }
      return;
    case kStateGoOn:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGiveUp);
      }
      return;
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
      }
      return;
    case kStateCollect:
      if (meSuckSweets(strategy) == 0) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGoOn);
      }
      return;
    case kStateBreak:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateFindSweets);
      }
      return;
    case kStateSneak:
    case kStateSneakStep: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->_steal.sneaksToDo == 0) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateApproach);
        return;
      }
      avatar::avatarInst_s* target = Target(strategy);
      if (target == nullptr) {
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      const ml::mlVec pos = AvatarPos(target);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      if (now == kStateSneak) {
        meAimForMidPointToTarget(strategy);
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
        entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateSneakStep);
        return;
      }
      AddTransitionGoal(mind, kTransitionSneakToTarget);
      --strategy->_steal.sneaksToDo;
      entityStrategyPinataAnimalIdRuffianSteal_meSetSubState(strategy, kStateSneakWait);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248E280, entityStrategyPinataAnimalIdRuffianStealTick);

}  // namespace detip::native::entity
