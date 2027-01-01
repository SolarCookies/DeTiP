// entity_strategy_pinata_animal_talktoplayer, native: an animal talking to the player: it turns to the camera, shows its
// speech bubble and plays the talk transition, and hands back to its next strategy once the talk is dismissed.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The talk's modes (_talkToPlayer.state).
constexpr int32_t kTalkModeTalking = 1;
constexpr int32_t kTalkModeTurning = 2;

// The pinata body's flag bytes (pinataactorBodyInst_s.flags, from body +1040).
constexpr uint32_t kBodyFlagTurning = 58;         // body +1098
constexpr uint32_t kBodyFlagTalkDismissed = 71;   // body +1111
constexpr uint32_t kBodyFlagTalking = 87;         // body +1127

constexpr int32_t kNetTurnPending = 4;  // the talk to player data (actor +3684) while a network turn to talk is pending
constexpr uint32_t kAbilityTalk = 20;
constexpr float kTurnSpeed = 5.0f;  // 0x820E6E90

constexpr uint32_t kNodeAssetIdString = 1001;        // the 128 byte asset id string
constexpr uint32_t kNodeSpeechParams = 0xFFFFAFC9u;  // uiXuiClassSpeechBubbleParams_s (-20535)

// The scene's cursors (the pinata workspace's), null without a scene.
scene::scenePinataCursorTargets_s* SceneCursors(avatar::avatarInst_s* actor) {
  app::appScene_s* scene = actor->scene;
  return scene != nullptr ? app::appSceneGetPinataCursors(scene) : nullptr;
}

pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

// The talk's optional params as the speech bubble's own serialiser reads them: the bubble's params structure
// (uiXuiSpeechBubbleParams_s, four floats), which this module keeps as its 16 bytes.
int32_t SerialiseBubbleParams(serialise::serialiseStream_s* stream, ui::uiXuiClassSpeechBubbleParams_s* params) {
  static_assert(sizeof(ui::uiXuiClassSpeechBubbleParams_s) == 4 * sizeof(float));
  return ui::uiXuiClassSpeechBubbleParams_Serialise(stream, reinterpret_cast<ui::uiXuiSpeechBubbleParams_s*>(params));
}

}  // namespace

// entityStrategyPinataAnimalTalkToPlayerTick(strategy): a dismissed talk ends (the body released, the next strategy
// queued) and returns 1. While turning to the camera, once the goals ran out the animal talks (a pending network turn
// is answered first). Talking starts the speech bubble (unless it runs for a remote box) for the player's cursor and
// plays the talk transition. Else 0.
int32_t entityStrategyPinataAnimalTalkToPlayerTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalTalkToPlayer_s& talk = strategy->_talkToPlayer;
  if (body->flags[kBodyFlagTalkDismissed] != 0) {
    body->flags[kBodyFlagTalkDismissed] = 0;
    body->flags[kBodyFlagTalking] = 0;
    const int32_t next = talk.nextStrategy;
    talk.releasing = 0;
    if (next != 0 && next != kStrategyIdNone) {
      strategy->_selector.priorityNextStrategy = next;
      talk.nextStrategy = kStrategyIdNone;
    }
    return 1;
  }
  const int32_t mode = talk.state;
  if (mode == kTalkModeTurning) {
    if (!GoalListEmpty(mind)) {
      return 0;
    }
    talk.state = kTalkModeTalking;
    if (static_cast<int32_t>(pinataactor::PinataActorOf(actor)->talkToPlayerData.state) == kNetTurnPending) {
      support::supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse(actor);
    }
    return 0;
  }
  if (mode != kTalkModeTalking) {
    return 0;
  }
  if (talk.runningForRemote == 0) {
    cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(reinterpret_cast<cursor::cursorMain_s*>(SceneCursors(actor)), pinataactor::PinataActorOf(actor)->talkToPlayerData.sessionKey);
    if (cursor != nullptr) {
      const ui::uiXuiClassSpeechBubbleParams_s* option = talk.optionalParamsSet != 0 ? &talk.optionalParams : nullptr;
      support::supportPinataActorInteractionShowSpeechBubbleForActor(actor, talk.speech, talk.playerMustListen, option, talk.saveSpeech, talk.phraseType, cursor);
    }
  }
  body->flags[kBodyFlagTurning] = 0;
  body->flags[kBodyFlagTalking] = 1;
  talk.state = 0;
  AddTransitionGoal(mind, support::supportPinataActorStateTransitionGetName(static_cast<uint32_t>(talk.standState)));
  return 0;
}
DETIP_NATIVE(sub_824B2A08, entityStrategyPinataAnimalTalkToPlayerTick);

