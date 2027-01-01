// support_pinata_actor_talktoplayer, native: a pinata talking to the player: the talk data an actor keeps (its state,
// the speech asset and how the player must listen), starting and stopping the talk, its tick, and the queries the
// strategies and the player code make about it.
//
// The helpers talking to the player are marked one bit each, by their mini game slot, in the pinata saving workspace's
// word that holds saves off (scenePinataSavingWorkspace_s.saveBusy, the guest's 0x83DBEDA8), so no save is taken while
// one talks. The guest's table of the bits (0x82BA6CB8) holds 1 << i at index i.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {


constexpr const char* kNullAid = "";       // 0x8210A1B0, an empty asset id
constexpr uint32_t kSpeechAssetSize = 128;
constexpr uint32_t kSessionKeyByte = 172;  // the byte of the start's settings the talk keeps as its session key

constexpr uint32_t kStrategyTalkToPlayer = 1219;
constexpr int32_t kStandStateTurn = 98;
constexpr uint32_t kAbilityTalking = 20;

// The slot of the talk control in the juice's interaction control (its owner box's key, 0xFF for none, and whether
// this box holds it).
constexpr uint32_t kTalkSlot = 1;
constexpr uint8_t kNoOwner = 0xFF;

// The first mini game slot the talk bits count from.
constexpr uint32_t kTalkFlagBase = 18;

constexpr uint32_t kNodeAssetIdText = 1001;
constexpr uint32_t kNodeSpeechBubbleParams = 0xFFFFAFC9u;  // -20535

supportPinataTalkToPlayerDataLayout_s* TalkData(avatar::avatarInst_s* actor) {
  return AsTalkToPlayerDataLayout(&PinataActor(actor)->talkToPlayerData);
}

// The talk bit of an actor's mini game slot, and the word it goes in.
uint32_t TalkFlagBit(avatar::avatarInst_s* actor) {
  return 1u << supportPinataSceneGetMinigameSlot(actor, kTalkFlagBase);
}

int32_t& TalkFlags() {
  return scene::scenePinataSavingGetWorkspace()->saveBusy;
}

// The actor's talk control, null when it has no juice.
pinatajuice::pinatajuiceInteractionEntry_s* Interaction(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  if (juice == nullptr) {
    return nullptr;
  }
  return &juice->interactionCtrl.entries[kTalkSlot];
}

// The talk control is owned by no box.
bool InteractionUnowned(const pinatajuice::pinatajuiceInteractionEntry_s* interaction) {
  return interaction->key == kNoOwner;
}

// A member structure of the talk data saved through its own serialiser between a begin (its address registered) and an
// end; a failed begin or end clears a read member and fails the stream. The serialiser's answer is not kept.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t size, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, 1) != 0) {
    serialise(stream, member);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

// The talk's optional params as the speech bubble's own serialiser reads them: the bubble's params structure
// (uiXuiSpeechBubbleParams_s, four floats), which this module keeps as its 16 bytes.
int32_t SerialiseBubbleParams(serialise::serialiseStream_s* stream, ui::uiXuiClassSpeechBubbleParams_s* params) {
  static_assert(sizeof(ui::uiXuiClassSpeechBubbleParams_s) == 4 * sizeof(float));
  return ui::uiXuiClassSpeechBubbleParams_Serialise(stream, reinterpret_cast<ui::uiXuiSpeechBubbleParams_s*>(params));
}

}  // namespace

