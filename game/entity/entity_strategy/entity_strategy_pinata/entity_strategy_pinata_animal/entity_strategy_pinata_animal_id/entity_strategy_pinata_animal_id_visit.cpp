// entity_strategy_pinata_animal_id_visit, native: a visiting animal comes to look at the garden, with the toy pod use
// the linker placed here.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/generator2/generator2.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "ml/ml_pitch_yaw.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr int32_t kStrategyVisit = 1230;
constexpr int32_t kStrategyVisitNext = 1091;
constexpr int32_t kStrategyAfterVisit = 1235;
constexpr uint32_t kStatReconstructed = 9032;  // the player stat that unlocks repeat visits
constexpr uint32_t kInterruptVisit = 0x10000080;

// The body's flags (by their guest offset in the body).
constexpr uint32_t kBodyEntering = 1046;

// The avatar types a sweet search takes (tag classes 21 and 35).
constexpr uint32_t kTypeSweet = 21;
constexpr uint32_t kTypeCoin = 35;
constexpr int32_t kTagClassNone = 46;

// The messages the toy pod use answers.
constexpr uint32_t kMsgAvatarGone = 160;  // +4 the avatar
constexpr uint32_t kMsgToyPod = 593;      // +4: 1 cheered, 2 scared

// The toy pod's locator where an animal stands to use it.
constexpr uint32_t kLocatorUse = 285;

constexpr uint32_t kStateUsePodWalk = 3;
constexpr int32_t kStateUsePodGone = 43;
constexpr uint32_t kStateUsePod = 89;
constexpr uint32_t kStateUsePodWait = 151;

constexpr uint32_t kStateWalkIn = 3;
constexpr uint32_t kStateDecide = 36;
constexpr uint32_t kStateArrived = 143;
constexpr uint32_t kStateLookAround = 151;
constexpr uint32_t kStateWalkAway = 164;

constexpr float kPercent = 100.0f;            // 0x8215C72C
constexpr float kPodSeconds = 10.0f;          // 0x8210A9F4
constexpr float kPodApproachUrgency = 1.0f;   // 0x8215C734
constexpr float kTurnSeconds = 5.0f;          // 0x820E6E90
constexpr float kPodWait = 30.0f;             // 0x820E74F4
constexpr float kWaitLeast = 2.0f;            // 0x820E6F80
constexpr float kWaitMost = 3.0f;             // 0x8212B3DC
constexpr float kLeastWalkAway = 16.0f;       // 0x8200843C
constexpr float kNoWait = std::bit_cast<float>(0x00800000u);      // 0x821614E8: FLT_MIN, the smallest normal float
constexpr float kSectorWidth = std::bit_cast<float>(0x3EB2B8C2u);  // 0x82161A4C, 20 degrees in radians

// The search flags the sweet search takes (0x820DA098).
constexpr scene::scenePinataSearchFlags_s kFindClasses = {0x800, 4, 0};

// Per supportPinataTagClass_e its type, 1 for one kind (0x820D36F0; 45 entries, the word after them kept as the
// original reads it).
constexpr int32_t kTagClassTypes[46] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0x12041406,
};

static_assert(offsetof(VisitParams_s, visitTimeLimit) == 376 && offsetof(VisitParams_s, visitChances) == 96);

// Where the rows of chances and the quick visit chances start in the record, and a row's bytes.
constexpr uint32_t kVisitRowsOffset = 96;
constexpr uint32_t kVisitRowSize = 24;
constexpr uint32_t kQuickVisitOffset = 336;

// A word of the visit's parameters at a byte offset (a visit count of 0 reads the word before its table).
int32_t VisitWord(const VisitParams_s* params, int32_t offset) {
  int32_t word;
  std::memcpy(&word, reinterpret_cast<const uint8_t*>(params) + offset, sizeof(word));
  return word;
}

// The word of the visit count's row of chances at a byte offset in the row.
int32_t ChanceRowWord(const VisitParams_s* params, int32_t visit, int32_t offset) {
  return VisitWord(params, static_cast<int32_t>(kVisitRowsOffset) + visit * static_cast<int32_t>(kVisitRowSize) + offset);
}

// Whether the player has a stat.
bool PlayerHasStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0;
}

// The generator of the actor's scene.
generator2::generator2Generator_s* SceneGenerator(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetGenerator(app::appSceneGetPinata(actor->scene));
}

// A roll of 0 to 99 (the random unit times 100, toward zero).
int32_t RollPercent() {
  return static_cast<int32_t>(actor::RandomUnit() * kPercent);
}

// meIsSweetOrLifeSweet(search, avatar) (824A13B0): whether the avatar is a sweet or a coin.
int32_t meIsSweetOrLifeSweet(void* search, avatar::avatarInst_s* avatar) {
  const uint32_t type = avatar->_pinata.tagClass;
  return (type == kTypeSweet || type == kTypeCoin) ? 1 : 0;
}
DETIP_NATIVE(sub_824A13B0, meIsSweetOrLifeSweet);

// meFailAbort(strategy): the visit given up: strategy 1235 tried, else the animal picks something else.
void meFailAbort(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_visit.hasTriedToVisit = 0;
  if (TryToDo(strategy, kStrategyAfterVisit) == 0) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_824A1698, meFailAbort);

// meCanVisitThisSlot(strategy): 1 without a generator. With repeat visits unlocked the wait limit drops to the smallest
// float; else a visit already made in this visit slot may not happen again (0). Then 1 without a visit record, when the
// active list lets the tag visit at the visit's offset, or when the story holds the tag back; else 0.
int32_t meCanVisitThisSlot(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = ActorGarden(actor);
  generator2::generator2Generator_s* table = SceneGenerator(actor);
  if (table == nullptr) {
    return 1;
  }
  if (PlayerHasStat(kStatReconstructed)) {
    strategy->_visit.tutorialWaitTimer = kNoWait;
  } else {
    const generator2::generator2Visit_s* visit = table->visitMan;
    const int32_t stamp = visit != nullptr ? visit->runtime.currVisitSlot : 0;
    if (strategy->_approachGarden.lastVisitSlot == stamp) {
      return 0;
    }
    strategy->_approachGarden.lastVisitSlot = stamp;
  }
  const generator2::generator2Visit_s* visit = table->visitMan;
  const int32_t tag = actor->_pinata.tag;
  if (visit == nullptr) {
    return 1;
  }
  if (generator2::generator2ActiveListCanVisitAt(garden, table->activeList, tag, visit->minAwakeTimeLeft) != 0) {
    return 1;
  }
  return support::supportPinataScriptStoryPreventsTag(actor->_pinata.tag, actor->scene) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824A1598, meCanVisitThisSlot);

// meFindWalkAwayDestination(strategy, mind, actor, out, distance, spread): a free place at least 16 (or distance)
// away from the actor in the sector it faces, spread wide, out of the garden's perimeter region (excluded for the
// search). 1 when one was found, else 0. The strategy and the mind are not read.
uint32_t meFindWalkAwayDestination(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, ml::mlVec* out, float distance, float spread) {
  app::appScene_s* scene = actor->scene;
  garden::gardenMain_s* garden = scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
  ml::mlVec here;
  avatar::avatarPosGet(actor, &here);
  const float space = StandSpace(ActorBody(actor));
  float facing = 0.0f;
  const bool hasYaw = ml::mlVecGetYaw(&here, &facing);
  const float yaw = hasYaw ? facing : 0.0f;
  scene::sceneRegion_s* perimeter = scene::sceneRegionWorkspaceFindFirstOfKind(app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden)), 3);
  // The perimeter excluded (its flag 4, also set in its workspace's flags). Retail quirk: without one the original
  // reads and writes through guest address 0.
  scene::sceneRegionSetFlags(perimeter, 4);
  scene::scenePathObject_s* pathSource = actor->_pathObject.pathObject;
  const float least = std::max(distance, kLeastWalkAway);
  const uint32_t found = support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &here, yaw, kSectorWidth, 8, least, spread, 0.0f, space, nullptr, nullptr, out, 0, 5, 0, scene::scenePathObjectGetSurfaceTable(pathSource), 1);
  garden::gardenRegionSetExclusionRegion(garden, 3, 0);
  return found != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824A13D0, meFindWalkAwayDestination);

// The animal goes on with its visit (1091), else picks something else to do.
void GoOn(entityStrategyPinataAnimalInst_s* strategy) {
  if (TryToDo(strategy, kStrategyVisitNext) == 0) {
    DoSomething(strategy);
  }
}

// The species may make quick visits again.
void AllowQuickVisit(avatar::avatarInst_s* actor) {
  generator2::generator2GeneratorSetSpeciesCanDoQuickVisit(SceneGenerator(actor), actor->_pinata.tag, 1);
}

// Sub state 143: arrived. A species allowed quick visits stays by the chance its parameters give for the visit count;
// any other starts walking in, by chance unless repeat visits are unlocked.
void Arrived(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, int32_t visit) {
  const int32_t tag = actor->_pinata.tag;
  generator2::generator2ActiveList_s* records = SceneGenerator(actor)->activeList;
  if (support::supportPinataTagClassify(tag) == 0) {
    // The species record of the generator, inlined.
    const generator2::generator2ActivationData_s* record = &records->activeData[tags::SpeciesOf(tag)];
    if (record->isUsable != 0 && record->visitQuick != 0) {
      const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
      const float random = actor::RandomUnit();
      const int32_t chance = VisitWord(params, static_cast<int32_t>(kQuickVisitOffset) + visit * 4);
      const int32_t roll = static_cast<int32_t>(random * kPercent);
      if (!(roll < chance)) {
        DoSomething(strategy);
        return;
      }
      GoOn(strategy);
      return;
    }
  }
  const int32_t chance = ChanceRowWord(ParamsGet<VisitParams_s>(strategy, kStrategyVisit), visit, 0);
  if (!PlayerHasStat(kStatReconstructed) && !(RollPercent() < chance)) {
    DoSomething(strategy);
    return;
  }
  entityStrategyPinataAnimalIdVisit_meSetSubState(strategy, kStateWalkIn);
}

// Sub state 151 with goals still running: the closest sweet of tag 1 within the parameters' radius is noted (its id)
// and the visit goes on.
void LookForSweet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const float radius = params->sweetRadius;
  const int32_t matchTag = 1;
  const int32_t tagClass = support::supportPinataTagClassify(1);
  const int32_t classType = tagClass != kTagClassNone ? kTagClassTypes[tagClass] : 0;
  avatar::avatarInst_s* sweet = scene::meFindClose(actor->scene, nullptr, &pos, classType == 1 ? 1 : 0, scene::meMatchPinataTag, &matchTag, &kFindClasses, 0, radius, nullptr, 1, meIsSweetOrLifeSweet, nullptr, nullptr);
  if (sweet == nullptr) {
    return;
  }
  strategy->_visit.eatSweetUniqueId = sweet->objectInstance._id.complete.id;
  if (TryToDo(strategy, kStrategyVisitNext) == 0) {
    DoSomething(strategy);
    return;
  }
  AllowQuickVisit(actor);
}

}  // namespace

// meIsFreeToyPod(search, pod) (name proposed, 824A0160 has none in IDA; the toy pod search's filter): a pod that is
// ready and that nobody uses.
int32_t meIsFreeToyPod(void* search, avatar::avatarInst_s* pod) {
  // Retail quirk: a pod without stats has its ready word read at guest address 840.
  if (*stats::statsCommonGetToyPodReady(entityAvatarPinataGetStats(pod)) != 1) {
    return 0;
  }
  return ToyOf(pod)->data.pod.user == nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_824A0160, meIsFreeToyPod);

// entityStrategyPinataAnimalIdVisitRelease(strategy): sub state cleared and the body no longer entering.
void entityStrategyPinataAnimalIdVisitRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = 0;
  ActorBodyFlag(actor, kBodyEntering) = 0;
}
DETIP_NATIVE(sub_824A0A10, entityStrategyPinataAnimalIdVisitRelease);

// entityStrategyPinataAnimalIdVisitCanDo(strategy): 0 while a first visit is under way (player stat 9032 clear), while
// the script says nothing happens, or, once repeat visits are unlocked, before the visit waited its limit; else 1.
float entityStrategyPinataAnimalIdVisitCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
  if (!PlayerHasStat(kStatReconstructed) && strategy->_visit.hasTriedToVisit != 0) {
    return 0.0f;
  }
  if (support::supportPinataScriptGetNothingHappens() != 0) {
    return 0.0f;
  }
  if (PlayerHasStat(kStatReconstructed)) {
    if (strategy->_visit.tutorialWaitTimer < params->visitTimeLimit) {
      return 0.0f;
    }
  }
  return 1.0f;
}
DETIP_NATIVE(sub_824A07A0, entityStrategyPinataAnimalIdVisitCanDo);

// entityStrategyPinataAnimalIdVisitIntendToDo(strategy): 1 when the animal may visit this slot and its visit
// requirement (index 1 of its requirements, or the just for fun one in just for fun mode when it has one) is met;
// else 0.
float entityStrategyPinataAnimalIdVisitIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (meCanVisitThisSlot(strategy) == 0) {
    return 0.0f;
  }
  pinatajuice::pinatajuiceInst_s& juice = PinataActorOf(actor)->juice;
  const requirements::requirementsManagerUnit_s* unit = juice.requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = nullptr;
  if (unit != nullptr) {
    requirement = player::playerWorkspaceGetJustForFun() != 0 && unit->justForFun5 != nullptr ? unit->justForFun1 : unit->requirements[1];
  }
  const int32_t met = requirements::requirementsMet(juice.garden, requirement, nullptr, 0, actor, nullptr);
  return met != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824A0888, entityStrategyPinataAnimalIdVisitIntendToDo);

// entityStrategyPinataAnimalIdVisitInit(strategy): the visit arrives (143): the owner's visit count taken from the
// stats of its tag (the unit's reference dropped), the wait and the decision cleared, the attempt marked, the surface
// costs set and the body entering.
void entityStrategyPinataAnimalIdVisitInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kStateArrived;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(actor->_pinata.tag);
  stats::statsCommon_s* stats = unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr;
  strategy->_visit.level = static_cast<int32_t>(stats::statsCommonGetVisitCount(stats) & 0xFFFFu);
  // Retail quirk: the unit's reference is dropped even without a unit (guest address 8).
  --unit->refCount;
  strategy->_visit.investigateTimer = 0.0f;
  strategy->_visit.hasTriedToVisit = 1;
  strategy->_visit.decisionNum = 0;
  strategy->_visit.eatSweetUniqueId = 0;
  AdjustSurfaceCosts(mind, 0);
  ActorBodyFlag(Actor(strategy), kBodyEntering) = 1;
}
DETIP_NATIVE(sub_824A0940, entityStrategyPinataAnimalIdVisitInit);

// entityStrategyPinataAnimalIdUseToyPodMessage(strategy, msg) (retail only): the pod going away is forgotten; the pod
// cheering the animal (593, 1) cheers it for 10 seconds, scaring it (593, 2) scares it from the pod's position.
void entityStrategyPinataAnimalIdUseToyPodMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  struct MsgAvatar_s {
    obj::objMsg_s header;
    Ptr<avatar::avatarInst_s> avatar;
  };
  struct MsgToyPod_s {
    obj::objMsg_s header;
    int32_t what;
  };
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t id = msg->id;
  if (id == kMsgAvatarGone) {
    if (reinterpret_cast<MsgAvatar_s*>(msg)->avatar == strategy->_useToyPod.pod) {
      strategy->_useToyPod.pod = nullptr;
    }
    return;
  }
  if (id != kMsgToyPod) {
    return;
  }
  const int32_t what = reinterpret_cast<MsgToyPod_s*>(msg)->what;
  if (what == 1) {
    support::supportPinataMsg_Send_SetCheered(actor, kPodSeconds, strategy->_useToyPod.pod);
  } else if (what == 2) {
    ml::mlVec pos;
    avatar::avatarPosGet(strategy->_useToyPod.pod, &pos);
    support::supportPinataMsg_Send_SetScared(actor, &pos, strategy->_useToyPod.pod, 1, kPodSeconds);
  }
}
DETIP_NATIVE(sub_824A0098, entityStrategyPinataAnimalIdUseToyPodMessage);

