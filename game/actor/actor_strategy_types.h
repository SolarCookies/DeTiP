#pragma once

// actor strategy, native (stage 2): an actor's strategy, the object that picks what the actor does (an
// actorStrategyId_e) and that every actor strategy class (the pinata's among them) derives from, and its parameters.
// Offsets from actorStrategyInst_Serialise (821BEF48) and _actorStrategyInstConstruct (821BEE60); a strategy is 128
// bytes on the guest, its parameters 576 (actorStrategy_meGetSize, 821BECB8).
//
// Same conventions as actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_types.h"

namespace detip::native::actor {

// actorStrategyId_e: none, the first named strategy and the ones the strategy class picks itself.
inline constexpr uint32_t kStrategyIdNone = 1000;
inline constexpr uint32_t kStrategyIdFirst = 1001;
inline constexpr uint32_t kStrategyIdKeepOnReset = 1011;  // kept when the strategy is reset
inline constexpr uint32_t kStrategyIdIdle = 1032;
inline constexpr uint32_t kStrategyIdRuffian = 1198;

// The bytes of a strategy name in the parameters (actorStrategyIdDb_s).
inline constexpr uint32_t kStrategyNameSize = 64;

// actorStrategyInst_s: an actor's strategy (128 bytes on the guest).
struct actorStrategyInst_s {
  obj::objInst_s __objectInstance;   // +0x00
  Ptr<avatar::avatarInst_s> actor;   // +0x68
  uint32_t initialStrategyId;        // +0x6C actorStrategyId_e
  uint32_t defaultStrategyId;        // +0x70
  uint32_t strategyId;               // +0x74 the current one, 1000 for none
  uint32_t previousStrategyId;       // +0x78
  uint8_t cameraInterest;            // +0x7C
  uint8_t disableStrategyChanges;    // +0x7D
  uint8_t unknown_7E[2];             // +0x7E
};

// actorStrategyParams_s: what a strategy is made from (_actorStrategyInstConstruct, 821BEE60; 576 bytes on the guest).
struct actorStrategyParams_s {
  obj::objParams_s params;                // +0x000
  Ptr<avatar::avatarInst_s> actor;        // +0x0B8
  char strategyName[kStrategyNameSize];   // +0x0BC an actorStrategyId_e name: the initial, default and previous strategy
  // The other strategies by actorStrategyId_e name, which no native reader reads yet (the beta PDB's names).
  char postCelebrateStrategyId[kStrategyNameSize];      // +0x0FC
  char postDroneActionId[kStrategyNameSize];            // +0x13C
  char noTargetStrategyId[kStrategyNameSize];           // +0x17C
  char noTargetInvisibleStrategyId[kStrategyNameSize];  // +0x1BC
  char actionResumedStrategyId[kStrategyNameSize];      // +0x1FC
  uint8_t unknown_23C[4];                               // +0x23C
};

// The action a hit message (objMsg_e 11) carries at its +12: its kind is the half word at +8 (the action module's
// record, of which the strategy reads only the kind).
struct actorStrategyActionData_s {
  uint8_t unknown_00[8];
  uint16_t kind;
};

// objMsg_e 11: an action done to the actor.
struct actorStrategyMsgAction_s {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  Ptr<const actorStrategyActionData_s> action;
};

// objMsg_e 118: the strategy to change to.
struct actorStrategyMsgSetStrategy_s {
  obj::objMsg_s header;
  uint32_t strategyId;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(actorStrategyInst_s) == 128 && offsetof(actorStrategyInst_s, strategyId) == 0x74 && offsetof(actorStrategyInst_s, cameraInterest) == 0x7C);
static_assert(sizeof(actorStrategyParams_s) == 576 && offsetof(actorStrategyParams_s, strategyName) == 0xBC);
static_assert(sizeof(actorStrategyMsgAction_s) == 16);
#endif

}  // namespace detip::native::actor