// supportPinataActorTalkToPlayerStart(actor, speech, mustListen, standState, phraseType, settings): the actor starts to
// talk to the player, when this box holds its talk control once asked for: the talk data set up (waiting, or remote on
// a box that does not own the actor) and, on the host, the talk bit of its slot raised.
void supportPinataActorTalkToPlayerStart(avatar::avatarInst_s* actor, const char* speech, uint32_t mustListen, int32_t standState, int32_t phraseType, const uint8_t* settings) {
  supportPinataTalkToPlayerDataLayout_s* talk = TalkData(actor);
  pad::padHardwareRumbleReset();
  if (!IsClient()) {
    const uint32_t bit = TalkFlagBit(actor);
    TalkFlags() = static_cast<int32_t>(bit | static_cast<uint32_t>(TalkFlags()));
  }
  supportPinataActorInteractionNetSyncRequestControl(actor);
  const pinatajuice::pinatajuiceInteractionEntry_s* interaction = Interaction(actor);
  if (interaction == nullptr || interaction->value == 0) {
    return;
  }
  talk->playerMustListen = mustListen;
  talk->standState = standState;
  talk->saveSpeech = 0;
  talk->state = kTalkWaiting;
  talk->phraseType = phraseType;
  talk->sessionKey = settings[kSessionKeyByte];
  if (speech != nullptr) {
    CopyName(talk->speechAsset, kSpeechAssetSize, speech);
  } else {
    talk->speechAsset[0] = '\0';
  }
  talk->hasOptionalParams = 0;
  if (!IsLocal(actor)) {
    talk->state = kTalkRemote;
  }
}
DETIP_NATIVE(sub_825577A0, supportPinataActorTalkToPlayerStart);

// supportPinataActorTalkToPlayerTick(actor): the talk moves on: a waiting talk on the owning box hands the speech to the
// strategy (and the body starts talking) while the talk control has no owner box, or is stopped when the control is not
// held; an owned idle one turns while the control has an owner; a talking one stops when the body has a talk pending,
// a turning one when the control has no owner.
void supportPinataActorTalkToPlayerTick(avatar::avatarInst_s* actor) {
  supportPinataTalkToPlayerDataLayout_s* talk = TalkData(actor);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  switch (talk->state) {
    case kTalkIdle: {
      if (!IsLocal(actor)) {
        return;
      }
      const pinatajuice::pinatajuiceInteractionEntry_s* interaction = Interaction(actor);
      if (interaction != nullptr && InteractionUnowned(interaction)) {
        return;
      }
      talk->state = kTalkTurning;
      return;
    }
    case kTalkWaiting: {
      const pinatajuice::pinatajuiceInteractionEntry_s* interaction = Interaction(actor);
      if (interaction == nullptr || !InteractionUnowned(interaction)) {
        if (interaction != nullptr && interaction->value != 0) {
          return;
        }
        supportPinataMsg_Send_TalkToPlayerStop(actor, nullptr);
        return;
      }
      if (!IsLocal(actor)) {
        talk->state = kTalkRemote;
        return;
      }
      entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
      entity::entityStrategyPinataAnimalTalkToPlayer_s& command = strategy->_talkToPlayer;
      const ui::uiXuiClassSpeechBubbleParams_s* params = talk->hasOptionalParams != 0 ? &talk->optionalParams : nullptr;
      const char* speech = talk->speechAsset;
      if (asset::assetIdIsEqual(speech, kNullAid) != 0) {
        speech = nullptr;
      }
      command.talkInitiated = 1;
      command.saveSpeech = talk->saveSpeech;
      command.standState = talk->standState;
      command.playerMustListen = talk->playerMustListen;
      if (params != nullptr) {
        command.optionalParams = *params;
        command.optionalParamsSet = 1;
      } else {
        command.optionalParamsSet = 0;
      }
      command.oldCameraPos = {};
      if (speech != nullptr) {
        CopyName(command.speech, kSpeechAssetSize, speech);
      } else {
        command.phraseType = talk->phraseType;
        command.speech[0] = '\0';
      }
      const uint32_t activeId = strategy->_strategy.strategyId;
      command.runningForRemote = 0;
      command.useTurnToFacePt = 0;
      command.nextStrategy = static_cast<int32_t>(activeId);
      Flag(body, kFlagTalking) = 1;
      Flag(body, kFlagTalkPending) = 0;
      talk->state = kTalkTalking;
      return;
    }
    case kTalkTalking:
      if (!IsLocal(actor) || Flag(body, kFlagTalkPending) == 0) {
        return;
      }
      supportPinataActorTalkToPlayerStop(actor);
      return;
    case kTalkTurning: {
      const pinatajuice::pinatajuiceInteractionEntry_s* interaction = Interaction(actor);
      if (interaction == nullptr || !InteractionUnowned(interaction)) {
        return;
      }
      supportPinataActorTalkToPlayerStop(actor);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_825578B0, supportPinataActorTalkToPlayerTick);

// supportPinataActorTalkToPlayerStop(actor): the talk ends: the talk control released when held, the strategy's talk
// command dropped on the owning box (its talking ability set back; a talk to player strategy marks itself releasing,
// which leaves the body's pending flag up), the body no longer talking, the talk idle and, on the host, the slot's talk
// bit cleared.
void supportPinataActorTalkToPlayerStop(avatar::avatarInst_s* actor) {
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  const pinatajuice::pinatajuiceInteractionEntry_s* interaction = Interaction(actor);
  if (interaction != nullptr && interaction->value != 0) {
    supportPinataActorInteractionNetSyncSendReleaseControl(actor, kTalkSlot);
  }
  if (IsLocal(actor)) {
    entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
    if (strategy != nullptr && strategy->_talkToPlayer.talkInitiated != 0) {
      entity::entityStrategyPinataAnimalTalkToPlayer_s& command = strategy->_talkToPlayer;
      command.talkInitiated = 0;
      supportPinataMsg_Send_AbilityModify(StrategyActor(strategy), kAbilityTalking, command.stopWaitingEnabled);
      const uint32_t activeId = strategy->_strategy.strategyId;
      command.speech[0] = '\0';
      if (activeId == kStrategyTalkToPlayer) {
        command.releasing = 1;
      }
      if (command.releasing != 0) {
        Flag(body, kFlagTalkPending) = 1;
      }
    }
    Flag(body, kFlagTalking) = 0;
  }
  TalkData(actor)->state = kTalkIdle;
  const uint32_t bit = TalkFlagBit(actor);
  const uint32_t flags = static_cast<uint32_t>(TalkFlags());
  if ((bit & flags) != 0 && !IsClient()) {
    TalkFlags() = static_cast<int32_t>(flags & ~TalkFlagBit(actor));
  }
}
DETIP_NATIVE(sub_82557B50, supportPinataActorTalkToPlayerStop);

// supportPinataActorTalkToPlayerIsWaitingToTalk(actor): 1 while the talk waits (or runs remotely), while the owned body
// talks, or while an owned talk turns.
int32_t supportPinataActorTalkToPlayerIsWaitingToTalk(avatar::avatarInst_s* actor) {
  const uint32_t state = TalkData(actor)->state;
  const bool waiting = state == kTalkWaiting || state == kTalkRemote;
  const bool talking = IsLocal(actor) && Flag(PinataBody(actor), kFlagTalking) != 0;
  const bool turning = IsLocal(actor) && state == kTalkTurning;
  return waiting || talking || turning ? 1 : 0;
}
DETIP_NATIVE(sub_82557C70, supportPinataActorTalkToPlayerIsWaitingToTalk);

// supportPinataActorTalkToPlayerIsTalking(actor): 1 while the talk runs; on the owning box also while the body has a
// talk pending or listens, or the strategy is the talk to player one.
int32_t supportPinataActorTalkToPlayerIsTalking(avatar::avatarInst_s* actor) {
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  if (IsLocal(actor)) {
    if (Flag(body, kFlagTalkPending) != 0 || Flag(body, kFlagListening) != 0) {
      return 1;
    }
    const entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
    if (strategy == nullptr) {
      return 0;
    }
    if (strategy->_strategy.strategyId == kStrategyTalkToPlayer) {
      return 1;
    }
  }
  return TalkData(actor)->state == kTalkTalking ? 1 : 0;
}
DETIP_NATIVE(sub_82557D38, supportPinataActorTalkToPlayerIsTalking);

// supportPinataActorTalkToPlayerCheckCanTalk(actor): 1 when the actor can talk: its juice's stats allow it, it has
// something to say (its speech bank's random gossip, or one of its three phrase lists not empty), and on the owning box
// its strategy does not handle the talk interrupt itself. (The original reads a missing speech bank's or phrase list's
// fields near guest address 0; natively a missing one has nothing to say.)
uint32_t supportPinataActorTalkToPlayerCheckCanTalk(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  if (juice == nullptr) {
    return 0;
  }
  const stats::statsActorCommon_s* stats = JuiceStats(juice);
  if (stats == nullptr || stats::statsActorGetCanTalk(stats) == 0) {
    return 0;
  }
  const pinataactor::pinataactorSpeechbankInst_s* speechbank = PinataActor(actor)->speechbank;
  if (speechbank == nullptr) {
    return 0;
  }
  if (speechbank->randomGossipEnabled == 0) {
    bool any = false;
    for (const Ptr<ds::dsList_s>& list : speechbank->list) {
      if (list != nullptr && list->top != list->base) {
        any = true;
        break;
      }
    }
    if (!any) {
      return 0;
    }
  }
  if (!IsLocal(actor)) {
    return 1;
  }
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  return entity::entityStrategyPinataAnimalInterruptIsActivelyHandledByStrategy(strategy, static_cast<int32_t>(strategy->_strategy.strategyId), actor) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82557DE0, supportPinataActorTalkToPlayerCheckCanTalk);

// supportPinataActorTalkToPlayerTurnFinishedResponse(actor, pos): a turning talk hands the strategy a turn command (stand
// state 98, run for the remote box, to face pos when given), the body talks and the slot's talk bit goes up.
void supportPinataActorTalkToPlayerTurnFinishedResponse(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  if (TalkData(actor)->state != kTalkTurning) {
    return;
  }
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  entity::entityStrategyPinataAnimalTalkToPlayer_s& command = strategy->_talkToPlayer;
  const uint32_t activeId = strategy->_strategy.strategyId;
  command.talkInitiated = 1;
  command.standState = kStandStateTurn;
  command.runningForRemote = 1;
  command.nextStrategy = static_cast<int32_t>(activeId);
  if (pos != nullptr) {
    command.turnToFacePt = *pos;
    command.useTurnToFacePt = 1;
  } else {
    command.useTurnToFacePt = 0;
  }
  Flag(body, kFlagTalking) = 1;
  Flag(body, kFlagTalkPending) = 0;
  const uint32_t bit = TalkFlagBit(actor);
  TalkFlags() = static_cast<int32_t>(bit | static_cast<uint32_t>(TalkFlags()));
}
DETIP_NATIVE(sub_82557EC8, supportPinataActorTalkToPlayerTurnFinishedResponse);

// supportPinataTalkToPlayerData_Serialise(stream, data): the talk data (the state and phrase type without keeping their
// results, as the original's enum fields). Returns 1.
int32_t supportPinataTalkToPlayerData_Serialise(serialise::serialiseStream_s* stream, supportPinataTalkToPlayerData_s* data) {
  supportPinataTalkToPlayerDataLayout_s* talk = AsTalkToPlayerDataLayout(data);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataTalkToPlayerDataLayout_s)));
  serialise::RWIntLeaveSuccess(stream, &talk->state, "state");
  SerialiseMember<char>(stream, talk->speechAsset, "speechAsset", kNodeAssetIdText, kSpeechAssetSize, audio::assetIdText_Serialise);
  serialise::RWBool(stream, &talk->playerMustListen, "playerMustListen");
  serialise::RWInt(stream, &talk->standState, "standState");
  SerialiseMember<ui::uiXuiClassSpeechBubbleParams_s>(stream, &talk->optionalParams, "optionalParams", kNodeSpeechBubbleParams, static_cast<uint32_t>(sizeof(ui::uiXuiClassSpeechBubbleParams_s)), SerialiseBubbleParams);
  serialise::RWBool(stream, &talk->hasOptionalParams, "hasOptionalParams");
  serialise::RWBool(stream, &talk->saveSpeech, "saveSpeech");
  serialise::RWIntLeaveSuccess(stream, &talk->phraseType, "phraseType");
  serialise::RWFloat(stream, &talk->oldCamPitch, "oldCamPitch");
  serialise::RWFloat(stream, &talk->oldCamDist, "oldCamDist");
  return 1;
}
DETIP_NATIVE(sub_82557F78, supportPinataTalkToPlayerData_Serialise);

}  // namespace detip::native::support