// The toy pod's use position (824A01A0, no name in IDA): a free place near the pod's use locator (285) within two
// sizes of the animal, or without the locator or a free place there, the spot in front of the pod. The last call's
// result.
uint32_t entityStrategyPinataAnimalIdUseToyPodGetUsePosition(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, ml::mlVec* out) {
  avatar::avatarInst_s* pod = strategy->_useToyPod.pod;
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(pod, kLocatorUse);
  if (locator != nullptr) {
    model::modelInst_s* model = pod->_model.draw;
    const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    ml::mlVec point;
    db::dbLocatorGetPosition(locator, &pod->_mtx.basis, pose, &point);
    actor::actorBodyInst_s* body = Body(strategy);
    const float distance = (body->actor->scale.z * body->radius) * 2.0f;
    const uint32_t found = static_cast<uint32_t>(support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, &point, 1, 3, 0, 0, 0.0f, distance));
    if (found != 0) {
      return found;
    }
  }
  support::supportPinataAvatarFrontGetPosition(actor, pod, out, 0, 1);
  return 0;
}
DETIP_NATIVE(sub_824A01A0, entityStrategyPinataAnimalIdUseToyPodGetUsePosition);

// The toy pod use's sub state (8249FF00, no name in IDA): walking to the pod (3) runs to its use position; using it
// (89) makes the animal the pod's user, turns it to the pod and investigates; waiting (151) waits 30 seconds.
void entityStrategyPinataAnimalIdUseToyPod_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* pod = strategy->_useToyPod.pod;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateUsePodWalk) {
    ml::mlVec pos;
    entityStrategyPinataAnimalIdUseToyPodGetUsePosition(strategy, actor, &pos);
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    entityStrategyPinataAnimalMoveContext_s move;
    DefaultMoveContext(&move, strategy);
    move.moveMask = 3;
    move.urgency = kPodApproachUrgency;
    move.allowClipping = 1;
    move.ignoreCloseEnoughCheck = 1;
    meMoveToPosition(&move, &pos);
    return;
  }
  if (state == kStateUsePod) {
    ToyOf(pod)->data.pod.user = actor;
    actor::actorMindGoalListClear(mind);
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, pod, kTurnSeconds);
    AddTransitionThenStand(mind, kTransitionInvestigate);
    return;
  }
  if (state == kStateUsePodWait) {
    actor::actorMindGoalListClear(mind);
    AddWaitGoal(mind, kPodWait, kPodWait);
  }
}
DETIP_NATIVE(sub_8249FF00, entityStrategyPinataAnimalIdUseToyPod_meSetSubState);

// The toy pod use's check (8249FC68, no name in IDA): in the pod states (3, 89, 91, 151) an animal whose pod is gone
// moves to 43.
void entityStrategyPinataAnimalIdUseToyPodCheckPod(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t state = strategy->subState;
  if (state != 3 && state != 89 && state != 91 && state != 151) {
    return;
  }
  if (strategy->_useToyPod.pod != nullptr) {
    return;
  }
  strategy->subState = kStateUsePodGone;
}
DETIP_NATIVE(sub_8249FC68, entityStrategyPinataAnimalIdUseToyPodCheckPod);

// entityStrategyPinataAnimalIdVisit_meSetSubState(strategy, subState): 3 walks out of the perimeter to look in (else
// the visit is given up); 36 clears the goals; 151 looks around for a random time between the parameters' bounds; 164
// walks away (scared, by the parameters' bravery against its aggression, or boldly), else goes on (1091) or picks
// something else.
void entityStrategyPinataAnimalIdVisit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateWalkIn: {
      actor::actorMindGoalListClear(mind);
      if (entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(strategy) != 0) {
        const ml::mlVec origin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin (0x820EB760)
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &origin, 0);
        return;
      }
      meFailAbort(strategy);
      return;
    }
    case kStateDecide:
      actor::actorMindGoalListClear(mind);
      return;
    case kStateLookAround: {
      const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
      const float random = actor::RandomUnit();
      const float least = params->waitLeast;
      const float most = params->waitMost;
      strategy->_visit.investigateTimer = least + (most - least) * random;
      return;
    }
    case kStateWalkAway: {
      const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
      const uint32_t aggression = static_cast<uint32_t>(pinataactor::pinataactorStatsGetAggressionLevel(actor));
      const bool scared = params->bravery >= aggression;
      const float distance = scared ? params->scaredDistance : params->boldDistance;
      const float spread = scared ? params->scaredSpread : params->boldSpread;
      ml::mlVec out;
      if (meFindWalkAwayDestination(strategy, mind, actor, &out, distance, spread) == 0) {
        GoOn(strategy);
        return;
      }
      float urgency;
      if (scared) {
        AddTransitionThenStand(mind, kTransitionScared);
        urgency = 2.0f;
      } else {
        AddGoal(mind, actor::actorMindGoalId_GetStanding);
        urgency = 1.0f;
      }
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.urgency = urgency;
      move.allowClipping = 1;
      meMoveToPosition(&move, &out);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A0278, entityStrategyPinataAnimalIdVisit_meSetSubState);

