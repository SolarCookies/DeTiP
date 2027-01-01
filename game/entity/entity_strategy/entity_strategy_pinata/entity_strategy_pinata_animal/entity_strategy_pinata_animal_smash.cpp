// entity_strategy_pinata_animal_smash, native: an animal smashing an opponent with projectiles: the fight is set up
// both ways, the projectile assets loaded, then the animal taunts, attacks and is hit.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_access.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/tags/tags_save.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The smash's modes.
constexpr int32_t kModeApproach = 1;
constexpr int32_t kModeTaunt = 2;
constexpr int32_t kModeAttack = 3;
constexpr int32_t kModeDone = 4;
constexpr int32_t kModeHit = 5;

constexpr uint32_t kCanSmash = 0x1;          // the juice's runtime flags: the animal can smash
constexpr int32_t kFightStateReady = 8;
constexpr int32_t kRuffianTypeHitFirst = 2;  // a ruffian (tags 390 to 393) of this type starts by being hit
constexpr float kTurnSpeed = 2.0f;           // 0x820E6F80

// The approach search.
constexpr uint32_t kBodyUsesTrapNodes = 1094;  // a flag byte: the approach is looked for among the mind's trap nodes
constexpr uint32_t kRegionGarden = 3;
constexpr int32_t kTagClassFirstBig = 5;  // classes 5 and 6 measure their front by their extent
constexpr int32_t kTagClassLastBig = 6;
constexpr uint32_t kSearchSteps = 8;
constexpr float kMinApproach = 16.0f;                                // 0x8200843C
constexpr float kApproachSlack = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kSector = std::bit_cast<float>(0x3EB2B8C2u);         // 0x82161A4C: 20 degrees

avatar::avatarInst_s* Opponent(avatar::avatarInst_s* actor) {
  return support::supportPinataMsg_Send_GetOpponent(actor);
}

// The projectile assets of tag loaded into the smash's load unit.
void LoadProjectileAssets(int32_t tag, asset::assetDbPackageManagerLoadUnit_s* unit, uint32_t forceSync, int32_t netSync) {
  char name[128];
  uint8_t aid[asset::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerInitLoadUnit(unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, forceSync, netSync);
}

// The hit mode, as Begin and Tick inline it: turn to the opponent, play the hit transition and wait to stand.
void EnterHitMode(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  avatar::avatarInst_s* opponent = Opponent(actor);
  strategy->_smash.mode = kModeHit;
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, opponent, kTurnSpeed);
  AddTransitionGoal(mind, kTransitionHit);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

// The smash over: the opponent asked for (the answer is dropped), the done mode, the projectile assets freed.
void EndSmash(entityStrategyPinataAnimalInst_s* strategy) {
  Opponent(Actor(strategy));
  strategy->_smash.mode = kModeDone;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
}

}  // namespace

