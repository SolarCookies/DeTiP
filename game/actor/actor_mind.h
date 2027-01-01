#pragma once

// actor mind and strategy, native: the functions of an actor's mind (its class, instance, tick, messages, scripts,
// memories, look at and mood) and of its strategy that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined. The goals themselves (adding, removing, achieving, initialising
// and serialising them) are in actor_mind_goal.h.
//
// The mind and strategy classes plug into the native obj module: each ClassFuncGet fills a function table of host
// functions on its first call (actorClassFuncGetInstall hands the getters to the class table).
// actorMindSerialiseInstall hands the mind's and the strategy's instance serialisers to the serialise module by their
// class node types (10007 and 10008), as the guest's constant table has them; it has to run once before a native load.
//
// Not native: nothing of these files is left out. Two calls of the original have no native counterpart and are done
// in place: glStringSupportCatInt (it copies bytes from the guest stack, gl_string.h) is replaced in
// meFindScriptTableEntryWithFilter by appending the number's digits, which is what it does for the positive numbers
// that function gives it.

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_strategy_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::actor {

// actor_mind/actor_mind_class.cpp
void actorMind_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* actorMindClassFuncGet();
void actorMindClassFuncInit(actorMindFunc_s* funcs);

// actor_mind/actor_mind_inst.cpp
int32_t _actorMindInstConstruct(actorMindInst_s* mind, const actorMindParams_s* params, int32_t fromStream);
void _actorMindInstDestruct(actorMindInst_s* mind);
int32_t actorMindInst_Serialise(serialise::serialiseStream_s* stream, actorMindInst_s* mind);
void actorMindSerialiseInstall();  // native only

// actor_mind/actor_mind_lookat.cpp
int32_t actorMindLookAt_Serialise(serialise::serialiseStream_s* stream, actorMindLookAt_s* lookAt);

// actor_mind/actor_mind_memory.cpp
int32_t actorMindMemory_Serialise(serialise::serialiseStream_s* stream, actorMindMemory_s* memory);
int32_t actorMindMemory_PinataMemory_Serialise(serialise::serialiseStream_s* stream, actorMindPinataMemory_s* memory);

// actor_mind/actor_mind_message.cpp
void _actorMindMessageHandler(actorMindInst_s* mind, obj::objMsg_s* msg);

// actor_mind/actor_mind_mood.cpp
int32_t actorMindMood_Serialise(serialise::serialiseStream_s* stream, actorMindMood_s* mood);

// actor_mind/actor_mind_script.cpp
uint32_t actorMindScriptBegin(actorMindInst_s* mind, const char* name);
uint32_t actorMindScriptPush(actorMindInst_s* mind, const char* name);

// actor_mind/actor_mind_script/actor_mind_script_table.cpp
const char* actorMindScriptTableGetScriptAid(actorMindInst_s* mind, const char* name);
actorMindScriptTableEntry_s* meFindScriptTableEntry(const actorMindScript_s* table, const char* name);
actorMindScriptTableEntry_s* meFindScriptTableEntryWithFilter(const actorMindScript_s* table, const char* name, const char* filter);

// actor_mind/actor_mind_tick.cpp
void _actorMindTick(actorMindInst_s* mind, pad::padInfo_s* pad);
void actorMindTickGoals(actorMindInst_s* mind, pad::padInfo_s* pad);
void actorMindTickMemories(actorMindInst_s* mind, pad::padInfo_s* pad);

// actor_strategy/actor_strategy_class.cpp
void actorStrategy_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* actorStrategyClassFuncGet();
void actorStrategyClassFuncInit(actorStrategyFunc_s* funcs);

// The strategy class's empty start, end and region update slots (nullsub_1, 0x8249E9D0, on the guest; unmarked).
void actorStrategyNullChange(actorStrategyInst_s* strategy, uint32_t id, uint32_t otherId);

// actor_strategy/actor_strategy_id.cpp
int32_t actorBodyFlagIdDb_Serialise(serialise::serialiseStream_s* stream, char* flagIdDb);
uint32_t actorStrategyIdGetIdFromDb(const char* name);
const char* actorStrategyIdGetName(uint32_t id);  // native only: the name of a strategy id, null outside 1001 .. 1252

// actor_strategy/actor_strategy_inst.cpp
int32_t _actorStrategyInstConstruct(actorStrategyInst_s* strategy, const actorStrategyParams_s* params, int32_t fromStream);
void actorStrategyInstSetStrategyId(actorStrategyInst_s* strategy, uint32_t id);
int32_t actorStrategyInst_Serialise(serialise::serialiseStream_s* stream, actorStrategyInst_s* strategy);

// actor_strategy/actor_strategy_message.cpp
uint32_t _actorStrategyMessageHandler(actorStrategyInst_s* strategy, obj::objMsg_s* msg);

// actor_strategy/actor_strategy_tick.cpp
void _actorStrategyTick(actorStrategyInst_s* strategy);

}  // namespace detip::native::actor
