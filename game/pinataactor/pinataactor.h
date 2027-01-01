#pragma once

// pinataactor, native: the functions of the pinata actor itself (its class, instance, messages, tick, fighting stats
// and strategy) that have native versions, by the source file they mirror. Each is marked with its guest symbol where
// it is defined. The pinata body (pinataactor_body.h) and the accessories, speech and net sync files have headers of
// their own.
//
// The pinata classes plug into the native obj module: each ClassFuncGet fills a function table of host functions on
// its first call, and pinataactorClassFuncGetInstall hands the three getters (the pinata actor, its body and its
// strategy) to the class table; it has to run once before the first pinata actor is made.
//
// Not native: nothing of these files is left out. The live message case of meHandleMessage unpacks the values of the
// messages it applies itself through the live and net modules' unpackers (pending); the class table's net sync
// packers, unpackers and bit sizes are the net sync files' (pinataactor_netsync.h).

#include <cstdint>

#include "game/pinataactor/pinataactor_types.h"

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement asset's program (game/requirements)

}  // namespace detip::native::requirements

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what a draw is given (game/scene)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::pinataactor {

// pinataactor_class.cpp
void pinataactor_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* pinataactorClassFuncGet();
void pinataactorClassFuncInit(pinataactorFunc_s* funcs);
void pinataactorClassFuncGetInstall();  // native only: the pinata classes' getters handed to the class table
void pinataactorSerialiseInstall();     // native only: the pinata classes' serialisers handed to the serialise module

// pinataactor_inst.cpp
uint32_t _pinataactorInstConstruct(avatar::avatarInst_s* actor, const obj::objParams_s* params, int32_t fromLoad);
void _pinataactorInstDestruct(avatar::avatarInst_s* actor);
int32_t _pinataactorInstDraw(avatar::avatarInst_s* actor, const scene::sceneObjDrawParams_s* drawParams);
const requirements::reqAnimal_Structure_s* pinataactorGetRequirements(avatar::avatarInst_s* actor, uint32_t setId);
void pinataactorSetXZ(avatar::avatarInst_s* avatar, const ml::mlVec* xyz, const ml::mlRot_s* pyr);
void _pinataactorSetRandy(avatar::avatarInst_s* actor, uint32_t canMate);
void _pinataactorSetFeeling14(avatar::avatarInst_s* actor, uint32_t on);
void pinataactorInstSetAnimTable(avatar::avatarInst_s* actor);
uint32_t meGetAvatarMeterValue(avatar::avatarInst_s* avatar);
int32_t pinataactorInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* actor);

// pinataactor_message.cpp
uint32_t _pinataactorMessageHandler(avatar::avatarInst_s* actor, obj::objMsg_s* msg);
void meBuildRequirementsLookupTable(avatar::avatarInst_s* actor);
void meNotifyGardenOfJuice(avatar::avatarInst_s* actor);
uint32_t meHandleMessage(avatar::avatarInst_s* actor, obj::objMsg_s* msg);

// pinataactor_stats.cpp
void pinataactorStatsGetFightAbility(avatar::avatarInst_s* actor, uint8_t* fightAbility);
int32_t pinataactorStatsGetAggressionLevel(avatar::avatarInst_s* actor);

// pinataactor_strategy_class.cpp, pinataactor_strategy_inst.cpp and pinataactor_strategy_message.cpp
obj::objFunc_s* pinataactorStrategyClassFuncGet();
void _pinataactorStrategyInstInitialiseStrategy(actor::actorStrategyInst_s* strategy, uint32_t strategyId, uint32_t previousStrategyId);
uint32_t _pinataactorStrategyMessageHandler(actor::actorStrategyInst_s* strategy, obj::objMsg_s* msg);

// pinataactor_tick.cpp
uint32_t pinaataactorTickWater(avatar::avatarInst_s* actor);
void _pinataactorTickInst(avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor
