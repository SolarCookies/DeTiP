#pragma once

// entity scenecontrol pinata, native: what the pinata scene controllers (the helper characters, the fights, the
// garden's controllers, the minigames) repeat inline, from stage 1's entity_scenecontrol_pinata_common.h and
// entity_scenecontrol_pinata_inlined.h: the garden of a controller, the client test, the weather's rain, the test
// scene probe the helpers' home ticks keep from the beta, the character lines said on this box and sent to the others,
// the resident test of an animal, the list and avatar removals, the turn to face goals, the spawn hubs an entry point
// allows, the player the helpers count for and the phrase names the helpers save.

#include <cstdint>
#include <cstring>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_control.h"
#include "game/weather/weather_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// ---------------------------------------------------------------------------------------------------------------------
// The garden, the session and the weather
// ---------------------------------------------------------------------------------------------------------------------

// The scene's garden (the pinata workspace +2276 of the scene's +18944), where each helper's controller registers.
inline garden::gardenMain_s* SceneGarden(const app::appScene_s* scene) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
}

// A controller's garden.
inline garden::gardenMain_s* ControllerGarden(const scene::sceneControlObjInst_s* inst) {
  return SceneGarden(inst->scene);
}

using live::IsClient;

// The rain of a weather (its precipitation level, +44), read the way the original guards the pointer: 0 when there is
// no weather. The scene's weather is app::appSceneGetWeather.
inline float WeatherRain(const weather::weatherObject_s* weather) {
  return weather != nullptr ? weather->precipitationLevel.value : 0.0f;
}

// The beta's test of the enter and exit test scene, kept by retail: the first app scene of type 1 (the garden)
// searched for "test_enterexit". Nonzero when found. The original hands strstr a null string when there is no such
// scene; natively that reads as not found.
inline bool TestEnterExitScene() {
  const app::appScene_s* scene = app::appSceneGetSceneById(1);
  if (scene == nullptr) {
    return false;
  }
  return std::strstr(app::appSceneGetName(scene), "test_enterexit") != nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Characters
// ---------------------------------------------------------------------------------------------------------------------

// A character's line from its table said here (gameEventSendCharacterFromTable(character, line, 0, 0, nullptr, 1)) and sent
// to the other boxes (gameEventNetSyncSendCharacterEvent(-1, character, line, 0, 0, 0)).
inline void SayCharacterLine(uint32_t character, uint32_t line) {
  game::gameEventSendCharacterFromTable(character, line, nullptr, nullptr, nullptr, 1);
  game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, character, line, 0, nullptr, 0);
}

// The player the helpers count for (the inlined pick of the player stats' messages): the tutorial's player in the
// tutorial or just for fun mode, when there is one, else the local player.
inline player::playerInst_s* TutorialOrLocalPlayer() {
  const bool tutorial = player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0;
  player::playerInst_s* const tutorialPlayer = player::playerInstGetTutorialPlayer();
  return tutorial && tutorialPlayer != nullptr ? tutorialPlayer : player::playerInstGetLocalPlayer();
}

// The session key of the signed in user, -1 when the user is not signed in.
inline uint32_t LocalSessionKey() {
  const uint32_t user = live::liveUiSystemGetUser();
  if (live::liveUserGroupIsSignedIn(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// Lists
// ---------------------------------------------------------------------------------------------------------------------

// The inlined dsList2RemoveBlock: the block taken out of the list, the blocks after it moved down over it.
inline void List2RemoveBlock(ds::dsList2_s* list, void* block) {
  uint8_t* const at = static_cast<uint8_t*>(block);
  uint8_t* const last = list->top.get() - list->blockSize;
  if (at < last) {
    std::memmove(at, at + list->blockSize, static_cast<std::size_t>(last - at));
  }
  list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFFu);
  list->top = list->top.get() - list->blockSize;
}

// The inlined dsList2AddBlock: a block on the end of the list, the list grown by its allocSize blocks first when it is
// full. The new block.
inline void* List2AddBlock(ds::dsList2_s* list) {
  if (list->top.get() == list->max.get()) {
    uint8_t* const blocks = list->base;
    const uint32_t used = static_cast<uint32_t>(list->top.get() - blocks);
    const uint32_t size = static_cast<uint32_t>(list->allocSize) * list->blockSize + used;
    uint8_t* const grown = static_cast<uint8_t*>(blocks != nullptr ? gl::glMemRealloc(blocks, size) : gl::glMemAlloc(size));
    list->base = grown;
    list->top = grown + used;
    list->max = grown + size;
  }
  uint8_t* const block = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = block + list->blockSize;
  return block;
}

// Every entry of a list of avatars (blocks of one Ptr) holding `avatar` taken out, `removed` called after each.
// Retail quirk: the walk steps on past the entry that moved down into a removed one's place, so of two neighbours
// holding the avatar the second stays.
template <typename OnRemoved>
void RemoveFromAvatarList(ds::dsList2_s* list, const avatar::avatarInst_s* avatar, OnRemoved removed) {
  for (uint8_t* entry = list->base; entry < list->top.get(); entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry)->get() == avatar) {
      List2RemoveBlock(list, entry);
      removed();
    }
  }
}

// The inlined unlink of a node of a doubly linked list: its neighbours joined, its own links cleared.
inline void UnlinkNode(ds::dsLinkedListNode_s* node) {
  scene::SceneListUnlink(node);
}

// ---------------------------------------------------------------------------------------------------------------------
// Animals
// ---------------------------------------------------------------------------------------------------------------------

// An animal's strategy let go by the controller that held it: entityStrategyPinataAnimalControllerSet with no
// controller, which the controllers inline (no controller, no look at target, and the ui told when this box's cursor
// directs the animal).
inline void ReleaseControlledStrategy(actor::actorStrategyInst_s* strategy) {
  entity::entityStrategyPinataAnimalControllerSet(reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(strategy), nullptr);
}

// The inlined sceneAvatarRemoveInstX (an avatar not being removed already taken out of its parent and removed): the
// scene's own native version.
inline void RemoveAvatar(avatar::avatarInst_s* avatar) {
  scene::sceneAvatarRemoveInstX(avatar);
}

// The pinata stats of an actor (its juice +120, the juice's stats unit +48, the unit's data), null when it has none.
inline stats::statsCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  if (juice == nullptr) {
    return nullptr;
  }
  stats::statsManagerUnit_s* const unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// strncpy_s(dst, N, src, N - 1): at most N - 1 characters of src, then a terminator.
template <std::size_t N>
inline void CopyName(char (&dst)[N], const char* src) {
  std::size_t i = 0;
  for (; i < N - 1 && src[i] != '\0'; ++i) {
    dst[i] = src[i];
  }
  dst[i] = '\0';
}

// The turn to face goals of the fight and meet controllers: a fresh goal of `type` goes in after the current goal of
// the avatar's mind and becomes the current one; then the animal turns to face the target's position (goal 83, 5
// seconds) and pops its state (goal 38 with the PopState transition).
inline void TurnToFaceGoals(avatar::avatarInst_s* avatar, avatar::avatarInst_s* target, uint32_t type) {
  constexpr float kFaceSeconds = 5.0f;  // 0x820E6E90
  actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
  ml::mlVec pos;
  avatar::avatarPosGet(target, &pos);
  actor::actorMindGoal_s* const goal = actor::meAllocateAndInitialiseGoal(type);
  ds::dsLinkedListNode_s* const node = &goal->link;
  ds::dsLinkedListNode_s* const head = mind->_goal.current;
  ds::dsLinkedListNode_s* const next = head->nextPtr;
  head->nextPtr = node;
  node->prevPtr = head;
  node->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
  mind->_goal.current = node;
  auto* const turn = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_TurnToFacePoint));
  auto* const pop = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(pop->extra.transitionDb, "supportPinataActorStateTransition_PopState");
  turn->extra.tolerance = kFaceSeconds;
  turn->extra.targetPosition = pos;
}

// The inlined resident test of an animal: of tag class 0 or 2 (+136), with a body, and not yet wanting to be a
// resident (the body's flag byte +0x460).
inline bool CanBecomeResident(avatar::avatarInst_s* avatar) {
  const int32_t mode = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (mode != 0 && mode != 2) {
    return false;
  }
  actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
  return body != nullptr && reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(body)->flags[pinataactor::kFlagWantResident] == 0;
}

// The animal made a resident where it may become one (supportPinataMsg_Send_SetResident(avatar, 1, 1)).
inline void MakeResident(avatar::avatarInst_s* avatar) {
  if (CanBecomeResident(avatar)) {
    support::supportPinataMsg_Send_SetResident(avatar, 1, 1);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Entry points
// ---------------------------------------------------------------------------------------------------------------------

// The spawn hubs a helper's entry point asset allows, one byte per hub in `allowed` (256 bytes, cleared first): the
// asset's entries (garden::gardenEntryPointAsset_s) open from the start, or any of them in just for fun mode, or one
// whose auto player stat 29 the current player has. False when the asset does not open (`allowed` is then left as it
// was).
inline bool AllowedSpawnHubs(const uint8_t* entryPoint, uint8_t* allowed) {
  const auto* const data = static_cast<const garden::gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(entryPoint));
  if (data == nullptr) {
    return false;
  }
  gl::glMemClear1(allowed, 0, 256);
  for (const garden::gardenEntryPointEntry_s& entry : data->entries) {
    bool allow = entry.stat == garden::kEntryPointOpen || player::playerInstGetJustForFunFlag() != 0;
    if (!allow) {
      allow = support::supportPinataMsg_Send_QueryAutoPlayerStat(29, entry.stat, player::playerInstGetCurrentPlayer()) != 0;
    }
    if (allow && entry.markerId < 256) {
      allowed[entry.markerId] = 1;
    }
  }
  asset::assetManCloseData(data);
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Serialising
// ---------------------------------------------------------------------------------------------------------------------

// A phrase asset name the helpers save (128 bytes), a member structure of node 1001 holding one string ("text").
inline constexpr uint32_t kPhraseBytes = 128;
struct entityScenePinataPhrase_s {
  char text[kPhraseBytes];
};

inline int32_t entityScenePinataPhrase_Serialise(serialise::serialiseStream_s* stream, entityScenePinataPhrase_s* phrase) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityScenePinataPhrase_s));
  serialise::RWString(stream, phrase->text, kPhraseBytes, "text");
  return 1;
}

// Three phrase names, each a member structure under `name`, as a loop.
inline void SerialisePhrases(serialise::serialiseStream_s* stream, entityScenePinataPhrase_s (&phrases)[3], const char* name) {
  constexpr uint32_t kNodePhrase = 1001;
  for (entityScenePinataPhrase_s& phrase : phrases) {
    serialise::RWStructure(stream, &phrase, name, kNodePhrase, 1, entityScenePinataPhrase_Serialise);
  }
}

}  // namespace detip::native::entity::scenecontrol
