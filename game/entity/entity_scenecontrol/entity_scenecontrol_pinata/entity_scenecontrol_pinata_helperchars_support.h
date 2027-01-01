#pragma once

// entity scenecontrol pinata helper characters, native: what the helper characters' scene controllers (the doctor,
// the builder, the tinker, Storkos, Dedos and the hunter) share, in the nested namespace helperchars so its short names
// stay clear of the other scene controllers' helpers: their animal's strategy, mind, body flags and juice,
// the strategy calls they make with the strategy's own selector, the interrupt masks, the bundles they load, the
// spawn hub they are shown at, the speech bank lines they add, the goals they push and the member structures their
// serialisers save.

#include <cstdint>
#include <cstring>

#include "core/native_alloc.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_control.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol::helperchars {

using entity::entityStrategyPinataAnimalInst_s;

// A zero rotation (0x8211A2EC), the rotation every helper is spawned with.
inline constexpr ml::mlRot_s kZeroRot{};

// The doctor's, the builder's and the tinker's spawn point when they are first made (0x82161CC4, 0x821613FC and
// 0x82161CC0).
inline constexpr float kHelperSpawnX = 990.0f;
inline constexpr float kHelperSpawnY = 120.0f;
inline constexpr float kHelperSpawnZ = -166.0f;

// ---------------------------------------------------------------------------------------------------------------------
// An animal's parts
// ---------------------------------------------------------------------------------------------------------------------

// The pinata animal strategy of an avatar (+2408), and the same strategy as the actor strategy it starts with.
inline entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

inline actor::actorStrategyInst_s* AsActorStrategy(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<actor::actorStrategyInst_s*>(strategy);
}

// The strategy's current strategy id (+116).
inline int32_t StrategyId(entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<int32_t>(AsActorStrategy(strategy)->strategyId);
}

// An avatar's mind (+2412) and body (+2416).
inline actor::actorMindInst_s* MindOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->mind;
}

inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->body;
}

// The body as the entity pinata body it is.
inline entity::entityBodyPinataInst_s* PinataBodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(BodyOf(avatar));
}

// A pinata body's flag byte at the guest offset `offset` of the body (its flags start at +1040).
inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - 1040];
}

// The body flag bytes the helpers read and write, by their guest offset.
inline constexpr uint32_t kBodyAtHome = 1051;           // he is home
inline constexpr uint32_t kBodyArrived = 1053;          // the builder came out
inline constexpr uint32_t kBodyBusyA = 1061;            // busy, Dedos takes no interest
inline constexpr uint32_t kBodyBusyB = 1064;
inline constexpr uint32_t kBodyKeepIn = 1078;           // Dedos stays home
inline constexpr uint32_t kBodyTrapped = 1094;
inline constexpr uint32_t kBodyGoingHome = 1133;
inline constexpr uint32_t kBodyWorkingA = 1139;         // busy with a patient or a job
inline constexpr uint32_t kBodyWorkingB = 1140;
inline constexpr uint32_t kBodyTinkerHome = 1166;
inline constexpr uint32_t kBodyBuilding = 1167;

using pinatajuice::JuiceOf;

// The pinata actor's own part of a helper (guest +0xAA0, after the actor's).
inline pinataactor::pinataactorInst_s* PinataPartOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize()));
}

// The garden of a pinata actor's own juice (+2728).
inline garden::gardenMain_s* AvatarGarden(avatar::avatarInst_s* avatar) {
  return PinataPartOf(avatar)->juice.garden;
}

// A pinata actor's speech bank (+3576), null for one that is not a helper.
inline pinataactor::pinataactorSpeechbankInst_s* SpeechbankOf(avatar::avatarInst_s* avatar) {
  return PinataPartOf(avatar)->speechbank;
}

// The object the juice tells when it is inserted in the scene (+828): the helper's controller, which the field holds
// as any object.
inline void SetJuiceController(avatar::avatarInst_s* avatar, scene::sceneControlObjInst_s* controller) {
  JuiceOf(avatar)->objToNotifyOnSceneInsert = reinterpret_cast<avatar::avatarInst_s*>(controller);
}

// An avatar's game id number (+20).
inline uint16_t AvatarIdNumber(const avatar::avatarInst_s* avatar) {
  return avatar->objectInstance._id.complete.id;
}

// The garden of the scene an avatar is in (+248).
inline garden::gardenMain_s* AvatarSceneGarden(avatar::avatarInst_s* avatar) {
  return SceneGarden(avatar->scene);
}

// ---------------------------------------------------------------------------------------------------------------------
// The strategy calls
// ---------------------------------------------------------------------------------------------------------------------

// A controller as the object the strategy's controller field holds.
inline avatar::avatarInst_s* ControllerObject(scene::sceneControlObjInst_s* controller) {
  return reinterpret_cast<avatar::avatarInst_s*>(controller);
}

// Whether the strategy's controller is this one.
inline bool IsController(const entityStrategyPinataAnimalInst_s* strategy, const scene::sceneControlObjInst_s* controller) {
  return entity::entityStrategyPinataAnimalGetController(strategy) == controller;
}

// The strategy tries to do strategyId with its own selector (+128).
inline int32_t SelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId) {
  return entity::entityStrategyPinataSelectorTryToDo(strategy, strategyId, entity::entityStrategyPinataAnimalGetSelector(strategy));
}

inline int32_t SelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  return entity::entityStrategyPinataSelectorDoSomething(strategy, entity::entityStrategyPinataAnimalGetSelector(strategy));
}

// Two interrupt masks (guest constant data, 8 bytes each), handled through the strategy.
using InterruptMask = uint32_t[2];

inline int32_t HandleInterrupts(entityStrategyPinataAnimalInst_s* strategy, const InterruptMask& mask) {
  return entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, reinterpret_cast<const entity::interruptMask_s*>(&mask));
}

// Whether any of the strategy's unhandled interrupts is in `mask` (each word's top four bits left out).
inline bool HasInterruptOf(const entityStrategyPinataAnimalInst_s* strategy, const InterruptMask& mask) {
  const uint32_t* interrupts = entity::entityStrategyPinataAnimalGetUnhandledInterrupts(strategy);
  for (uint32_t i = 0; i < 2; ++i) {
    if (((interrupts[i] & mask[i]) & 0x0FFFFFFFu) != 0) {
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// The scene's clock
// ---------------------------------------------------------------------------------------------------------------------

// sceneTimerCountDown on the controller's scene's clock (+3104): the timer counts down; nonzero once it ran out.
inline int32_t CountDown(scene::sceneControlObjInst_s* inst, float* timer) {
  return scene::sceneTimerCountDown(app::appSceneGetTime(inst->scene), timer);
}

// ---------------------------------------------------------------------------------------------------------------------
// Bundles, spawn hubs, speech banks and goals
// ---------------------------------------------------------------------------------------------------------------------

// A helper's bundles loaded into its load unit (the aid of its stats name, statsCommonGetStatsAidFromTag twice).
inline void LoadHelperBundles(int32_t tag, asset::assetDbPackageManagerLoadUnit_s* unit, int32_t netSync) {
  char name[kHelperNameBytes];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, netSync);
}

// The helper warped to an unused spawn point of the garden among the hubs its entry point asset allows, that hub
// marked in use by it (the doctor's and the builder's meShow, inlined by each).
inline void ShowAtSpawnHub(avatar::avatarInst_s* avatar, garden::gardenMain_s* garden, int32_t tag) {
  uint8_t entryPoint[obj::kAidSize];
  uint8_t allowed[256];
  ml::mlVec pos;
  int32_t hub = 0;
  garden::meFindEntryPointAsset(entryPoint, tag);
  if (!AllowedSpawnHubs(entryPoint, allowed)) {
    return;
  }
  if (garden::gardenWayPointsGetUnusedSpawnPoint(garden, allowed, &pos, &hub, 1, tag, 0) == 0) {
    return;
  }
  support::supportPinataActorPosWarp(avatar, &pos);
  garden::gardenWayPointsSetHubInUse(garden, hub, AvatarIdNumber(avatar), 1);
}

// A helper's lines whose names are aids of existing assets added to its speech bank's second list (+8 of the bank at
// +3576), each as a phrase repeated always (-1) leading to `state`, of `kind`. `names` are the three names of the
// garden's controller of that helper.
inline void AddSpeechbankLines(pinataactor::pinataactorSpeechbankInst_s* bank, const entityScenePinataPhrase_s* names, uint32_t state, int32_t kind) {
  pinataactor::speechbankEntry_s block;
  uint8_t aid[obj::kAidSize];
  for (uint32_t i = 0; i < 3; ++i) {
    const char* name = names[i].text;
    if (!IsAid(name)) {
      continue;
    }
    asset::statsCommonGetStatsAidFromTag(name, aid);
    if (asset::assetDbExists(aid) == 0) {
      continue;
    }
    CopyName(block.phrase, name);
    block.repetitions = -1;
    block.nextStrategy = state;
    block.type = kind;
    ds::dsListInsertAndSetBlock(&bank->list[1], &block);
  }
}

// The helpers' two line sets: the first three for state 1185 (kind 1), the other three for 1186 (kind 2).
inline void InitHelperSpeechbank(avatar::avatarInst_s* avatar, const entityScenePinataPhrase_s* first, const entityScenePinataPhrase_s* second) {
  pinataactor::pinataactorSpeechbankInst_s* const bank = SpeechbankOf(avatar);
  if (bank == nullptr) {
    return;
  }
  AddSpeechbankLines(bank, first, 1185, 1);
  AddSpeechbankLines(bank, second, 1186, 2);
}

// A state transition goal (38) named `transition` added to the mind.
inline void AddTransitionGoal(actor::actorMindInst_s* mind, const char* transition) {
  auto* const goal = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, transition);
}

// A wait for flag goal (86) added to the mind: actorBodyFlagId_IsStanding (the flag name table's +200) set.
inline void AddWaitForStandingGoal(actor::actorMindInst_s* mind) {
  auto* const goal = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_WaitForFlag));
  CopyName(goal->extra.flag, "actorBodyFlagId_IsStanding");
  goal->extra.value = 1;
}

// Whether the mind has no goals (its goal list's first node, +168).
inline bool MindHasNoGoals(const actor::actorMindInst_s* mind) {
  return mind->_goal.sentinel.nextPtr.get() == nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Serialising
// ---------------------------------------------------------------------------------------------------------------------

// A member structure: begin, `body()`, end; a failure clears the member (its sizeof) and fails the stream.
template <typename T, typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A helper's line name saved as a member structure of node 1001 through assetIdText_Serialise.
inline void SerialiseAidText(serialise::serialiseStream_s* stream, entityScenePinataHelperAidText_s* aid, const char* name) {
  constexpr uint32_t kNodeAidText = 1001;
  SerialiseMember(stream, aid, name, kNodeAidText, 1, [&] { audio::assetIdText_Serialise(stream, aid->text); });
}

}  // namespace detip::native::entity::scenecontrol::helperchars
