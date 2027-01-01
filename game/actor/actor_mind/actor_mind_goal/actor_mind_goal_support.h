#pragma once

// actor mind goals, native: what the goal serialisers share: the node types of their members and the step for the
// settings and running state a goal type never saves.

#include <cstdint>

#include "game/actor/actor_body/actor_body_support.h"  // SerialiseMember, SerialiseSubStructure, SetSize
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_pending.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/astar/astar.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::actor {

// The node types of the goals' member structures.
inline constexpr uint32_t kNodeRot = 1011;                  // mlRot_s
inline constexpr uint32_t kNodeV2 = 1012;                   // mlV2_s
inline constexpr uint32_t kNodeVec = 1014;                  // mlVec
inline constexpr uint32_t kNodeBodyFlagIdDb = 4003;         // actorBodyFlagIdDb_s
inline constexpr uint32_t kNodeGoal = 14099;                // actorMindGoal_s
inline constexpr uint32_t kNodeGoalBase = 14001;            // a goal's own node type is this plus its id
inline constexpr uint32_t kNodeTransitionDb = 0xFFFFA035u;  // supportPinataActorStateTransitionDb_s (-24523 as the guest passes it)
inline constexpr uint32_t kNodeNodeList = 13008;            // aStarNodeList_s

// A member a goal type keeps but never saves: begun and ended as a structure that only gives itself its size (the
// guest's serialisers for these, 821AED28 and its like, do nothing else).
template <typename T>
void SerialiseUnsaved(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer) {
  SerialiseMember(stream, member, name, nodeType, registerPointer, [&] { SetSize<T>(stream); });
}

}  // namespace detip::native::actor
