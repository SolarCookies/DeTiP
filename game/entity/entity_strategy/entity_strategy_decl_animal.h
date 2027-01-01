#pragma once

// entity strategy, native: the functions of the pinata animal strategy class (entity_strategy_pinata_animal.cpp), the
// selectors (entity_strategy_pinata_selector.cpp, the animal's main and sub selectors) and the controller, herd,
// resident, response, proximity, parent, move request and talk to player files (one part of the module's
// declarations, gathered into entity_strategy.h when the module is done). Each is marked with its guest symbol where
// it is defined.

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

namespace detip::native::actor {

struct actorMindInst_s;
struct actorStrategyInst_s;

}  // namespace detip::native::actor

namespace detip::native::obj {

struct objFunc_s;
struct objInst_s;
struct objParams_s;
struct objSizeInfo_s;

}  // namespace detip::native::obj

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataBuilderInst_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The static strategy tables the selectors are built on (guest .data: the entries from 82BC0EF8 on and their static
// runtime records from 83DBE25C on). Native only: entity_strategy_tables.cpp builds them.
enum entityStrategyPinataAnimalTableId_e : uint32_t {
  kStrategyTableMain,
  kStrategyTablePointToPoint,
  kStrategyTableRecreation,
  kStrategyTablePest,
  kStrategyTableSubGarden,
  kStrategyTablePlay,
};

entityStrategyPinataSelectorEntry_s* entityStrategyPinataAnimalTableEntries(entityStrategyPinataAnimalTableId_e table);
entityStrategyPinataSelectorStatic_s* entityStrategyPinataAnimalTableStatic(entityStrategyPinataAnimalTableId_e table);

// MeIgnoreBlockTimeNextTryToDo (the strategies' file static at 0x83DBE278): set, the next TryToDo ignores the block
// time. Native only.
uint32_t& entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo();

// entityStrategyPinataAnimalParams_s: what a pinata animal strategy is made from (1096 bytes on the guest;
// entityStrategyPinataAnimal_meInstConstruct reads it).
inline constexpr uint32_t kStrategyTableAssets = 4;
inline constexpr uint32_t kStrategyAidTextSize = 128;

struct entityStrategyPinataAnimalParams_s {
  actor::actorStrategyParams_s _strategy;                       // +0x000 (its objParams_s scene at +140)
  char tableAids[kStrategyTableAssets][kStrategyAidTextSize];   // +0x240 the assets of the strategy's _table, in its order
  float surfaceHappinessInterval;                               // +0x440 the surface happiness tick's interval
  uint8_t unknown_444[4];                                       // +0x444
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStrategyPinataAnimalParams_s) == 1096);
#endif

// entityStrategyPinataAnimalInstSeed_s: a seed the animal planted (20 bytes, its serialiser): its node in a list and
// where it is.
struct entityStrategyPinataAnimalInstSeed_s {
  ds::dsLinkedListNode_s node;  // +0x00
  ml::mlVec position;           // +0x08
};

// entityStrategyPinataAnimalResponseRow_s: the weights of an animal's responses to being attacked (20 bytes).
struct entityStrategyPinataAnimalResponseRow_s {
  float injury;
  float special;
  float rampage;
  float gems;
  float leave;
};

// entityStrategyPinataAnimalResponse_s: the ten rows of responses (200 bytes).
inline constexpr uint32_t kResponseRows = 10;

struct entityStrategyPinataAnimalResponse_s {
  entityStrategyPinataAnimalResponseRow_s rows[kResponseRows];
};

