#pragma once

// entity strategy, native: the functions of the animal eat, drink and home files and the pincam strategy files (one
// part of the module's declarations, gathered into entity_strategy.h when the module is done). Each is marked with its
// guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_pincam_types.h"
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

struct actorBodyInst_s;
struct actorMindInst_s;
struct actorMindGoal_CameraShot_s;

}  // namespace detip::native::actor

namespace detip::native::obj {

struct objFunc_s;

}  // namespace detip::native::obj

namespace detip::native::scene {

struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_eat.cpp
void entityStrategyPinataAnimalEatReleaseForStrategyId(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalEatMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
int32_t entityStrategyPinataAnimalEatBegin(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);
void entityStrategyPinataAnimalEatExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalEat_meIsFoodSourceValid(scene::scenePinataFoodSource_s* food, void* data);
void entityStrategyPinataAnimalEat_meSearchForNewFoodSource(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind);
void entityStrategyPinataAnimalEat_meAttemptToClaim(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body);
int32_t entityStrategyPinataAnimalEat_meLogEat(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, scene::scenePinataFoodSource_s* source);
int32_t entityStrategyPinataAnimalEatRecentTargets_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEatRecentTargets_s* recent);
void entityStrategyPinataAnimalEat_meClaimFood(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind);
void entityStrategyPinataAnimalEat_meCleanupFoodSource(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalEatLetLostGo();
int32_t entityStrategyPinataAnimalEat_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEat_s* eat);
int32_t entityStrategyPinataAnimalEatTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* reached, uint32_t* abandoned);
int32_t entityStrategyPinataAnimalEat_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_drink.cpp
int32_t entityStrategyPinataAnimalDrink_meClaimDrink(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalDrinkTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* result);
int32_t entityStrategyPinataAnimalDrink_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);
void entityStrategyPinataAnimalDrinkSetFoodSource(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataFoodSource_s* food);
void entityStrategyPinataAnimalDrinkSetIntendedFoodSource(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataFoodSource_s* food);
uint32_t meCreateSplash(avatar::avatarInst_s* actor, uint32_t inWater);
int32_t entityStrategyPinataAnimalDrink_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDrink_s* drink);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_home.cpp
int32_t entityStrategyPinataAnimalHomeAtHomeTickX(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalHomeFailX(entityStrategyPinataAnimalInst_s* strategy);
Ptr<ds::dsHandleUnit_s>* meGetHomeTarget(Ptr<ds::dsHandleUnit_s>* out, avatar::avatarInst_s* actor, const Ptr<ds::dsHandleUnit_s>* handle, avatar::avatarInst_s* home, uint32_t b, uint32_t notFlying, uint32_t c);
int32_t meSetExitTargetHandle(avatar::avatarInst_s* actor, avatar::avatarInst_s* home);
void entityStrategyPinataAnimalHome_meStartOnEnterPath(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements(avatar::avatarInst_s* actor);
void entityStrategyPinataAnimalHomeStrategyChanged(entityStrategyPinataAnimalInst_s* strategy);
void meApproachOrLoiter(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalHome_meWalkToWalkPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, const Ptr<ds::dsHandleUnit_s>* handle, float speed);
Ptr<ds::dsHandleUnit_s>* meGetClosestUnusedEnterTargetHandle(Ptr<ds::dsHandleUnit_s>* out, avatar::avatarInst_s* avatar, const Ptr<ds::dsHandleUnit_s>* handle, avatar::avatarInst_s* home, uint32_t targets, uint32_t mask);
void entityStrategyPinataAnimalHome_meFlyToFlyPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, Ptr<ds::dsHandleUnit_s>* handle);
int32_t entityStrategyPinataAnimalHome_meMoveToHoldingArea(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t a, uint32_t b, uint32_t* outFlying, float speed);
ds::dsHandleUnit_s* meGetAndReserveHomeTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t releaseLost);
int32_t entityStrategyPinataAnimalHomeMoveToEntrance(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t a, uint32_t takeOver, float speed);
void entityStrategyPinataAnimalHomeEnterInit(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode, uint32_t notFlyingOnly);
int32_t entityStrategyPinataAnimalHomeEnterOrLeaveTickX(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalHome_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pincam/entity_strategy_pincam_tick.cpp: the selector helpers stage 1 keeps with the pincam's tick
// (meBuildCanDoTable is the animal part's, entity_strategy_pinata_selector.cpp)
int32_t meCheckFlags(avatar::avatarInst_s* actor, const uint8_t* required, const uint8_t* forbidden);
void entityStrategyPinataAnimalIgnoreFlag(uint32_t flag);
int32_t meCanDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntry_s** outEntry);
int32_t meBuildCanDoTable(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntryInst_s* runtime, uint32_t* outTotal);
float meCallCanDoFunc(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entityStrategyPinataSelectorEntry_s* entry);
int32_t entityStrategyPinataSelectorInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSelector_s* selector);
int32_t entityStrategyPinataSelectorEntryInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSelectorEntryInst_s* entry);

// entity_strategy_pincam/entity_strategy_pincam_tick.cpp: the pincam's tick and camera placement
void _entityStrategyPincamTick(actor::actorStrategyInst_s* strategy);
void _entityStrategyPincamInstInitialiseStrategy(actor::actorStrategyInst_s* strategy, uint32_t strategyId, uint32_t previousId);
float entityStrategyPincam_meCalculateCameraPosition(const ml::mlVec* target, float distance, float scale, const ml::mlRot_s* rot, ml::mlVec* out);
void entityStrategyPincam_meGetCameraShotCameraPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, avatar::avatarInst_s* other, int32_t shot, int32_t subjectKind, float scale, float blend, actor::actorMindGoal_CameraShot_s* goal);

// entity_strategy_pincam.cpp: the pincam strategy class
obj::objFunc_s* entityStrategyPincamClassFuncGet();
int32_t entityStrategyPincamInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPincamInst_s* inst);

// The camera reset a scene insert applies (the guest's static at 0x83D1B97C; native only, unmarked). The scene's
// reset fills it.
entityPincamCameraReset_s* entityStrategyPincamGetCameraReset();

// The pincam strategy's class getter handed to the class table (native only, unmarked: the guest's table has it from
// the start). Runs once before the first pincam is made.
void entityStrategyPincamClassFuncGetInstall();

// The pincam strategy's instance serialiser handed to the serialise module by its class node type (10112; native only,
// unmarked). Runs once before a native load.
void entityStrategyPincamSerialiseInstall();

}  // namespace detip::native::entity
