#pragma once

// entity strategy, native: what the id06 part's strategy files share (HelperGiveProp to Move in the strategy id files):
// the pinata body flags they read by name, the timers they run down, the stats fields past what stats_types.h pins,
// the slots of the influence map system, the animal's diet and the food source claims the hunt and the feeding ground
// eat share, and the meander most of them start with. The juice, stats, body flag and reach helpers are the move part's
// (entity_strategy_support_move.h), kept here as well because that header cannot be included beside the actor's
// pending headers yet; the two go together when the module is merged.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id06.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/avatar/avatar_types.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/ds/ds_list.h"
#include "game/stats/stats_types.h"
#include "game/imap/imap_types.h"
#include "game/imap/imap.h"
#include "game/obj/obj.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::strategy::id06 {

using ml::mlVec;
using ml::fpu::MulAdd;
using ml::fpu::Select;
using pinataactor::StandSpace;

// The pinata body's flag bytes (pinataactorBodyInst_s.flags).
inline uint8_t* BodyFlags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

inline uint8_t* ActorBodyFlags(avatar::avatarInst_s* actor) {
  return BodyFlags(ActorBody(actor));
}

using pinatajuice::JuiceOf;

// The stats of the pinata actor's own juice (guest actor +2768, its +0), or null.
inline stats::statsActorAnimal_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorAnimal_s>(pinataactor::OwnJuiceStats(actor));
}

// The juice's flags (pinatajuiceInst_s runtime.hasFlagsTo, guest juice +540).
inline constexpr uint32_t kJuiceHunts = 0x1;           // a predator; also what a hunt may take
inline constexpr uint32_t kJuiceCanFly = 0x2;
inline constexpr uint32_t kJuiceFeedingGround = 0x4;  // the animal eats in a feeding ground

inline uint32_t JuiceFlags(avatar::avatarInst_s* actor) {
  return JuiceOf(actor)->runtime.hasFlagsTo;
}

// The pinata body flags this header names too (move part's names).
inline constexpr uint32_t kFlagHovers = 22;      // +1062 (pinataactor::kFlagAirborne)
inline constexpr uint32_t kFlagClimbing = 56;    // +1096 climbing, or on a path
inline constexpr uint32_t kFlagLandsAfterMove = 63;  // +1103
inline constexpr uint32_t kFlagNotRested = 80;   // +1120 (pinataactor::kFlagWantResident)
inline constexpr uint32_t kFlagInGarden = 99;    // +1139
inline constexpr uint32_t kFlagRunning = 100;    // +1140

// The move types the body allows on the ground: 3 (walk or run) in the garden, else 2 running, 1 walking.
inline uint32_t GroundMoveMask(actor::actorBodyInst_s* body) {
  const uint8_t* flags = BodyFlags(body);
  if (flags[kFlagInGarden] != 0) {
    return 3;
  }
  return flags[kFlagRunning] != 0 ? 2u : 1u;
}

// The animal's size: its body's actor's scale (z, guest actor +184) times the body's radius (+1012).
inline float BodySize(actor::actorBodyInst_s* body) {
  return static_cast<avatar::avatarInst_s*>(body->actor)->scale.z * body->radius;
}

// The relations of a type the actor's juice keeps (dsListIterateAll with meCountById over the juice's relation
// units, guest juice +532).
inline uint32_t CountRelations(avatar::avatarInst_s* actor, uint32_t type) {
  pinatajuice::pinatajuiceRelationQuery_s query{};
  query.type = type;
  query.result = 0;
  ds::dsListIterateAll(JuiceOf(actor)->juiceRelations.units, pinatajuice::meCountById, &query);
  return query.result;
}

// The relation type of a parent (pinatajuice relations).
inline constexpr uint32_t kRelationParent = 3;

// The surface table of the actor's path search (guest actor +908, its +32, +52 on): the astar filter of the influence
// map searches.
inline const astar::aStarSurfaceTable_s* PathSurfaces(avatar::avatarInst_s* actor) {
  return scene::scenePathObjectGetSurfaceTable(actor->_pathObject.pathObject);
}

// The pinata body's flag bytes these files read (pinataactorBodyInst_s.flags; the guest's body offset less 0x410).
inline constexpr uint32_t kFlagHunted = 12;          // +1052 the animal is being hunted (or held in the air)
inline constexpr uint32_t kFlagResident = 13;        // +1053 (pinataactor::kFlagResident): tired to the sleeping ground, lets a just for fun hunt go on
inline constexpr uint32_t kFlagBusyA = 18;           // +1058
inline constexpr uint32_t kFlagHoldsInAir = 21;      // +1061
inline constexpr uint32_t kFlagFrozen = 24;          // +1064
inline constexpr uint32_t kFlagDirected = 36;        // +1076 the player directs the animal
inline constexpr uint32_t kFlagFeeding = 51;         // +1091 set while the feeding ground eat runs
inline constexpr uint32_t kFlagFed = 72;             // +1112
inline constexpr uint32_t kFlagSleepy = 84;          // +1124
inline constexpr uint32_t kFlagSleptOnGround = 85;   // +1125 the animal has been to its sleeping ground
inline constexpr uint32_t kFlagInFocus = 115;        // +1155 the player focuses on the animal
inline constexpr uint32_t kFlagCanAnswerCall = 150;  // +1190

// The sub state a strategy ends in when it is interrupted.
inline constexpr int32_t kSubStateInterrupted = 48;

// A strategy id's goals (actorMindGoalId_e) as the strategies add them by number.
inline constexpr uint32_t kGoalClimbAround = actor::actorMindGoalId_ClimbAround;
inline constexpr uint32_t kGoalGetStanding = actor::actorMindGoalId_GetStanding;
inline constexpr uint32_t kGoalGetStandingQuick = actor::actorMindGoalId_GetStandingQuick;
inline constexpr uint32_t kGoalLandAnywhere = actor::actorMindGoalId_LandAnywhere;

// The tag classes the strategies tell apart (avatarInst_s _pinata.tagClass): animals (0) and type 2 avatars.
inline constexpr uint32_t kTagClassAnimal = 0;
inline constexpr uint32_t kTagClassType2 = 2;

using entity::DoSomething;
using entity::TryToDo;

// A timer run down by the actor's step, never below 0 (the original's fsel). The time left.
inline float RunDown(float* timer, const avatar::avatarInst_s* actor) {
  const float left = *timer - actor->_timer.secs;
  *timer = std::max(left, 0.0f);
  return *timer;
}

// The inlined "is rested" test: an animal or type 2 avatar whose body's +1120 flag is clear.
inline bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t tagClass = actor->_pinata.tagClass;
  return (tagClass == kTagClassAnimal || tagClass == kTagClassType2) && ActorBody(actor) != nullptr && ActorBodyFlags(actor)[kFlagNotRested] == 0;
}

// The radius a meander keeps within: the stats' wander radius (the movement's meander record), 16 at least. Retail
// quirk: without stats the original reads guest address 1128; natively that is taken as 0.
inline float WanderRadius(avatar::avatarInst_s* actor) {
  constexpr float kMinRadius = 16.0f;  // 0x8200843C
  stats::statsActorAnimal_s* stats = ActorStats(actor);
  float radius = stats != nullptr ? *stats::statsActorAnimalGetWanderRadius(stats) : 0.0f;
  radius = std::max(radius, kMinRadius);
  return radius;
}

// The meander the influence map strategies start with: the default astar avoidance, then a meander to dest at a speed
// of the base plus 0.3 times a random unit, within the wander radius, by the moves the body allows on the ground.
inline uint32_t MeanderToDestination(entityStrategyPinataAnimalInst_s* strategy, const mlVec* dest, float speedBase) {
  constexpr float kSpeedRange = std::bit_cast<float>(0x3E999998u);  // 0x82161A50: 0.3 less an ulp or two
  support::supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(Mind(strategy));
  const float unit = actor::RandomUnit();
  avatar::avatarInst_s* actor = Actor(strategy);
  const float radius = WanderRadius(actor);
  const uint32_t moveMask = GroundMoveMask(ActorBody(actor));
  const float speed = speedBase + unit * kSpeedRange;
  return entityStrategyPinataAnimalMoveMeanderToDestinationEx(strategy, dest, speed, 0.0f, radius, 0, moveMask, 0);
}

// The meander's slowest speed (the guest's data word at 0x82BF7BF8, 0.85).
inline constexpr float kMeanderSpeedBase = std::bit_cast<float>(0x3F59999Au);

// An influence map slot of the imap system by its handle (the mind's mapHandle): its user count and its map.
inline imap::imapSystemMapEntry_s* IMapEntry(uint32_t handle) {
  const ds::dsList_s* list = imap::imapSystemGetWorkspace()->maps->dataList;
  return reinterpret_cast<imap::imapSystemMapEntry_s*>(static_cast<uint8_t*>(list->base) + list->blockSize * handle);
}

// The Eat requirement an animal eats and hunts by: its own (requirement set 2) for a grown animal or one of
// requirement tag 32 or 29, else the game's babyeatreq; null when it has no requirements unit.
inline const requirements::reqAnimal_Structure_s* Diet(avatar::avatarInst_s* actor) {
  constexpr int32_t kOwnDietTagA = 32;
  constexpr int32_t kOwnDietTagB = 29;
  constexpr uint32_t kRequirementEat = 2;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const requirements::requirementsManagerUnit_s* unit = juice->requirementsUnit;
  bool own = static_cast<avatar::avatarInst_s*>(juice->avatar)->_pinata.isMature != 0;
  if (!own && unit != nullptr) {
    own = unit->tag == kOwnDietTagA || unit->tag == kOwnDietTagB;
  }
  if (!own) {
    return requirements::requirementsGetWorkspace()->defaultRequirement;
  }
  return unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[kRequirementEat]) : nullptr;
}

// A food source's reference count (five bits at 0x0F800000 of its flags) raised by one.
inline void FoodSourceAddReference(scene::scenePinataFoodSource_s* source) {
  const uint32_t flags = source->flags;
  source->flags = (flags & ~scene::kFoodSourceRefCount) | (((flags & 0xFF800000u) + 0x00800000u) & scene::kFoodSourceRefCount);
}

// A food source both valid and enabled (held and edible).
inline bool FoodSourceUsable(const scene::scenePinataFoodSource_s* source) {
  return (source->flags & scene::kFoodSourceValid) != 0 && (source->flags & scene::kFoodSourceEnabled) != 0;
}

// The food source types the claims test (the top four bits of its flags).
inline constexpr uint32_t kFoodSourceTypeAnimal = 0x20000000u;

// objMsg_e 286: a food claimed by an eater (null to let it go).
struct entityStrategyMsgClaimFood_s {
  obj::objMsg_s header;
  uint32_t claimed;  // the eater in the original; the receivers only test it, as a value
};

// The food of a source claimed by eater, or let go with null: an animal is marked hunted or not, the source's eater
// set, and the food told (message 286).
inline void ClaimFood(scene::scenePinataFoodSource_s* source, avatar::avatarInst_s* eater) {
  constexpr uint32_t kMsgClaimFood = 286;
  avatar::avatarInst_s* food = source->avatar;
  if ((source->flags & scene::kFoodSourceType) == kFoodSourceTypeAnimal) {
    ActorBodyFlags(food)[kFlagHunted] = eater != nullptr ? 1 : 0;
  }
  source->claimedBy = eater;
  entityStrategyMsgClaimFood_s msg;
  obj::objMsgInit(&msg.header, kMsgClaimFood);
  msg.claimed = eater != nullptr ? 1 : 0;
  actor::SendMsg(food, &msg.header);
}

// A message that only carries one word after its id (the plain messages these strategies send and ask).
struct entityStrategyMsgWord_s {
  obj::objMsg_s header;
  uint32_t value;
};

// A message that carries an avatar (the sender or what it is about).
struct entityStrategyMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// The avatar the "going away" messages (160, 316, 317) carry at +4.
inline avatar::avatarInst_s* MsgAvatar(obj::objMsg_s* msg) {
  return reinterpret_cast<entityStrategyMsgAvatar_s*>(msg)->avatar;
}

// A Wait goal (85) of the same time at both ends, as several strategies add it.
inline actor::actorMindGoal_s* AddWaitSeconds(actor::actorMindInst_s* mind, float seconds) {
  return AddWaitGoal(mind, seconds, seconds);
}

// The LandAnywhere goal (43) most strategies land with: within timeOut seconds, any fly region (3), on any surface.
inline actor::actorMindGoal_s* AddLandAnywhere(actor::actorMindInst_s* mind, float timeOut, uint32_t runOnlyIfLastGoalFailed) {
  constexpr int32_t kFlyRegionAny = 3;
  actor::actorMindGoal_s* goal = AddGoal(mind, kGoalLandAnywhere);
  auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(goal);
  land->extra.timeOutTimer = timeOut;
  land->extra.runOnlyIfLastGoalFailed = runOnlyIfLastGoalFailed;
  land->extra.canLandOnReluctantSurface = 0;
  land->extra._common.flyRegion = kFlyRegionAny;
  return goal;
}

}  // namespace detip::native::entity::strategy::id06
