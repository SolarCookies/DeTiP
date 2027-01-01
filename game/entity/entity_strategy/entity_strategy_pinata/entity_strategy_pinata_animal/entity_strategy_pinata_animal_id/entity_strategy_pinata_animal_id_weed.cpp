// entity_strategy_pinata_animal_id_weed, native: the gardener weeds the garden row by row.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr int32_t kTagWeeder = 382;
constexpr int32_t kStrategyIdWeed = 1238;

// The body's flags (by their guest offset in the body).
constexpr uint32_t kBodyAwake = 1139;
constexpr uint32_t kBodySleepy = 1078;
constexpr uint32_t kBodyWeedCalled = 1161;  // called to weed
constexpr uint32_t kBodyWeeding = 1163;
constexpr uint32_t kBodyTrapped = 1094;

constexpr int32_t kStateDone = 43;
constexpr int32_t kStateStart = 91;
constexpr int32_t kStateRow = 100;
constexpr int32_t kStatePulling = 169;

constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kClassPlant = 5;
constexpr uint32_t kPlantStatsWeed = 0x8;  // a plant's stats flag that marks a weed
constexpr int32_t kPlantDyingFirst = 13;   // a plant's modes while it dies
constexpr int32_t kPlantDyingLast = 15;
constexpr uint32_t kEventWeeded = 21;
constexpr uint32_t kEventWeedMistake = 22;
constexpr uint32_t kStatWeeded = 9279;
constexpr uint32_t kStatWeedMistake = 9280;

// The messages the Weed strategy answers.
constexpr uint32_t kMsgAnimEvent = 11;   // +12 the event, its kind the id
constexpr uint16_t kAnimEventPull = 55;
constexpr uint32_t kMsgYoinkA = 160;     // +4 the avatar taken
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;
constexpr uint32_t kMsgWeedFound = 527;  // +16 the weed

// The pinata status flags a weed search wants (0x821345E8).
constexpr scene::scenePinataSearchFlags_s kSearchFlags = {0x800, 0, 0};

constexpr float kAimRange = 8.0f;            // 0x82152408
constexpr float kNoRadiusThreshold = -1.0f;  // 0x820F5ABC
constexpr float kHeadUrgency = 2.0f;         // 0x820E6F80
constexpr float kDieDelay = 5.0f;            // 0x820E6E90
constexpr float kNearWeed = 16.0f;           // 0x8200843C: how close the weeder starts by an offered weed

static_assert(offsetof(WeedParams_s, maxWeeds) == 76);

// A message about an avatar taken away (160, 316, 317): the avatar at +4.
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// A weed found (527): the weed at +16.
struct MsgWeedFound_s {
  obj::objMsg_s header;
  uint8_t unknown_04[12];
  Ptr<avatar::avatarInst_s> weed;
};

// The block size of the avatar lists.
constexpr uint32_t kAvatarBlockSize = sizeof(Ptr<avatar::avatarInst_s>);

// The avatar a list block holds.
avatar::avatarInst_s* BlockAvatar(const uint8_t* block) {
  return *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(block);
}

// meEntityStrategyPinataAnimalIdWeedYoinkAvatar(strategy, avatar): a target taken away is forgotten (and a new one
// wanted); the avatar taken out of the weed list.
void meEntityStrategyPinataAnimalIdWeedYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  if (weed.plantToKill == avatar) {
    weed.weeding = 0;
    weed.plantToKill = nullptr;
    weed.plantRemoved = 1;
  }
  ds::dsList2_s* list = &weed.plantsToKill;
  for (uint8_t* block = list->base; block < static_cast<uint8_t*>(list->top); block += list->blockSize) {
    if (BlockAvatar(block) == avatar) {
      ds::dsList2RemoveBlockQuick(list, block);
      return;
    }
  }
}
DETIP_NATIVE(sub_824A5340, meEntityStrategyPinataAnimalIdWeedYoinkAvatar);

