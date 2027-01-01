#pragma once

// entity mind pinata basic achievegoal getflying, native: what a basic pinata mind does to get flying (stage 1
// game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/
// entity_mind_pinata_basic_achievegoal_getflying.cpp).

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_getstanding.h"

namespace detip::native::entity {

// The get flying table of the basic mind's achieve goal file (constant data, 0x82BD47F8).
inline constexpr int32_t kFlyingFlagToScriptCount = 4;
inline constexpr entityMindPinataBasicFlagToScript_s kFlyingFlagToScripts[kFlyingFlagToScriptCount] = {
    {11, "PathFlyingToFlying"},
    {67, "PathFlyingToFlying"},
    {5, "PathFlyingToFlying"},
    {52, "ClimbingToFlying"},
};

uint32_t entityMindPinataBasic_meGetFlyingCommon(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal, actor::actorMindGoal_GetFlying_Runtime_s* runtime, const entityMindPinataBasicFlagToScript_s* flagToScript, int32_t numFlagToScripts, uint32_t quick);

}  // namespace detip::native::entity
