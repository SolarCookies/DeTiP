#pragma once

// entity mind pinata basic achievegoal getstanding, native: what a basic pinata mind does to get standing (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/
// entity_mind_pinata_basic_achievegoal_getstanding.cpp), and the flag to script tables the get standing, get walking and
// get flying goals use.

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"

namespace detip::native::entity {

// The bytes of a flag to script entry's script name.
inline constexpr uint32_t kFlagToScriptNameSize = 32;

// actorMindGoal_GetStanding_FlagToScript (36 bytes): a pinata body flag (its byte from the flags at +1040) and the mind
// script pushed while the body has it.
struct entityMindPinataBasicFlagToScript_s {
  uint32_t flag;
  char script[kFlagToScriptNameSize];
};

// The tables of the basic mind's achieve goal file (constant data): getting standing (0x82BD47B0) and standing quick
// (0x82BD478C).
inline constexpr int32_t kStandingFlagToScriptCount = 2;
inline constexpr int32_t kStandQuickFlagToScriptCount = 1;
inline constexpr entityMindPinataBasicFlagToScript_s kStandingFlagToScripts[kStandingFlagToScriptCount] = {
    {52, "ClimbingToStanding"},
    {22, "AirborneToStanding"},
};
inline constexpr entityMindPinataBasicFlagToScript_s kStandQuickFlagToScripts[kStandQuickFlagToScriptCount] = {
    {22, "AirborneToStandingQuick"},
};

uint32_t entityMindPinataBasic_meGetStandingCommon(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal, actor::actorMindGoal_GetStanding_Runtime_Common_s* runtime, const entityMindPinataBasicFlagToScript_s* flagToScript, int32_t numFlagToScripts, uint32_t transition);

}  // namespace detip::native::entity