// meAddPlantToList(plant, list): the plant appended to the list (grown by its allocSize when full), 1; 0 when it is in
// the list already.
int32_t meAddPlantToList(avatar::avatarInst_s* plant, ds::dsList2_s* list) {
  uint8_t* const end = list->top;
  uint8_t* block = list->base;
  for (; block < end; block += list->blockSize) {
    if (BlockAvatar(block) == plant) {
      return 0;
    }
  }
  if (end == static_cast<uint8_t*>(list->max)) {
    ds::meRealloc(list, list->allocSize);
  }
  uint8_t* last = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = last + list->blockSize;
  *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(last) = plant;
  return 1;
}
DETIP_NATIVE(sub_824A53A8, meAddPlantToList);

// meAimForPoint(strategy, mind, point, urgency): a safe destination near the point (within 8 sizes of the weeder)
// that the weeder can see; it turns to it and walks there (clipping allowed, moving close when it fails). The
// visibility check's result, 0 without a destination.
int32_t meAimForPoint(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, const ml::mlVec* point, float urgency) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float size = body->radius * body->actor->scale.z;
  ml::mlVec destination;
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &destination, point, 0, 0, 1, 0, size, size * kAimRange) == 0) {
    return 0;
  }
  const int32_t visible = scene::sceneVisibilityAStarCheckFromAvatar(actor, &destination, 1, nullptr, nullptr);
  if (visible == 0) {
    return 0;
  }
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &destination, 0);
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = urgency;
  move.allowClipping = 1;
  move.radiusThreshold = kNoRadiusThreshold;
  move.moveCloseWhenFail = 1;
  meMoveToPosition(&move, &destination);
  return visible;
}
DETIP_NATIVE(sub_824A4AE8, meAimForPoint);

// meGetBorders(strategy, min, max): the garden region's box (region 3), drawn in by the weeder's size on every side.
// The box lookup's result (0 without the region).
int32_t meGetBorders(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* min, ml::mlVec* max) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
  scene::sceneRegionWorkspace_s* regions = app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
  const float margin = BodySize(ActorBody(actor));
  const int32_t found = scene::sceneRegionGetBoundingBoxXZ(regions, kRegionGarden, min, max);
  const ml::mlVec inset{margin, margin, margin};
  *min += inset;
  *max -= inset;
  return found;
}
DETIP_NATIVE(sub_824A4F10, meGetBorders);

// meDoWeeding(strategy): the first weed of the list becomes the target and leaves the list; the weeder turns to it
// and looks at it. A real weed (its stats' flag 0x8) is pulled properly (event 21, stat 9279); another plant is pulled
// by mistake (event 22, stat 9280) when it was offered, or by the parameters' chance, else it is let be.
void meDoWeeding(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  uint8_t* first = weed.plantsToKill.base;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  weed.plantToKill = BlockAvatar(first);
  ds::dsList2RemoveBlockQuick(&weed.plantsToKill, first);
  ml::mlVec pos;
  avatar::avatarPosGet(weed.plantToKill, &pos);
  stats::statsCommon_s* stats = entityAvatarPinataGetStats(weed.plantToKill);
  actor::actorMindGoalListClear(mind);
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  turn->extra.tolerance = kDieDelay;
  turn->extra.targetPosition = pos;
  entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, weed.plantToKill);
  uint32_t stat;
  // Retail quirk: a plant without stats has its flags read at guest address 944.
  if ((*stats::statsCommonGetBifPlantFlags(stats) & kPlantStatsWeed) != 0) {
    AddTransitionGoal(mind, kTransitionWeedOk);
    requirements::requirementsMemoryRememberEvent(kEventWeeded, actor, actor, 1);
    stat = kStatWeeded;
  } else {
    const WeedParams_s* params = ParamsGet<WeedParams_s>(strategy, kStrategyIdWeed);
    bool mistake = true;
    if (weed.justKillIt == 0) {
      const float roll = actor::RandomUnit();
      mistake = !(roll * 100.0f > params->mistakeChance);
    }
    if (!mistake) {
      weed.plantToKill = nullptr;
      stat = 0;
    } else {
      AddTransitionGoal(mind, kTransitionWeedMistake);
      requirements::requirementsMemoryRememberEvent(kEventWeedMistake, actor, actor, 1);
      stat = kStatWeedMistake;
    }
  }
  if (stat != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
  }
  weed.justKillIt = 0;
  weed.weeding = 1;
  BodyFlag(body, kBodyWeeding) = 1;
}
DETIP_NATIVE(sub_824A5140, meDoWeeding);

// One end of the row: the weeder aims for it, and while it cannot the point steps back along x by the row step (the
// sign of the row's start x); once the point leaves the garden's x range it is put back to reset's x and the walk
// gives up. True when the weeder aims for the point.
bool AimAlongRow(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, ml::mlVec* point, const ml::mlVec* reset, const WeedParams_s* params, float sign, float minX, float maxX) {
  while (true) {
    if (meAimForPoint(strategy, mind, point, 1.0f) != 0) {
      return true;
    }
    const float x = point->x;
    if (x > maxX || x < minX) {
      point->x = reset->x;
      return false;
    }
    point->x = x - params->rowStepX * sign;
  }
}

// meLookNextRow(strategy, mind): unless the rows run past their limit, a weeder that reached either end of its row
// (within two row steps) moves on to the next row: the next row is stepped on in z (both ends held in the garden),
// the direction along x turns, and it becomes the current row. Then the weeder aims for the row's start and, once
// there, its end, each walked back along the row while it cannot. 0 past the last row, else 1.
int32_t meLookNextRow(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  ml::mlVec low;
  ml::mlVec high;
  meGetBorders(strategy, &low, &high);
  ml::mlVec pos;
  avatar::avatarPosGet(Actor(strategy), &pos);
  const WeedParams_s* params = ParamsGet<WeedParams_s>(strategy, kStrategyIdWeed);
  bool reached = true;
  if (weed.tryNewRowNextTick == 0) {
    const float near = params->rowStepZ * 2.0f;
    reached = Distance(pos, weed.firstPoint) < near || !(Distance(pos, weed.secondPoint) >= near);
  }
  const float stepZ = weed.dz;
  const float nextZ = stepZ + weed.endOfRowPoint.z;
  const bool onward = !(stepZ <= 0.0f) ? nextZ < weed.finalEndPoint.z : !(nextZ <= weed.finalEndPoint.z);
  if (!onward) {
    return 0;
  }
  if (reached) {
    const float dirX = weed.dx;
    const float nextEndZ = weed.startOfNextRowPoint.z + stepZ;
    const float minZ = low.z;
    const float maxZ = high.z;
    weed.endOfRowPoint.z = nextZ;
    weed.endOfRowPoint.x -= dirX;
    weed.startOfNextRowPoint.x -= dirX;
    weed.startOfNextRowPoint.z = nextEndZ;
    auto clampZ = [minZ, maxZ](float z) { return !(z >= minZ) ? minZ : (std::min(maxZ, z)); };
    weed.startOfNextRowPoint.z = clampZ(nextEndZ);
    weed.endOfRowPoint.z = clampZ(nextZ);
    weed.dx = -dirX;
    weed.firstPoint = weed.endOfRowPoint;
    weed.secondPoint = weed.startOfNextRowPoint;
    weed.tryNewRowNextTick = 0;
  }
  const float sign = weed.endOfRowPoint.x > 0.0f ? 1.0f : -1.0f;
  const float maxX = high.x;
  const float minX = low.x;
  if (AimAlongRow(strategy, mind, &weed.firstPoint, &weed.endOfRowPoint, params, sign, minX, maxX)) {
    if (AimAlongRow(strategy, mind, &weed.secondPoint, &weed.startOfNextRowPoint, params, sign, minX, maxX)) {
      return 1;
    }
  }
  weed.tryNewRowNextTick = 1;
  return 1;
}
DETIP_NATIVE(sub_824A4C08, meLookNextRow);