// entityStrategyPinataAnimalIdVisitTick(strategy): 3 walks in (interrupted or not there: the visit is given up, the
// strategy blocked for a second) and looks around (151); 151 counts its time down, looking for sweets while goals run
// and investigating while time is left, then decides (36; at once when interrupted); 36 by the visit count's chances
// goes on (letting the species visit quickly again) or is turned away (164), at most twice; 143 decides on arrival;
// 164, once its goals ran out (or interrupted), waits 2 to 3 seconds and walks in again by chance, else gives up.
void entityStrategyPinataAnimalIdVisitTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t visits = strategy->_visit.level;
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t visit = (std::min(10, visits)) - 1;
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptVisit);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateArrived:
      Arrived(strategy, actor, visit);
      return;
    case kStateWalkIn: {
      uint32_t reached = 0;
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      if (moved == 0 && interrupted == 0) {
        return;
      }
      if (moved != 0 && interrupted == 0 && reached != 0) {
        entityStrategyPinataAnimalIdVisit_meSetSubState(strategy, kStateLookAround);
        return;
      }
      entityStrategyPinataAnimalMoveAbort(strategy);
      entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyVisit, 1.0f);
      meFailAbort(strategy);
      return;
    }
    case kStateLookAround: {
      if (std::bit_cast<uint32_t>(strategy->_visit.investigateTimer) != 0) {
        strategy->_visit.investigateTimer = CountDown(strategy->_visit.investigateTimer, actor->_timer.secs);
      }
      if (interrupted == 0) {
        if (!GoalListEmpty(mind)) {
          LookForSweet(strategy, actor);
          return;
        }
        if (strategy->_visit.investigateTimer > 0.0f) {
          AddTransitionThenStand(mind, kTransitionInvestigate);
          return;
        }
      }
      entityStrategyPinataAnimalIdVisit_meSetSubState(strategy, kStateDecide);
      return;
    }
    case kStateDecide: {
      const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
      const int32_t stage = strategy->_visit.decisionNum;
      const int32_t chance = ChanceRowWord(params, visit, stage == 0 ? 4 : stage == 1 ? 12 : 20);
      if (PlayerHasStat(kStatReconstructed) || RollPercent() < chance) {
        GoOn(strategy);
        AllowQuickVisit(actor);
        return;
      }
      const int32_t next = strategy->_visit.decisionNum + 1;
      strategy->_visit.decisionNum = next;
      if (next >= 3) {
        DoSomething(strategy);
        return;
      }
      entityStrategyPinataAnimalIdVisit_meSetSubState(strategy, kStateWalkAway);
      return;
    }
    case kStateWalkAway: {
      if (interrupted == 0 && !GoalListEmpty(mind)) {
        return;
      }
      const VisitParams_s* params = ParamsGet<VisitParams_s>(strategy, kStrategyVisit);
      const int32_t chance = ChanceRowWord(params, visit, strategy->_visit.decisionNum == 1 ? 8 : 16);
      if (!(RollPercent() < chance)) {
        DoSomething(strategy);
        return;
      }
      AddWaitGoal(mind, kWaitLeast, kWaitMost);
      entityStrategyPinataAnimalIdVisit_meSetSubState(strategy, kStateWalkIn);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A0A28, entityStrategyPinataAnimalIdVisitTick);

}  // namespace detip::native::entity
