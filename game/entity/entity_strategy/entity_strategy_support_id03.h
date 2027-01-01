#pragma once

// entity strategy, native: what the Enter, Escape, Evolve, ExcludedSurfacePanic, Exercise and Exit strategies share
// (part id03 of the module): the pinata body's flag bytes they read by name, the inlined tests and timers of their
// stage 1 versions, and the actor's juice and stats as the structures they are.

#include <bit>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::strategy::id03 {

// The pinata body's flag bytes these strategies read (pinataactorBodyInst_s.flags; the guest's body offset less 0x410).
inline constexpr uint32_t kFlagWantsToPerch = 5;         // +1045
inline constexpr uint32_t kFlagEntering = 6;             // +1046 entering the garden, or evolving
inline constexpr uint32_t kFlagExiting = 7;              // +1047
inline constexpr uint32_t kFlagPanics = 9;               // +1049 on a surface it cannot stand
inline constexpr uint32_t kFlag1051 = 11;                // +1051 the animal cannot walk on along a path
inline constexpr uint32_t kFlagHeldByRelationship = 13;  // +1053
inline constexpr uint32_t kFlagClimbing = 14;            // +1054
inline constexpr uint32_t kFlagCalm = 16;                // +1056
inline constexpr uint32_t kFlag1057 = 17;                // +1057
inline constexpr uint32_t kFlagFlying = 22;              // +1062
inline constexpr uint32_t kFlagVisitor = 27;             // +1067
inline constexpr uint32_t kFlag1078 = 38;                // +1078
inline constexpr uint32_t kFlagBlockedOnExit = 50;       // +1090
inline constexpr uint32_t kFlagWalkingBack = 52;         // +1092
inline constexpr uint32_t kFlagTrapped = 54;             // +1094
inline constexpr uint32_t kFlagRetryPending = 55;        // +1095 it waits before it tries to escape again
inline constexpr uint32_t kFlagCanClimb = 56;            // +1096
inline constexpr uint32_t kFlagClimbDone = 57;           // +1097
inline constexpr uint32_t kFlagClimbFailed = 59;         // +1099
inline constexpr uint32_t kFlagSmashing = 74;            // +1114
inline constexpr uint32_t kFlagNotRested = 80;           // +1120 (pinataactor::kFlagWantResident): set, the animal is not rested
inline constexpr uint32_t kFlagEscaping = 86;            // +1126
inline constexpr uint32_t kFlagLeaving = 93;             // +1133
inline constexpr uint32_t kFlagFirstVisit = 99;          // +1139 the animal comes to the garden for the first time
inline constexpr uint32_t kFlagAtGardenEdge = 100;       // +1140
inline constexpr uint32_t kFlagHelperBusy = 102;         // +1142
inline constexpr uint32_t kFlagHeldBack = 109;           // +1149 a pest the body holds back
inline constexpr uint32_t kFlagDoneWorking = 117;        // +1157
inline constexpr uint32_t kFlagScared = 118;             // +1158
inline constexpr uint32_t kFlagHelperWorking = 119;      // +1159
inline constexpr uint32_t kFlagLooking = 145;            // +1185 a hired helper looks at a tag

// The body's flag bytes, the actor's body reached through its actor part.
inline uint8_t* BodyFlags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

inline uint8_t* ActorBodyFlags(avatar::avatarInst_s* actor) {
  return BodyFlags(ActorBody(actor));
}

// The inlined "is rested" test: a normal or hungry animal (tag class 0 or 2) with a body whose flag +1120 is clear.
inline bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t type = actor->_pinata.tagClass;
  return (type == 0 || type == 2) && ActorBody(actor) != nullptr && ActorBodyFlags(actor)[kFlagNotRested] == 0;
}

// The inlined test of a mind's own actor that decides whether reluctant surfaces are avoided: 1 for a rested animal.
inline uint32_t AvoidsReluctantSurfaces(actor::actorMindInst_s* mind) {
  return IsRested(mind->actor) ? 1u : 0u;
}

// The mind's surface costs adjusted (meAdjustSurfaceCosts on its willCrossReluctantSurfaces): boundaries crossed as
// asked, reluctant surfaces avoided by a rested animal.
inline void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces, crossBoundary, AvoidsReluctantSurfaces(mind));
}

using pinatajuice::JuiceOf;

inline stats::statsActorAnimal_s* Stats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorAnimal_s>(pinataactor::OwnJuiceStats(actor));
}

// A timer run down by the tick's step to 0 (fsel on its negation), skipped while its bits are 0.
inline void RunDown(float& timer, float step) {
  if (std::bit_cast<uint32_t>(timer) != 0) {
    const float left = timer - step;
    timer = -left >= 0.0f ? 0.0f : left;
  }
}

// The actor's size: its avatar's scale (z) times its body's radius.
inline float ActorSize(avatar::avatarInst_s* actor) {
  actor::actorBodyInst_s* body = ActorBody(actor);
  return static_cast<avatar::avatarInst_s*>(body->actor)->scale.z * body->radius;
}

using ml::NextRandomSeed;
using ml::RandomUnit;

// The target a target handle holds (the handle's object), null without a handle. Retail reads it from a null handle.
inline scene::scenePinataTargetUnion_s* HandleTarget(ds::dsHandleUnit_s* handle) {
  return handle != nullptr ? static_cast<scene::scenePinataTargetUnion_s*>(static_cast<void*>(handle->object)) : nullptr;
}

// A handle of the scene's targets released (dsHandleCompare on the scene's handle workspace, the targets').
inline void ReleaseTargetHandle(avatar::avatarInst_s* actor, Ptr<ds::dsHandleUnit_s>* handle) {
  ds::dsHandleUnit_s* unit = *handle;
  ds::dsHandleCompare(app::appSceneGetHandles(actor->scene), &unit);
  *handle = unit;
}

}  // namespace detip::native::entity::strategy::id03