// meTurnToCamera(strategy, mind): the animal turns (at speed 5) to its fixed position, or else to the camera of the
// scene's shown cursor (or its partner, noted in oldCameraPos), pops its state, and its talk ability is modified.
void meTurnToCamera(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  entityStrategyPinataAnimalTalkToPlayer_s& talk = strategy->_talkToPlayer;
  ml::mlVec cameraPos;
  const ml::mlVec* pos = &talk.turnToFacePt;
  if (talk.useTurnToFacePt == 0) {
    scene::scenePinataCursorTargets_s* cursors = SceneCursors(Actor(strategy));
    cursor::cursorInst_s* cursor = cursors != nullptr ? static_cast<cursor::cursorInst_s*>(cursors->cursorShown) : nullptr;
    if (*cursor::cursorInstGetUsesPartner(cursor) != 0) {
      cursor = cursor::cursorInstGetPartnerCursor(cursor);
    }
    avatar::avatarPosGet(cursor::cursorInstGetCameraAvatar(cursor), &cameraPos);
    pos = &cameraPos;
    talk.oldCameraPos = *pos;
  }
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint);
  AddTransitionGoal(mind, kTransitionPopState);
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(goal);
  turn->extra.tolerance = kTurnSpeed;
  turn->extra.targetPosition = *pos;
  support::supportPinataMsg_Send_AbilityModify(mind->actor, kAbilityTalk, 0);
}
DETIP_NATIVE(sub_824B2B70, meTurnToCamera);

// entityStrategyPinataAnimalTalkToPlayer_Serialise(stream, talk): the talk to player state (228 bytes): state,
// talkInitiated, speech, playerMustListen, nextStrategy, stopWaitingEnabled, oldCameraPos, standState,
// optionalParams, optionalParamsSet, saveSpeech, phraseType, runningForRemote, turnToFacePt, useTurnToFacePt,
// releasing.
int32_t entityStrategyPinataAnimalTalkToPlayer_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalTalkToPlayer_s* talk) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalTalkToPlayer_s));
  serialise::RWIntLeaveSuccess(stream, &talk->state, "state");
  serialise::RWBool(stream, &talk->talkInitiated, "talkInitiated");
  serialise::RWStructure(stream, &talk->speech, "speech", kNodeAssetIdString, 1, +[](serialise::serialiseStream_s* s, char (*speech)[128]) { return audio::assetIdText_Serialise(s, *speech); });
  serialise::RWBool(stream, &talk->playerMustListen, "playerMustListen");
  serialise::RWIntLeaveSuccess(stream, &talk->nextStrategy, "nextStrategy");
  serialise::RWBool(stream, &talk->stopWaitingEnabled, "stopWaitingEnabled");
  serialise::RWStructure(stream, &talk->oldCameraPos, "oldCameraPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWIntLeaveSuccess(stream, &talk->standState, "standState");
  serialise::RWStructure(stream, &talk->optionalParams, "optionalParams", kNodeSpeechParams, 1, SerialiseBubbleParams);
  serialise::RWBool(stream, &talk->optionalParamsSet, "optionalParamsSet");
  serialise::RWBool(stream, &talk->saveSpeech, "saveSpeech");
  serialise::RWIntLeaveSuccess(stream, &talk->phraseType, "phraseType");
  serialise::RWBool(stream, &talk->runningForRemote, "runningForRemote");
  serialise::RWStructure(stream, &talk->turnToFacePt, "turnToFacePt", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWBool(stream, &talk->useTurnToFacePt, "useTurnToFacePt");
  serialise::RWBool(stream, &talk->releasing, "releasing");
  return 1;
}
DETIP_NATIVE(sub_824B2C78, entityStrategyPinataAnimalTalkToPlayer_Serialise);

}  // namespace detip::native::entity