// meHeadToStart(strategy): the weeder walks to its point. When it cannot, the point moves one step along the row (by
// the direction's sign); past the garden's edge it goes back to the row's start and one row on, and past the last row
// to the far corner. Either way it then counts as at the start.
void meHeadToStart(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  const WeedParams_s* params = ParamsGet<WeedParams_s>(strategy, kStrategyIdWeed);
  weed.tryStartPointNextTick = 0;
  ml::mlVec low;
  ml::mlVec high;
  meGetBorders(strategy, &low, &high);
  if (meAimForPoint(strategy, mind, &weed.startingPoint, kHeadUrgency) != 0) {
    return;
  }
  const float dirX = weed.dx;
  float stepX = params->rowStepX;
  if (!(dirX > 0.0f)) {
    stepX = -stepX;
  }
  weed.startingPoint.x += stepX;
  if (!(weed.startingPoint.x < low.x) && weed.startingPoint.x <= high.x) {
    weed.tryStartPointNextTick = 1;
    return;
  }
  weed.startingPoint.x = !(dirX <= 0.0f) ? low.x : high.x;  // ble: a NaN direction takes the low side
  const float dirZ = weed.dz;
  float stepZ = params->rowStepZ;
  if (!(dirZ > 0.0f)) {
    stepZ = -stepZ;
  }
  weed.startingPoint.z += stepZ;
  if (!(weed.startingPoint.z < low.z) && weed.startingPoint.z <= high.z) {
    weed.tryStartPointNextTick = 1;
    return;
  }
  weed.startingPoint.x = !(dirX <= 0.0f) ? low.x : high.x;  // ble: a NaN direction takes the low side
  weed.startingPoint.z = !(dirZ <= 0.0f) ? low.z : high.z;
  weed.tryStartPointNextTick = 1;
}
DETIP_NATIVE(sub_824A5450, meHeadToStart);

// meInitialiseStartAndRoute(strategy): the route planned anew. A random garden corner (x and z each picked by the sign
// of a random seed) is where the rows start, the opposite one where they end; the rows run along x and step in z
// towards the far side by the parameters' row step. The route and weed lists are made again. An offered weed starts
// the weed list, and a weeder farther than 16 from it heads to a point 16 short of it, the first row then moved on in
// z until it is within a row step of that; otherwise the weeder heads to the first corner.
void meInitialiseStartAndRoute(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  avatar::avatarInst_s* actor = Actor(strategy);
  const WeedParams_s* params = ParamsGet<WeedParams_s>(strategy, kStrategyIdWeed);
  ml::mlVec low;
  ml::mlVec high;
  meGetBorders(strategy, &low, &high);
  const bool lowX = static_cast<int32_t>(NextRandomSeed()) > 0;
  weed.finalEndPoint.x = lowX ? high.x : low.x;
  weed.startOfNextRowPoint.x = lowX ? low.x : high.x;
  const bool highZ = static_cast<int32_t>(NextRandomSeed()) > 0;
  weed.startOfNextRowPoint.z = highZ ? low.z : high.z;
  weed.finalEndPoint.z = highZ ? high.z : low.z;
  weed.dx = weed.finalEndPoint.x - weed.startOfNextRowPoint.x;
  float stepZ = params->rowStepZ;
  if (!(weed.startOfNextRowPoint.z < 0.0f)) {
    stepZ = -stepZ;
  }
  weed.dz = stepZ;
  ds::dsList2Destruct(&weed.plantsConsidered);
  ds::dsList2Destruct(&weed.plantsToKill);
  ds::dsList2ConstructX(&weed.plantsConsidered, static_cast<int32_t>(kAvatarBlockSize), params->maxWeeds << 1, 0);
  ds::dsList2ConstructX(&weed.plantsToKill, static_cast<int32_t>(kAvatarBlockSize), params->maxWeeds, 0);
  ml::mlVec* rowEnd = &weed.startOfNextRowPoint;
  if (weed.plantToKill != nullptr) {
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(&weed.plantsToKill)) = weed.plantToKill;
    // The original reuses its border words for the two positions: the weed's in the high corner, the weeder's in the
    // low one.
    avatar::avatarPosGet(weed.plantToKill, &high);
    weed.plantToKill = nullptr;
    avatar::avatarPosGet(actor, &low);
    const ml::mlVec toWeed = high - low;
    float z = low.z;  // the z the first row is held to: the weeder's, or its start point's
    if (!(Length(toWeed) <= kNearWeed)) {
      weed.startingPoint = high - toWeed * ml::mlFastInvSqrt(LengthSq(toWeed)) * kNearWeed;
      z = weed.startingPoint.z;
      weed.tryStartPointNextTick = 0;
      meHeadToStart(strategy);
    }
    // How far the first row is from z.
    const auto rowDistance = [&] { return std::fabs(z - rowEnd->z); };
    if (!(rowDistance() <= params->rowStepZ)) {
      const float step = weed.dz;
      do {
        rowEnd->z += step;
      } while (rowDistance() > params->rowStepZ);
    }
  } else {
    weed.startingPoint = *rowEnd;
    weed.tryStartPointNextTick = 0;
    meHeadToStart(strategy);
  }
  weed.endOfRowPoint = *rowEnd;
  weed.endOfRowPoint.x = weed.dx + rowEnd->x;
  *rowEnd = weed.endOfRowPoint;
  rowEnd->z += weed.dz;
  weed.firstPoint = weed.endOfRowPoint;
  weed.secondPoint = *rowEnd;
  weed.tryNewRowNextTick = 0;
  weed.lastSearchPoint = weed.finalEndPoint;
}
DETIP_NATIVE(sub_824A5598, meInitialiseStartAndRoute);

}  // namespace

// entityStrategyPinataAnimalIdWeedCanDo(strategy): 1 for an awake weeder that is not sleepy or was called, else 0.
float entityStrategyPinataAnimalIdWeedCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (actor->_pinata.tag != kTagWeeder || BodyFlag(body, kBodyAwake) == 0) {
    return 0.0f;
  }
  if (BodyFlag(body, kBodySleepy) != 0 && BodyFlag(body, kBodyWeedCalled) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_824A4458, entityStrategyPinataAnimalIdWeedCanDo);

// entityStrategyPinataAnimalIdWeedInit(strategy): the start state, then the route planned.
void entityStrategyPinataAnimalIdWeedInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kStateStart;
  meInitialiseStartAndRoute(strategy);
}
DETIP_NATIVE(sub_824A4528, entityStrategyPinataAnimalIdWeedInit);

// entityStrategyPinataAnimalIdWeedRelease(strategy): the route and weed lists destroyed, sub state cleared and the
// body no longer weeding.
void entityStrategyPinataAnimalIdWeedRelease(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  ds::dsList2Destruct(&strategy->_weed.plantsConsidered);
  ds::dsList2Destruct(&strategy->_weed.plantsToKill);
  strategy->subState = 0;
  BodyFlag(body, kBodyWeeding) = 0;
}
DETIP_NATIVE(sub_824A4538, entityStrategyPinataAnimalIdWeedRelease);

// entityStrategyPinataAnimalIdWeedIntendToDo(strategy): the weed state cleared; 1 for an offered weed (a plant, kept
// with its offered flag), or without one while the body's +1161 is clear; an animal with +1161 set has it cleared and
// declines.
float entityStrategyPinataAnimalIdWeedIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_selectorTryToDoTargets.avatar;
  actor::actorBodyInst_s* body = Body(strategy);
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_weed.plantToKill = nullptr;
  strategy->_weed.justKillIt = 0;
  strategy->_weed.plantRemoved = 0;
  float result;
  if (target != nullptr) {
    if (target->_pinata.tagClass == kClassPlant) {
      strategy->_weed.plantToKill = target;
      strategy->_weed.justKillIt = 1;
      result = 1.0f;
    } else {
      result = 0.0f;
    }
  } else if (BodyFlag(body, kBodyWeedCalled) == 0) {
    result = 1.0f;
  } else {
    BodyFlag(body, kBodyWeedCalled) = 0;
    result = 0.0f;
  }
  return result;
}
DETIP_NATIVE(sub_824A44A8, entityStrategyPinataAnimalIdWeedIntendToDo);

// entityStrategyPinataAnimalIdWeedMessage(strategy, msg): a yoinked avatar is forgotten, a weed found (527) joins the
// list, and the pull (anim event 55) kills the target weed in 5 seconds (unless it is dying already, its mode 13 to
// 15) and ends the pull.
void entityStrategyPinataAnimalIdWeedMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoinkA || id == kMsgYoinkB || id == kMsgYoinkC) {
    meEntityStrategyPinataAnimalIdWeedYoinkAvatar(strategy, reinterpret_cast<MsgAvatar_s*>(msg)->avatar);
    return;
  }
  if (id == kMsgWeedFound) {
    meAddPlantToList(reinterpret_cast<MsgWeedFound_s*>(msg)->weed, &strategy->_weed.plantsToKill);
    return;
  }
  if (id != kMsgAnimEvent || reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg)->action->kind != kAnimEventPull) {
    return;
  }
  avatar::avatarInst_s* target = strategy->_weed.plantToKill;
  actor::actorBodyInst_s* body = Body(strategy);
  if (target != nullptr) {
    const int32_t mode = entityAvatarPinataBifPlantGetMode(target);
    if (mode < kPlantDyingFirst || mode > kPlantDyingLast) {
      support::supportPinataMsg_Send_Die(target, 0, kDieDelay);
    }
    BodyFlag(body, kBodyWeedCalled) = 0;
  }
  strategy->_weed.weeding = 0;
  strategy->_weed.plantToKill = nullptr;
  strategy->_weed.plantRemoved = 0;
  BodyFlag(body, kBodyWeeding) = 0;
}
DETIP_NATIVE(sub_824A4A10, entityStrategyPinataAnimalIdWeedMessage);

// entityStrategyPinataAnimalIdWeed_meDoSearch(strategy, pos): while the weeder has fewer weeds than it may keep, the
// plants (class 5) within its owner's range of pos that are not dying (mode 13 to 15) join the route and, when new to
// it, the weed list; then the route is cut down to the limit from its start.
void entityStrategyPinataAnimalIdWeed_meDoSearch(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  const WeedParams_s* params = ParamsGet<WeedParams_s>(strategy, kStrategyIdWeed);
  if (static_cast<uint32_t>(weed.plantsToKill.listSize) >= static_cast<uint32_t>(params->maxWeeds)) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  // Retail quirk: without an owner the range is read at guest address 1296.
  const float radius = *stats::statsActorCommonGetSearchRadius(JuiceStats(actor));
  ds::dsList2_s found;
  scene::_scenePinataSearchFindAllInClassWithPinataStatusFlags(actor->scene, actor, pos, 1, kClassPlant, 0, 0, &kSearchFlags, radius, 0, 0, 1, &found);
  int32_t count = weed.plantsToKill.listSize;
  uint8_t* entry = found.base;
  uint8_t* const end = found.top;
  while (count < params->maxWeeds && entry < end) {
    avatar::avatarInst_s* plant = BlockAvatar(entry);
    const int32_t mode = entityAvatarPinataBifPlantGetMode(plant);
    const bool dying = mode >= kPlantDyingFirst && mode <= kPlantDyingLast;
    if (dying || meAddPlantToList(plant, &weed.plantsConsidered) == 0) {
      --count;
    } else {
      meAddPlantToList(BlockAvatar(entry), &weed.plantsToKill);
    }
    ++count;
    entry += kAvatarBlockSize;
  }
  ds::dsList2Destruct(&found);
  ds::dsList2_s* route = &weed.plantsConsidered;
  while (static_cast<uint32_t>(route->listSize) > static_cast<uint32_t>(params->maxWeeds)) {
    const uint32_t size = route->blockSize;
    uint8_t* first = route->base;
    uint8_t* last = static_cast<uint8_t*>(route->top) - size;
    if (first < last) {
      std::memmove(first, first + size, static_cast<size_t>(last - first));
    }
    route->listSize = static_cast<uint16_t>(route->listSize + 0xFFFF);
    route->top = static_cast<uint8_t*>(route->top) - route->blockSize;
  }
}
DETIP_NATIVE(sub_824A4FC0, entityStrategyPinataAnimalIdWeed_meDoSearch);

// entityStrategyPinataAnimalIdWeedTick(strategy): a trapped weeder (body +1094) does something else. Heading to the
// start (91), it walks there and then looks for its first row (100). Weeding a row (100), it searches for weeds
// whenever it has moved more than a row step since the last search, pulls the next weed when it has none in hand,
// and walks the row: at its end it looks for the next row, and past the last row the route starts over (91). While
// pulling (169) it waits for the pull, then goes on with the row. With its goals done in 43 it does something else.
void entityStrategyPinataAnimalIdWeedTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalWeed_s& weed = strategy->_weed;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (BodyFlag(body, kBodyTrapped) != 0) {
    entityStrategyPinataAnimalInst_s* own = ActorStrategy(actor);
    entityStrategyPinataSelectorDoSomething(own, &own->_selector);
    return;
  }
  uint32_t reached = 0;
  // The walk ended with the goals done: false while it goes on; then the reached flag decides, a failed walk ending
  // the strategy (43).
  auto walkEnded = [&](bool* arrived) {
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0 || !GoalListEmpty(mind)) {
      return false;
    }
    *arrived = reached != 0;
    return true;
  };
  switch (strategy->subState) {
    case kStateDone:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kStateStart: {
      if (weed.tryStartPointNextTick != 0) {
        meHeadToStart(strategy);
        return;
      }
      weed.weeding = 0;
      bool arrived = false;
      if (!walkEnded(&arrived)) {
        return;
      }
      if (!arrived) {
        strategy->subState = kStateDone;
        return;
      }
      actor::actorMindInst_s* rowMind = MindThroughBody(Actor(strategy));
      strategy->subState = kStateRow;
      meLookNextRow(strategy, rowMind);
      weed.weeding = 0;
      return;
    }
    case kStateRow: {
      const WeedParams_s* params = ParamsGet<WeedParams_s>(strategy, kStrategyIdWeed);
      ml::mlVec here;
      avatar::avatarPosGet(actor, &here);
      if (!(Distance(here, weed.lastSearchPoint) <= params->rowStepX)) {
        entityStrategyPinataAnimalIdWeed_meDoSearch(strategy, &here);
        weed.lastSearchPoint = here;
      }
      if (weed.plantToKill == nullptr && weed.plantRemoved == 0 && weed.plantsToKill.top != weed.plantsToKill.base) {
        meDoWeeding(strategy);
      }
      if (weed.weeding != 0) {
        strategy->subState = kStatePulling;
        return;
      }
      bool arrived = false;
      if (!walkEnded(&arrived)) {
        return;
      }
      if (!arrived) {
        strategy->subState = kStateDone;
        return;
      }
      if (meLookNextRow(strategy, mind) != 0) {
        return;
      }
      strategy->subState = kStateStart;
      meInitialiseStartAndRoute(strategy);
      return;
    }
    case kStatePulling: {
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0 || !GoalListEmpty(mind)) {
        return;
      }
      actor::actorMindInst_s* rowMind = MindThroughBody(Actor(strategy));
      strategy->subState = kStateRow;
      meLookNextRow(strategy, rowMind);
      weed.weeding = 0;
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A4590, entityStrategyPinataAnimalIdWeedTick);

}  // namespace detip::native::entity
