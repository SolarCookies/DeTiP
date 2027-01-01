#pragma once

// entity strategy, native: the functions of the animal move, move to sleep, vertex paths, garden, scout and look at
// files (one part of the module's declarations, gathered into entity_strategy.h when the module is done). Each is
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::astar {

struct aStarData_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::ds {

struct dsHandleUnit_s;
struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::scene {

struct sceneLookAt_s;

}  // namespace detip::native::scene

namespace detip::native::imap {

struct imapInst_s;

}  // namespace detip::native::imap

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;

}  // namespace detip::native::entity

namespace detip::native::entity {

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_move.cpp
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out);
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);
int32_t entityStrategyPinataAnimalMoveToActorX(entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* target);
int32_t entityStrategyPinataAnimalMoveToAvatarX(entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* avatar);
void entityStrategyPinataAnimalMoveAbort(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalMoveMeanderToDestinationEx(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* dest, float speed, float deviation, float finalStep, uint32_t unused, uint32_t moveMask, uint32_t walkFlag);
uint32_t entityStrategyPinataAnimalMoveMeanderToDestination(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* dest, float speed, float deviation, uint32_t unused, int32_t useBody, uint32_t walkFlag);
void entityStrategyPinataAnimalMove_meSetMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode);
void meMoveToDestination(entityStrategyPinataAnimalInst_s* strategy, float radius, uint32_t quick, uint32_t ignoreObstructions, uint32_t fromRun);
void meFlyToDestination(entityStrategyPinataAnimalInst_s* strategy, uint32_t quick);
void meWalkToDestination(entityStrategyPinataAnimalInst_s* strategy, uint32_t walkFlag, uint32_t ignoreObstructions, float radius);
void meInitMove(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t moveMask, const entityStrategyPinataAnimalMoveContext_s* context);
uint32_t meGetMoveTypeForPosition(const entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* actor, const ml::mlVec* pos);
uint32_t entityStrategyPinataAnimalMove_meGetMoveTypeForActor(const entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* target);
int32_t meIsDestinationFarEnoughToFly(avatar::avatarInst_s* actor, const ml::mlVec* pos);
int32_t entityStrategyPinataAnimalMove_meTryMovingAgain(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, float radius);
int32_t meHandleCompletedMove(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, int32_t completed, const ml::mlVec* pos, float radius);
int32_t meMoveCloseAfterFail(entityStrategyPinataAnimalInst_s* strategy);
int32_t meSelectDestinationSafe(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor);
int32_t entityStrategyPinataAnimalMove_meCanMatchMoveMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask);
int32_t entityStrategyPinataAnimalMoveContext_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalMoveContext_s* context);
int32_t entityStrategyPinataAnimalMove_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalMove_s* move);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_movetosleep.cpp
void entityStrategyPinataAnimalMoveToSleepInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalMoveToSleepTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalMove_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
int32_t meFindSleepingArea(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, imap::imapInst_s* map, ds::dsList2_s* cells);
ds::dsHandleUnit_s** meFindSleepingPerch(ds::dsHandleUnit_s** out, avatar::avatarInst_s* actor, uint32_t type, avatar::avatarInst_s* exclude);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_vertexpaths.cpp
void entityStrategyPinataAnimalVertexPathsInitApproach(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalVertexPathsTickApproach(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
int32_t entityStrategyPinataAnimalVertexPathCheckCanTurnAroundMidPath(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalVertexPathTurnAroundMidPath(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalVertexPathsGetOnNearest(entityStrategyPinataAnimalInst_s* strategy, uint32_t kind, uint32_t unused, ml::mlVec* out);
int32_t entityStrategyPinataAnimalVertexPathsGetOnSpecific(entityStrategyPinataAnimalInst_s* strategy, ds::dsHandleUnit_s* const* handle, uint32_t kind, uint32_t outward, ml::mlVec* out);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_garden.cpp
uint32_t entityStrategyPinataAnimalGardenMoveToRandomPoint(entityStrategyPinataAnimalInst_s* strategy, float minRadius, float maxRadius, uint32_t a, uint32_t b);
uint32_t entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out);
uint32_t entityStrategyPinataAnimalGardenMoveIntoGarden(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t retry);
uint32_t entityStrategyPinataAnimalGardenMoveToPointInGarden(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t a, uint32_t b, uint32_t retry);
uint32_t entityStrategyPinataAnimalGardenGetPosInPerimeter(avatar::avatarInst_s* actor, const ml::mlVec* pos, ml::mlVec* out, uint32_t narrowOnly);
uint32_t entityStrategyPinataAnimalGarden_meGetPosInPerimeter(avatar::avatarInst_s* actor, const ml::mlVec* pos, ml::mlVec* out, uint32_t wide);
int32_t entityStrategyPinataAnimalEgg_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEgg_s* egg);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_scout.cpp
int32_t entityStrategyPinataAnimalScoutTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* outSucceeded);
int32_t entityStrategyPinataAnimalScout_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);
uint32_t entityStrategyPinataAnimalScoutGenerateApproachPoint(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, ml::mlVec* outBlocked, const ml::mlVec* target, uint32_t mode);
int32_t entityPinataStrategyAnimalScout_Serialise(serialise::serialiseStream_s* stream, entityPinataStrategyAnimalScout_s* scout);
int32_t meIsAvatarAnObstruction(avatar::avatarInst_s* avatar);
uint32_t meGenerateScoutNodeList(entityStrategyPinataAnimalInst_s* strategy, astar::aStarNodeList_s** outScout, astar::aStarNodeList_s** outBlockage);
uint32_t meChooseRandomScoutNode(int32_t* outScout, int32_t* outBlocked, const astar::aStarNodeList_s* scoutList, const astar::aStarNodeList_s* blockageList, int32_t start);
uint32_t meGoToScoutPoint(entityStrategyPinataAnimalInst_s* strategy, int32_t scoutNode, int32_t blockedNode, int32_t start);
void meMakeScoutAndBlockageNodesAdjacentOnly(entityStrategyPinataAnimalInst_s* strategy, astar::aStarNodeList_s** scoutHolder, astar::aStarNodeList_s** blockageHolder, astar::aStarData_s* grid, const astar::aStarSurfaceTable_s* costs);
uint32_t meGetSharedAdjacentUnblockedNode(entityStrategyPinataAnimalInst_s* strategy, int32_t a, int32_t b, astar::aStarData_s* grid, const astar::aStarSurfaceTable_s* costs, int32_t* out);
uint32_t meSelectUnblockedStartingNodeWp(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const astar::aStarNodeList_s* candidates, int32_t start, int32_t alternative, const astar::aStarSurfaceTable_s* costs, float space);
uint32_t meFindNearestSafeNodeInTrap(entityMindPinataAnimalInst_s* mind, ml::mlVec* out, astar::aStarData_s* grid, int32_t node, const astar::aStarSurfaceTable_s* costs, float limit);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_lookat.cpp
void entityStrategyPinataAnimalLookAtClosestPointOnAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
void entityStrategyPinataAnimalLookAtTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalLookAtPos(entityStrategyPinataAnimalInst_s* strategy, Ptr<scene::sceneLookAt_s>* slot, const ml::mlVec* pos);
scene::sceneLookAt_s* meGetLookAtForPlayer(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor);
int32_t entityStrategyPinataAnimalLookAt_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalLookAt_s* lookAt);

}  // namespace detip::native::entity
