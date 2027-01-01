#pragma once

// entity strategy, native: what the move, move to sleep, vertex path, garden, scout and look at files share (part move
// of the module): the pinata body's flag bytes they read by name, the actor's juice, stats and garden as the structures
// they are, the a star graph's nodes, and the reach of an animal that the original inlines in several places.

#include <cmath>
#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_move.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::strategy::move {

using ml::mlVec;
using ml::fpu::MulAdd;
using ml::fpu::Select;
using pinataactor::BodySize;
using pinataactor::StandSpace;

// The pinata body's flag bytes these files read (pinataactorBodyInst_s.flags; the guest's body offset less 0x410).
inline constexpr uint32_t kFlagWantsToPerch = 5;      // +1045
inline constexpr uint32_t kFlagOnPathAhead = 11;      // +1051 there is path left to walk
inline constexpr uint32_t kFlagResident = 13;         // +1053 (the move keeps to region 3 while it is set)
inline constexpr uint32_t kFlagHovers = 22;           // +1062 (pinataactor::kFlagAirborne)
inline constexpr uint32_t kFlagOnPath = 52;           // +1092
inline constexpr uint32_t kFlagClimbing = 56;         // +1096 climbing, or interacting at home
inline constexpr uint32_t kFlagLandsAfterMove = 63;   // +1103
inline constexpr uint32_t kFlagMoving = 67;           // +1107
inline constexpr uint32_t kFlagAtSleepSpot = 79;      // +1119
inline constexpr uint32_t kFlagNotRested = 80;        // +1120 (pinataactor::kFlagWantResident)
inline constexpr uint32_t kFlagNoLookAt = 88;         // +1128
inline constexpr uint32_t kFlagInGarden = 99;         // +1139
inline constexpr uint32_t kFlagRunning = 100;         // +1140
inline constexpr uint32_t kFlagTurnsWide = 120;       // +1160 the body turns in a circle to face its way
inline constexpr uint32_t kFlagStartFromRun = 141;    // +1181

// The juice's flags (pinatajuiceInst_s runtime.hasFlagsTo, guest juice +540).
inline constexpr uint32_t kJuiceCanFly = 0x2;
inline constexpr uint32_t kJuiceSleepsAtHomeShift = 11;

// The body's flag bytes.
inline uint8_t* BodyFlags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

inline uint8_t* ActorBodyFlags(avatar::avatarInst_s* actor) {
  return BodyFlags(ActorBody(actor));
}

using pinatajuice::JuiceOf;

// The stats behind the juice's stats unit (guest juice +48, its +0), or null.
inline stats::statsActorAnimal_s* JuiceStats(pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorAnimal_s>(static_cast<stats::statsCommon_s*>(juice->statsUnit->common));
}

// The stats of the pinata actor's own juice (guest actor +2768, its +0), or null.
inline stats::statsActorAnimal_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorAnimal_s>(pinataactor::OwnJuiceStats(actor));
}

// The juice says the animal can fly.
inline bool CanFly(avatar::avatarInst_s* actor) {
  return (JuiceOf(actor)->runtime.hasFlagsTo & kJuiceCanFly) != 0;
}

// The move types the body allows on the ground: 3 (walk or run) in the garden, else 2 running, 1 walking.
inline uint32_t GroundMoveMask(actor::actorBodyInst_s* body) {
  const uint8_t* flags = BodyFlags(body);
  if (flags[kFlagInGarden] != 0) {
    return 3;
  }
  return flags[kFlagRunning] != 0 ? 2u : 1u;
}

// The inlined "is tired" test of a mind's own actor: an animal or type 0 avatar (tag class 0 or 2) whose body's +1120
// flag is set; any other is taken as tired.
inline uint32_t IsTired(actor::actorMindInst_s* mind) {
  avatar::avatarInst_s* actor = mind->actor;
  const uint32_t tagClass = actor->_pinata.tagClass;
  uint32_t tired = 1;
  if ((tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr) {
    tired = ActorBodyFlags(actor)[kFlagNotRested];
  }
  return tired;
}

// The mind's surface costs adjusted (stage 1 support2 AdjustSurfaceCosts): boundaries crossed or not as asked, the
// reluctant surfaces crossed as the mind is willing, exterior surfaces by an animal that is not tired.
inline void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  const uint32_t willCrossReluctant = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces;
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), willCrossReluctant, crossBoundary, IsTired(mind) == 0 ? 1u : 0u);
}

// The scene of the garden the actor's juice is in (the juice's garden, its +0).
inline app::appScene_s* JuiceGardenScene(avatar::avatarInst_s* actor) {
  return garden::gardenMainGetScene(JuiceOf(actor)->garden);
}

// The first region of the region set with the given id (64 byte blocks of its region list), or null.
inline scene::sceneRegion_s* FindRegion(scene::sceneRegionWorkspace_s* regions, uint32_t id) {
  const ds::dsList2_s* list = scene::sceneRegionWorkspaceGetRegionList(regions);
  for (uint8_t* block = list->base; block < static_cast<uint8_t*>(list->top); block += list->blockSize) {
    auto* region = reinterpret_cast<scene::sceneRegion_s*>(block);
    if (scene::sceneRegionGetRegionId(region) == id) {
      return region;
    }
  }
  return nullptr;
}

// A node of an a star graph by its index.
inline astar::aStarNodeData_s* GraphNode(const astar::aStarData_s* graph, int32_t node) {
  return reinterpret_cast<astar::aStarNodeData_s*>(static_cast<uint8_t*>(graph->nodes) + static_cast<uint32_t>(node) * graph->nodeStride);
}

// The node index a node list entry holds (a u16 of the index shifted left once).
inline int32_t NodeListEntry(const astar::aStarNodeList_s* list, uint32_t index) {
  const uint8_t* block = static_cast<uint8_t*>(list->nodeList.base) + list->nodeList.blockSize * index;
  return static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(block) >> 1);
}

// The actor's path object (guest actor +908) and its search (+32), null when it has none.
inline scene::scenePathObject_s* PathObject(avatar::avatarInst_s* actor) {
  return actor->_pathObject.pathObject;
}

inline astar::aStarInst_s* PathSearch(avatar::avatarInst_s* actor) {
  scene::scenePathObject_s* object = PathObject(actor);
  return object != nullptr ? scene::scenePathObjectGetAStarInstance(object) : nullptr;
}

// The surface table of the actor's path search (guest +908, its +32, +52 on).
inline astar::aStarSurfaceTable_s* PathSurfaces(avatar::avatarInst_s* actor) {
  return &scene::scenePathObjectGetAStarInstance(PathObject(actor))->surfaces;
}

// The scene's pinata workspace (guest scene +0x4A00).
inline scene::scenePinata_s* PinataWorkspace(app::appScene_s* scene) {
  return app::appSceneGetPinata(scene);
}

}  // namespace detip::native::entity::strategy::move