// entityStrategyPinataAnimalSmashFindApproachPosition(strategy, out, target): where the animal stands to smash the
// target, with its own A* effect taken out meanwhile. With the body's trap node flag, the first clear node of the
// mind's trap nodes sorted by distance from the target (past both stand apart distances); otherwise a spot in the
// garden region found by the sector search around the target, starting from the target's yaw to the animal, between
// its front distance (at least 16) and that plus the body's width. Without one the animal stays where it is.
void entityStrategyPinataAnimalSmashFindApproachPosition(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = Actor(strategy);
  uint32_t found = 0;
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* surfaceTable = scene::scenePathObjectGetSurfaceTable(actor->_pathObject.pathObject);
  const float ownApart = support::supportPinataFightGetStandApartDistance(actor);
  const float targetApart = support::supportPinataFightGetStandApartDistance(target);
  const float apart = targetApart + ownApart;
  ml::mlVec position;
  ml::mlVec targetPosition;
  avatarPosGet(actor, &position);
  avatarPosGet(target, &targetPosition);

  const actor::actorBodyInst_s* standBody = ActorBody(actor);
  const float radius = pinataactor::BodySize(standBody);
  const float frontReach = pinataactor::StandSpace(standBody);
  pinataobj::pinataobjAffectAStar(actor, 0);

  if (BodyFlag(body, kBodyUsesTrapNodes) != 0) {
    astar::aStarNodeList_s* list = nullptr;
    support::supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(&list, mind->_trapped.trapNodes, &targetPosition, apart);
    auto* end = reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(list->nodeList.top));
    for (auto* entry = reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(list->nodeList.base)); entry < end && found == 0; ++entry) {
      const uint32_t node = static_cast<uint32_t>(*entry) >> 1;
      actor::actorBodyInst_s* nodeBody = ActorBody(actor);
      const astar::aStarSurfaceTable_s* nodeSurfaces = scene::scenePathObjectGetSurfaceTable(actor->_pathObject.pathObject);
      const ml::mlVec* nodePosition = entitySceneAStarNodePosition(scene, node);
      *out = *nodePosition;
      const float clearRadius = static_cast<const avatar::avatarInst_s*>(nodeBody->actor)->scale.z * nodeBody->radius;
      if (entitySceneAStarIsPositionRadiusAllClear(actor->scene, out, clearRadius, nodeSurfaces) != 0) {
        found = 1;
      }
    }
    ds::dsList2Destruct(&list->nodeList);
    gl::glMemFree(list);
  } else {
    float yaw = 0.0f;
    ml::mlVecGetYawTo(&targetPosition, &position, &yaw);
    const int32_t tagClass = support::supportPinataTagClassify(Tag(target));
    const uint32_t useExtent = (tagClass >= kTagClassFirstBig && tagClass <= kTagClassLastBig) ? 1u : 0u;
    const float front = support::supportPinataAvatarFrontGetDistanceForActor(actor, target, useExtent);
    const float nearest = std::max(front, kMinApproach);
    const float wide = radius * 2.0f + nearest + kApproachSlack;
    const float farthest = std::max(apart, wide);
    const scene::sceneRegion_s* region = entitySceneFindRegion(garden::gardenMainGetScene(JuiceOf(actor)->garden), kRegionGarden);
    found = support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &targetPosition, yaw, kSector, kSearchSteps, nearest, farthest, radius, frontReach, region, nullptr, out, 0, 1, 0, surfaceTable, 0);
  }
  if (found == 0) {
    *out = position;
  }
  pinataobj::pinataobjAffectAStar(actor, 1);
}
DETIP_NATIVE(sub_824B23E0, entityStrategyPinataAnimalSmashFindApproachPosition);

// entityStrategyPinataAnimalSmashBegin(strategy): for an animal that can smash, the animal and its target made the
// opponents of one another, the animal turned to it, the stats' projectile tag noted and its assets loaded; a ruffian
// of the hit first type starts hit, any other approaches. 1 once begun, else 0.
int32_t entityStrategyPinataAnimalSmashBegin(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = strategy->_smash.target;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kCanSmash) == 0) {
    return 0;
  }
  support::supportPinataMsg_Send_SetOpponent(actor, target);
  support::supportPinataMsg_Send_SetOpponent(target, actor);
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, target, kTurnSpeed);
  const int32_t tag = statsCommonGetProjectileTag(Stats(actor));
  strategy->_smash.attempts = 0;
  strategy->_smash.projectileTag = tag;
  LoadProjectileAssets(tag, &strategy->_smash.loadUnit.unit, 0, 1);
  const int32_t actorTag = Tag(actor);
  if (actorTag >= 390 && actorTag <= 393 && scenecontrol::entitySceneControlPinataRuffiansGetRuffianType(actor) == kRuffianTypeHitFirst) {
    EnterHitMode(strategy);
    return 1;
  }
  Opponent(Actor(strategy));
  strategy->_smash.mode = kModeApproach;
  return 1;
}
DETIP_NATIVE(sub_824B1F98, entityStrategyPinataAnimalSmashBegin);

// entityStrategyPinataAnimalSmashTick(strategy, outContinue): by mode, with outContinue set to 1. Approach: once the
// assets are in and the goals ran out, a ready (or idle) opponent is turned to and taunted. Attack: a ready opponent
// takes the fight state and the animal approaches again for another attempt. Hit: once the goals ran out, hit again.
// Without an opponent the smash ends. 1 once it is over, else 0.
int32_t entityStrategyPinataAnimalSmashTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* outContinue) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  avatar::avatarInst_s* opponent = Opponent(actor);
  const int32_t fightState = support::supportPinataMsg_Send_GetFightState(actor);
  const int32_t mode = strategy->_smash.mode;
  *outContinue = 1;
  switch (mode) {
    case kModeApproach:
      if (opponent == nullptr) {
        EndSmash(strategy);
        return 1;
      }
      if (asset::assetDbPackageManagerIsUnitLoaded(&strategy->_smash.loadUnit.unit) == 0 || !GoalListEmpty(mind)) {
        return 0;
      }
      if (fightState != kFightStateReady && fightState != 0) {
        return 0;
      }
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, opponent, kTurnSpeed);
      AddTransitionGoal(mind, kTransitionTaunt);
      entityStrategyPinataAnimalSmash_meSetMode(strategy, kModeTaunt);
      return 0;
    case kModeAttack:
      if (opponent == nullptr) {
        EndSmash(strategy);
        return 1;
      }
      if (fightState != kFightStateReady) {
        return 0;
      }
      support::supportPinataMsg_Send_SetFightState(actor, 1);
      Opponent(Actor(strategy));
      strategy->_smash.mode = kModeApproach;
      ++strategy->_smash.attempts;
      return 0;
    case kModeDone:
      return 1;
    case kModeHit:
      if (!GoalListEmpty(mind)) {
        return 0;
      }
      if (opponent == nullptr) {
        EndSmash(strategy);
        return 1;
      }
      EnterHitMode(strategy);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824B2150, entityStrategyPinataAnimalSmashTick);

// entityStrategyPinataAnimalSmashAvatarRemoved(strategy, avatar): the target forgotten when it is the avatar removed,
// and the animal's opponent cleared when that was it.
void entityStrategyPinataAnimalSmashAvatarRemoved(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (avatar != strategy->_smash.target) {
    return;
  }
  strategy->_smash.target = nullptr;
  if (Opponent(actor) == avatar) {
    support::supportPinataMsg_Send_SetOpponent(actor, nullptr);
  }
}
DETIP_NATIVE(sub_824B2378, entityStrategyPinataAnimalSmashAvatarRemoved);

// entityStrategyPinataAnimalSmash_meSetMode(strategy, mode): the mode and its goals. Taunt: turn to the opponent, fight,
// then attack. Done: the projectile assets freed. Hit: turn to the opponent, the hit transition and a wait to stand.
// Always 1.
int32_t entityStrategyPinataAnimalSmash_meSetMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  avatar::avatarInst_s* opponent = Opponent(actor);
  strategy->_smash.mode = mode;
  if (mode == kModeTaunt) {
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, opponent, kTurnSpeed);
    AddTransitionGoal(mind, kTransitionFight);
    entityStrategyPinataAnimalSmash_meSetMode(strategy, kModeAttack);
  } else if (mode == kModeDone) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
  } else if (mode == kModeHit) {
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, opponent, kTurnSpeed);
    AddTransitionGoal(mind, kTransitionHit);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  }
  return 1;
}
DETIP_NATIVE(sub_824B26D8, entityStrategyPinataAnimalSmash_meSetMode);

// entityStrategyPinataAnimalSmash_Serialise(stream, smash): mode, target, attempts, projectileTag (488 bytes on the
// guest); a read stream loads the projectile assets again.
int32_t entityStrategyPinataAnimalSmash_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalSmash_s* smash) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalSmash_s)));
  serialise::RWIntLeaveSuccess(stream, &smash->mode, "mode");
  serialise::RWPointer(stream, &smash->target, "target");
  serialise::RWInt(stream, &smash->attempts, "attempts");
  serialise::RWTagLeaveSuccess(stream, &smash->projectileTag, "projectileTag");
  if (stream->streamType == serialise::kStreamRead) {
    LoadProjectileAssets(smash->projectileTag, &smash->loadUnit.unit, 1, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_824B27F8, entityStrategyPinataAnimalSmash_Serialise);

}  // namespace detip::native::entity
