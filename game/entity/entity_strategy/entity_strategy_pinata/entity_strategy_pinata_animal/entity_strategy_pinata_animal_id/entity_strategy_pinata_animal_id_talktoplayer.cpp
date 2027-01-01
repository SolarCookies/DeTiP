// entity_strategy_pinata_animal_id_talktoplayer, native: the strategy where an animal talks to the player.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodyAwake = 1139;  // u8
constexpr uint32_t kInterruptMask = 0x10000800;
constexpr uint32_t kMsgTalkSkipped = 173;
constexpr uint32_t kMsgTalkBegin = 292;
constexpr uint32_t kMsgTalkEnded = 661;
constexpr uint32_t kAbilityTalk = 20;
constexpr uint32_t kHelperBase = 23;  // the first of the helpers' flag bits

// objMsg_e 292: the talk begins; the animal answers its speech at +8.
struct entityMsgTalkBegin_s {
  obj::objMsg_s header;
  uint32_t ability;                     // +0x04 20
  uint32_t speech;                      // +0x08 the answer
  uint32_t unknown_0C;                  // +0x0C 0
  uint32_t unknown_10;                  // +0x10 0
  Ptr<player::playerInst_s> host;       // +0x14 the host's player
};

// The can do counts a talk holds (g_uiGameCanDoSets): its own (+232) and the set's total (+244).
constexpr uint32_t kCanDoTalk = 232;
constexpr uint32_t kCanDoTotal = 244;

// The two counts of the can do set in use, when it is 0 or 1.
bool CurrentPlayerBusy(int32_t** a, int32_t** b) {
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return false;
  }
  *a = ui::uiGameCanDoGetCount(set, kCanDoTalk);
  *b = ui::uiGameCanDoGetCount(set, kCanDoTotal);
  return true;
}

// The helper bit of the actor's minigame slot (the table at 0x82BA6CB8 holds 1 << slot).
uint32_t HelperBit(avatar::avatarInst_s* actor) {
  return 1u << support::supportPinataSceneGetMinigameSlot(actor, kHelperBase);
}

// Whether the juice may send: no live session running, or this box hosts it.
bool MaySendToSession() {
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  return session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0;
}

// The actor's interaction possible flag set, and its juice told (when the live session is not running, or is hosted
// here).
void SetInteractionPossible(avatar::avatarInst_s* actor, uint32_t possible) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice == nullptr) {
    return;
  }
  juice->interactionPossible = possible;
  if (MaySendToSession()) {
    // The original's third argument is the juice's +404 (its float icons' pulse flag).
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, possible, juice->floaticons.pulseActive);
  }
}

}  // namespace

// entityStrategyPinataAnimalIdTalkToPlayerInit(strategy): the talk begins: message 292 asks the animal for its speech,
// its talk ability takes that, the animal stands and turns to the camera, its helper flag is set, interactions are
// blocked, and the local user's busy counters count up.
void entityStrategyPinataAnimalIdTalkToPlayerInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTalkToPlayer_s* talk = &strategy->_talkToPlayer;
  talk->skipped = 0;
  talk->heldPlayer = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityMsgTalkBegin_s msg{};
  obj::objMsgInit(&msg.header, kMsgTalkBegin);
  msg.host = player::playerMainGetHost();
  msg.unknown_0C = 0;
  msg.ability = kAbilityTalk;
  msg.unknown_10 = 0;
  SendToAvatar(actor, &msg.header);
  const uint32_t speech = msg.speech;
  talk->stopWaitingEnabled = speech;  // the field the save names stopWaitingEnabled holds the speech answered
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityTalk, speech);
  actor::actorMindGoalListClear(mind);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  talk->state = 2;
  meTurnToCamera(strategy, mind);
  uint32_t* talking = player::playerGetHelpersTalkingFlags();
  *talking |= HelperBit(actor);
  SetInteractionPossible(actor, 0);
  if (live::liveSessionInstIsUserLocal(0, pinataactor::PinataActorOf(actor)->talkToPlayerData.sessionKey) == 0) {
    talk->countedBusy = 0;
    return;
  }
  int32_t* a = nullptr;
  int32_t* b = nullptr;
  if (CurrentPlayerBusy(&a, &b)) {
    ++*a;
    ++*b;
  }
  talk->countedBusy = 1;
}
DETIP_NATIVE(sub_82499818, entityStrategyPinataAnimalIdTalkToPlayerInit);

// entityStrategyPinataAnimalIdTalkToPlayerRelease(strategy): the talk ends: the held player record let go, the helper
// flag cleared, interactions allowed again, the busy counters counted down (never below 0) and message 661 sent to the
// ui.
void entityStrategyPinataAnimalIdTalkToPlayerRelease(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTalkToPlayer_s* talk = &strategy->_talkToPlayer;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (talk->heldPlayer != 0) {
    // Without a scene the original reads its record at guest address 0 (where nothing is held).
    cursor::cursorInst_s* player = AvatarScene(actor) != nullptr ? app::appSceneGetPinataCursor(AvatarScene(actor)) : nullptr;
    if (player != nullptr && *cursor::cursorInstGetHeldByTalk(player) != 0) {
      *cursor::cursorInstGetHeldByTalk(player) = 0;
      int32_t* count = cursor::cursorInstGetHoldCount(player);
      --*count;
    }
    talk->heldPlayer = 0;
  }
  uint32_t* talking = player::playerGetHelpersTalkingFlags();
  *talking &= ~HelperBit(actor);
  SetInteractionPossible(actor, 1);
  if (talk->countedBusy != 0) {
    int32_t* a = nullptr;
    int32_t* b = nullptr;
    if (CurrentPlayerBusy(&a, &b)) {
      if (*a > 0) {
        --*a;
      }
      if (*b > 0) {
        --*b;
      }
    }
    talk->countedBusy = 0;
  }
  obj::objMsg_s ended;
  obj::objMsgInit(&ended, kMsgTalkEnded);
  ui::uiSystemMessageHandler(&ended);
}
DETIP_NATIVE(sub_824999C8, entityStrategyPinataAnimalIdTalkToPlayerRelease);

// entityStrategyPinataAnimalIdTalkToPlayerCanDo(strategy): 1 while awake, else 0.
float entityStrategyPinataAnimalIdTalkToPlayerCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return PinataBodyFlag(Body(strategy), kBodyAwake) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824997E8, entityStrategyPinataAnimalIdTalkToPlayerCanDo);

// entityStrategyPinataAnimalIdTalkToPlayerTick(strategy): interrupts handled, the talk run, and once it ends the
// animal picks something else.
void entityStrategyPinataAnimalIdTalkToPlayerTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  if (entityStrategyPinataAnimalTalkToPlayerTick(strategy) != 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_82499B30, entityStrategyPinataAnimalIdTalkToPlayerTick);

// entityStrategyPinataAnimalIdTalkToPlayerMessage(strategy, msg): message 173 marks the talk skipped.
void entityStrategyPinataAnimalIdTalkToPlayerMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id == kMsgTalkSkipped) {
    strategy->_talkToPlayer.skipped = 1;
  }
}
DETIP_NATIVE(sub_82499B80, entityStrategyPinataAnimalIdTalkToPlayerMessage);

// entityStrategyPinataAnimalIdTalkToPlayerExitInterrupted(strategy): the animal stands up at once.
void entityStrategyPinataAnimalIdTalkToPlayerExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataActorStrategyStandQuick(strategy);
}
DETIP_NATIVE(sub_82499B98, entityStrategyPinataAnimalIdTalkToPlayerExitInterrupted);

}  // namespace detip::native::entity