// entity_strategy_pinata/entity_strategy_pinata_selector.cpp
void entityStrategyPinataSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector, const entityStrategyPinataSelectorDesc_s* desc, entityStrategyPinataSelectorEntryInst_s* runtime);
void entityStrategyPinataSelectorDestruct(entityStrategyPinataSelector_s* selector);
void entityStrategyPinataSelectorTick(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector);
int32_t entityStrategyPinataSelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);
int32_t entityStrategyPinataSelectorSelect(entityStrategyPinataSelector_s* selector, entityStrategyPinataAnimalInst_s* strategy, int32_t* outId);
void entityStrategyPinataSelectorGotoWait(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);
int32_t meBuildCanDoTable(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntryInst_s* runtime, uint32_t* outTotal);
uint32_t entityStrategyPinataSelector_mePickByWeight(avatar::avatarInst_s* actor, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntryInst_s* runtime, uint32_t total, uint32_t pick);
int32_t entityStrategyPinataAnimalTrappedAttract_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalTrappedAttract_s* trapped);
int32_t entityStrategyPinataAnimalTrappedByGate_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalTrappedByGate_s* trapped);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector.cpp and the sub selectors' files
void entityStrategyPinataAnimalSelectorTryToDo(scenecontrol::entitySceneControlPinataBuilderInst_s* builder);
void entityStrategyPinataAnimalSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene);
void entityStrategyPinataAnimalSelectorBlockStrategyForTime(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, float time);
void entityStrategyPinataAnimalPointToPointSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene);
void entityStrategyPinataAnimalRecreationSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene);
void entityStrategyPinataAnimalPestSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene);
void entityStrategyPinataAnimalSubGardenSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene);
void entityStrategyPinataAnimalPlaySelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_controller.cpp, _herd.cpp, _parent.cpp, _resident.cpp,
// _response.cpp, _proximity.cpp, _moverequest.cpp and _talktoplayer.cpp
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);
const void* entityStrategyPinataAnimalGetController(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalTakeController(entityStrategyPinataAnimalInst_s* strategy, void* controller);
entityStrategyPinataSelector_s* entityStrategyPinataAnimalGetSelector(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetSelectorTargetAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
const uint32_t* entityStrategyPinataAnimalGetUnhandledInterrupts(const entityStrategyPinataAnimalInst_s* strategy);
avatar::avatarInst_s* entityStrategyPinataAnimalGetNowTarget(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetNowTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target);
int32_t entityStrategyPinataAnimalGetDirectedCurrentType(const entityStrategyPinataAnimalInst_s* strategy);
avatar::avatarInst_s* entityStrategyPinataAnimalGetDirectedCurrentTarget(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetApproachGardenMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode);
uint32_t* entityStrategyPinataAnimalHealIsCurrent(entityStrategyPinataAnimalInst_s* strategy);
uint32_t* entityStrategyPinataAnimalTinkerJob(entityStrategyPinataAnimalInst_s* strategy);
avatar::avatarInst_s* entityStrategyPinataAnimalGetTinkerInterrupted(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetTinkerInterrupted(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
uint32_t* entityStrategyPinataAnimalTinkerIsCurrent(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetHome(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home);
avatar::avatarInst_s* entityStrategyPinataAnimalGetHome(const entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalGetHomeState(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetHomeState(entityStrategyPinataAnimalInst_s* strategy, int32_t state);
avatar::avatarInst_s* entityStrategyPinataAnimalGetHomeTarget(const entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetHomeTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target);
Ptr<ds::dsHandleUnit_s>* entityStrategyPinataAnimalGetHomeHandle(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalResetHomeWalk(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalSetHomeWalkToFreeSpaceOnExit(entityStrategyPinataAnimalInst_s* strategy, uint32_t walk);
int32_t entityStrategyPinataAnimalGetSubState(const avatar::avatarInst_s* actor);
void entityStrategyPinataAnimalSetPriorityNextStrategy(avatar::avatarInst_s* actor, int32_t id);
int32_t entityStrategyPinataAnimalHerd_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalHerd_s* herd);
void entityStrategyPinataAnimalParentTick(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalParentIsAtHome(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalParentIsMating(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalParentIsWithBaby(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalParent_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalParent_s* parent);
int32_t entityStrategyPinataAnimalResidentCanBecomeResident(entityStrategyPinataAnimalInst_s* strategy, int32_t force);
int32_t entityStrategyPinataAnimalResponseRow_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalResponseRow_s* row);
int32_t entityStrategyPinataAnimalResponse_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalResponse_s* response);
void entityStrategyPinataAnimalProximityTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalMoveRequestCompleted(entityStrategyPinataAnimalInst_s* strategy, int32_t succeeded);
int32_t entityStrategyPinataAnimalMoveRequestInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalMoveRequestInst_s* request);
int32_t entityStrategyPinataAnimalTalkToPlayerTick(entityStrategyPinataAnimalInst_s* strategy);
void meTurnToCamera(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind);
int32_t entityStrategyPinataAnimalTalkToPlayer_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalTalkToPlayer_s* talk);

// entity_strategy_pinata/entity_strategy_pinata_animal.cpp: the class
void entityStrategyPinataAnimal_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStrategyPinataAnimalClassFuncGet();
int32_t entityStrategyPinataAnimal_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStrategyPinataAnimal_meInstDestruct(obj::objInst_s* inst);
int32_t entityStrategyPinataAnimalMate(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* other, uint32_t flag);
void entityStrategyPinataAnimal_meInitialiseStrategy(actor::actorStrategyInst_s* strategy, uint32_t id, uint32_t previousId);
void entityStrategyPinataAnimal_meReleaseStrategy(actor::actorStrategyInst_s* strategy, uint32_t id, uint32_t nextId);
void entityStrategyPinataAnimal_meTickSurfaceHappiness(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimal_meTick(actor::actorStrategyInst_s* strategy);

// The class's getter handed to the object factory's class table (class 111) and its instance serialiser to the
// serialise module (node type 10111). Native only, unmarked; each runs once before the first such object or load.
void entityStrategyPinataAnimalClassFuncGetInstall();
void entityStrategyPinataAnimalSerialiseInstall();

// entity_strategy_pinata/entity_strategy_pinata_animal.cpp: the saves of the strategy parts it holds
int32_t entityStrategyPinataAnimalPestPoisonAnimal_Serialise(serialise::serialiseStream_s* stream, Ptr<fx::effectPinataVampire>* poison);
int32_t entityStrategyPinataAnimalExercise_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalExercise_s* exercise);
int32_t entityStrategyPinataAnimalProximity_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalProximity_s* proximity);
int32_t entityStrategyPinataAnimalSelectorTargets_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalSelectorTargets_s* targets);
int32_t entityStrategyPinataAnimalSharedPersistentData_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalSharedPersistentData_s* shared);
int32_t entityStrategyPinataAnimalInstNowNext_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInstNowNext_s* nowNext);
int32_t entityStrategyPinataAnimalInstSeed_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInstSeed_s* seed);
int32_t entityStrategyPinataAnimalHelperInteractWithAnimal_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalHelperInteractWithAnimal_s* interact);
int32_t entityStrategyPinataAnimalInteractWithHelper_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInteractWithHelper_s* interact);
int32_t entityStrategyPinataAnimalEvolve_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEvolve_s* evolve);
int32_t entityStrategyPinataAnimalPestTargetItem_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalPestTargetItem_s* item);
int32_t entityStrategyPinataAnimalPlayCommon_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalPlayCommon_s* play);
int32_t entityStrategyPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInst_s* inst);

}  // namespace detip::native::entity

namespace detip::native::pinatajuice {

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_controller.cpp (the PDB places it there; it is the
// pinata juice's own)
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice
