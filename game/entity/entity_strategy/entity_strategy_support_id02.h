#pragma once

// entity strategy, native: helpers the id02 part's strategy files share besides entity_strategy_support.h (gathered
// into it when the module is done): the pinata body's flag bytes by their guest offset, the actor's juice, its tag and
// tag class, the garden and the Dastardos workspace the strategies reach through the scene, the timer count down and
// the move context the Dastardos strategies build.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::strategy::id02 {

// The pinata body's flag bytes start at body +1040 (pinataactorBodyInst_s flags); stage 1 names each by its offset.
inline constexpr uint32_t kBodyFlagsOffset = 1040;

inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - kBodyFlagsOffset];
}

inline uint8_t& BodyFlag(avatar::avatarInst_s* actor, uint32_t offset) {
  return BodyFlag(ActorBody(actor), offset);
}

// The body flags the strategies test.
inline constexpr uint32_t kBodyFlagTired = 1120;         // set: a normal or hungry animal is not rested
inline constexpr uint32_t kBodyFlagInGarden = 1139;      // stage 1 calls it in water in the directed strategy
inline constexpr uint32_t kBodyFlagAtGardenEdge = 1140;  // stage 1 calls it in air in the directed strategy
inline constexpr uint32_t kBodyFlagHovers = 1062;        // the animal flies (the wait strategy is the hover)

using pinatajuice::JuiceOf;

// The pinata actor's own part of an actor (guest +0xAA0 on), as pinataactor_support.h finds it (that header clashes
// with this part's pending declarations in one translation unit).
inline pinataactor::pinataactorInst_s* PinataActorPart(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize()));
}

// The actor's tag (avatar +0x84) and tag class (+0x88: 0 an animal, 2 a pest and so on).
inline int32_t Tag(const avatar::avatarInst_s* actor) {
  return actor->_pinata.tag;
}

inline int32_t TagClass(const avatar::avatarInst_s* actor) {
  return static_cast<int32_t>(actor->_pinata.tagClass);
}

// The inlined "is rested" test: an animal or pest (tag class 0 or 2) with a body whose tired flag is clear.
inline bool IsRested(avatar::avatarInst_s* actor) {
  const int32_t tagClass = TagClass(actor);
  return (tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr && BodyFlag(actor, kBodyFlagTired) == 0;
}

// The garden of the actor's scene (the scene's pinata workspace +2276).
inline garden::gardenMain_s* Garden(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
}

// The garden's Dastardos workspace (+19228), and its controller (null when there is none).
inline scenecontrol::entitySceneControlPinataDastardosWorkspace_s* Dastardos(avatar::avatarInst_s* actor) {
  return garden::gardenMainGetDastardosWorkspace(Garden(actor));
}

inline scene::sceneControl_s* DastardosController(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return scenecontrol::entitySceneControlPinataDastardosWorkspaceGetController(workspace);
}

// Dastardos as the controller has him. Retail quirk: without a controller the original reads guest address 160; here
// it is null.
inline avatar::avatarInst_s* DastardosActor(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  scene::sceneControl_s* controller = DastardosController(workspace);
  return controller != nullptr ? scenecontrol::entitySceneControlPinataDastardosGetActor(controller) : nullptr;
}

// The avatar of the first node of a Dastardos list, or null.
inline avatar::avatarInst_s* FirstOf(const entityStrategyDastardosNode_s* node) {
  return node != nullptr ? static_cast<avatar::avatarInst_s*>(node->avatar) : nullptr;
}

// A timer the original tests as a word: nonzero bits (so -0.0 counts as running).
inline bool TimerRunning(float timer) {
  return std::bit_cast<uint32_t>(timer) != 0;
}

// A timer counted down by a step, never below zero (the original's fsel). Whether it just reached zero.
inline bool CountDown(float& timer, float step) {
  const float left = timer - step;
  timer = std::max(left, 0.0f);
  return timer == 0.0f;
}

// The size of the actor's body (its avatar's scale by the body's radius), as the strategies inline it.
inline float BodySize(actor::actorBodyInst_s* body) {
  return body->actor->scale.z * body->radius;
}

// The move context the Dastardos strategies build: the default one with urgency 1 and clipping allowed.
inline entityStrategyPinataAnimalMoveContext_s* WalkContext(entityStrategyPinataAnimalMoveContext_s* context, entityStrategyPinataAnimalInst_s* strategy) {
  DefaultMoveContext(context, strategy);
  context->urgency = 1.0f;
  context->allowClipping = 1;
  return context;
}

// The mind's surface costs adjusted (stage 1 animal::AdjustSurfaceCosts): boundaries crossed or not as asked, the
// mind's reluctant surfaces as it has them, and the exterior crossed by the mind's own actor when it is rested.
inline void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  avatar::avatarInst_s* actor = mind->actor;
  const int32_t tagClass = TagClass(actor);
  uint32_t tired = 1;
  if ((tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr) {
    tired = BodyFlag(actor, kBodyFlagTired);
  }
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces, crossBoundary, tired == 0 ? 1u : 0u);
}

// Dastardos' tag.
inline constexpr int32_t kTagDastardos = 402;

}  // namespace detip::native::entity::strategy::id02
