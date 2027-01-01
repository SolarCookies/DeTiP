// support_pinata_actor_interaction, native: the player's dealings with a pinata or a helper: who can take money, what a
// helper does when paid, the speech bubble over an actor, and players leaving the interactions they were part of.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

// The ruffians that can be bribed: tags 390 to 393 and 403.
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagRuffianBoss = 403;

// Text that starts with "aid_" is an asset name already and is shown as it is.
constexpr char kAidPrefix[] = {'a', 'i', 'd', '_'};

constexpr uint32_t kStrategyTalkToPlayer = 1219;

// The scene that is active (the scene workspace's units in state 1).
constexpr int32_t kSceneStateActive = 1;

// A juice interaction entry's key while no user takes part.
constexpr uint8_t kNoUser = 0xFF;

// The happy meter events a paid helper takes, by how much it was paid, and the value they carry (the meter's own).
constexpr uint32_t kEventCashTooLittle = 53;
constexpr uint32_t kEventCashLevel1 = 54;
constexpr uint32_t kEventCashLevel2 = 55;
constexpr uint32_t kEventCashLevel3 = 56;
constexpr uint32_t kEventCashLevel4 = 57;
constexpr int32_t kHappyValue = 32000;

// The phrase buffer the speech bank fills.
constexpr uint32_t kPhraseSize = pinataactor::kSpeechPhraseNameSize;

// A wait for the actor to stand, then the transition, both put at the head of the mind's goals (so the transition
// runs first, then the wait).
void QueueStandThenTransition(actor::actorMindInst_s* mind, const char* transition) {
  SetWaitForFlag(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_WaitForFlag), kBodyFlagIsStanding, 1);
  SetTransition(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GoToStateUsingButtons), transition);
}

// The first link of the scene's pinata list from `node` on whose avatar is not being deleted, null for none.
ds::dsLinkedListNode_s* FirstActiveLink(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

}  // namespace

// supportPinataActorInteractionCanBeGivenCash(actor): 1 for a ruffian that can be bribed or a hired helper.
int32_t supportPinataActorInteractionCanBeGivenCash(avatar::avatarInst_s* actor) {
  const int32_t tag = actor->_pinata.tag;
  if ((tag >= kTagRuffianFirst && tag <= kTagRuffianLast) || tag == kTagRuffianBoss) {
    return entity::scenecontrol::entitySceneControlPinataRuffiansGetCanRuffianBeBribed(actor) != 0 ? 1 : 0;
  }
  return supportPinataTagIsHiredHelp(tag) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8254FC68, supportPinataActorInteractionCanBeGivenCash);

// meSpeechBubbleClosed(playerTwo): the speech bubble's close callback: the targets of the ui game cursor of player two
// (nonzero playerTwo) or player one of the top most garden scene ticked. The original returns whatever its last call
// left in r3, which the ui never reads; natively 0.
uint32_t meSpeechBubbleClosed(uint32_t playerTwo) {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return 0;
  }
  cursor::cursorInst_s* ui = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), playerTwo != 0 ? 1 : 0);
  if (ui == nullptr) {
    return 0;
  }
  cursor::cursorToolBagTickTargets(cursor::cursorInstGetTargets(ui));
  return 0;
}
DETIP_NATIVE(sub_8254FCE8, meSpeechBubbleClosed);

// supportPinataActorInteractionShowSpeechBubbleForActor(actor, text, kind, extra, value, phrase, cursor): a speech
// bubble over the actor for the cursor's player. Text that is an asset name ("aid_...") is shown as it is; otherwise a
// random phrase of the phrase type from the actor's speech bank is picked, which also gives the strategy the actor
// follows after talking and the value shown. The actor's position and rotation are read into the same buffer and not
// used, as the original does.
uint32_t supportPinataActorInteractionShowSpeechBubbleForActor(avatar::avatarInst_s* actor, const char* text, uint32_t kind, const ui::uiXuiClassSpeechBubbleParams_s* extra, uint32_t value, int32_t phrase, cursor::cursorInst_s* cursor) {
  uint32_t phraseValue = 0;
  uint32_t nextStrategy = 0;
  char phraseText[kPhraseSize];
  const char* shown = text;
  if (text == nullptr || std::memcmp(text, kAidPrefix, sizeof(kAidPrefix)) != 0) {
    pinataactor::pinataactorSpeechbankInstGetRandomPhrase(PinataActor(actor)->speechbank, phraseText, &nextStrategy, &phraseValue, phrase);
    supportPinataActorInteractionSetTalkToPlayerNextStrategy(actor, static_cast<int32_t>(nextStrategy));
    shown = phraseText;
    value = phraseValue;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(actor, &rot);
  // The closed callback's context is the cursor's couch flag (+0x500), the word meSpeechBubbleClosed takes.
  void* const closedContext = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(cursor->couch)));
  return ui::uiGameShowSpeechBubble(cursor, shown, kind, actor, meSpeechBubbleClosed, closedContext, extra, 0, value);
}
DETIP_NATIVE(sub_8254FD68, supportPinataActorInteractionShowSpeechBubbleForActor);

// supportPinataActorInteractionSetTalkToPlayerNextStrategy(actor, strategy): the strategy the actor follows when it
// stops talking to the player. The box that owns the actor sets it while the actor talks; any other box asks the owner.
void supportPinataActorInteractionSetTalkToPlayerNextStrategy(avatar::avatarInst_s* actor, int32_t strategy) {
  if (!IsLocal(actor)) {
    supportPinataActorInteractionNetSyncSetTalkToPlayerNextStrategy(actor, strategy);
    return;
  }
  entity::entityStrategyPinataAnimalInst_s* strategies = AnimalStrategy(actor);
  if (strategies->_strategy.strategyId == kStrategyTalkToPlayer) {
    strategies->_talkToPlayer.nextStrategy = strategy;
  }
}
DETIP_NATIVE(sub_8254FE28, supportPinataActorInteractionSetTalkToPlayerNextStrategy);

// supportPinataActorInteractionUserLeft(user): the user taken out of every interaction entry of the active scene's
// pinatas this box owns. Each pinata it left is marked as possible for interaction again and tells the other boxes so,
// unless the running session holds the message back.
void supportPinataActorInteractionUserLeft(uint32_t user) {
  const int32_t key = static_cast<int8_t>(user);
  if (key <= -1) {
    return;
  }
  app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateActive);
  if (scene == nullptr) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = FirstActiveLink(app::appSceneGetFirstPinataNode(scene)); node != nullptr; node = FirstActiveLink(node->nextPtr)) {
    avatar::avatarInst_s* actor = avatar::avatarInstFromListNode(node);
    pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
    if (!IsLocal(actor) || juice == nullptr) {
      continue;
    }
    for (pinatajuice::pinatajuiceInteractionEntry_s& entry : juice->interactionCtrl.entries) {
      if (static_cast<int8_t>(entry.key) != key) {
        continue;
      }
      entry.key = kNoUser;
      pinatajuice::pinatajuiceInst_s* params = Juice(actor);
      if (params == nullptr) {
        continue;
      }
      params->interactionPossible = 1;
      if (SessionHoldsInteraction()) {
        continue;
      }
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(params->avatar, 1, params->floaticons.pulseActive);
    }
  }
}
DETIP_NATIVE(sub_8254FE98, supportPinataActorInteractionUserLeft);

// supportPinataActorInteractionHandleCashGiven(helper, cash): a hired helper paid. The amount picks a happy meter event
// by the helper's cash levels; too little makes it stand and look disappointed, more makes it stand and cheer once,
// twice or three times. 0 for an actor that is no hired helper, else 1. Retail quirk: a helper without a stats unit
// reads its cash levels from low guest memory; natively the accessor is handed the null stats.
uint32_t supportPinataActorInteractionHandleCashGiven(avatar::avatarInst_s* helper, int32_t cash) {
  entity::entityBodyPinataInst_s* body = PinataBody(helper);
  if (supportPinataTagIsHiredHelp(helper->_pinata.tag) == 0) {
    return 0;
  }
  const stats::statsActorCommon_s* stats = OwnStats(helper);
  actor::actorMindInst_s* mind = Mind(helper);
  uint32_t event = 0;
  int32_t cheers = 0;
  if (cash <= stats::statsActorGetCashLevel(stats, 0)) {
    event = kEventCashTooLittle;
    cheers = 0;
  } else if (cash <= stats::statsActorGetCashLevel(stats, 1)) {
    event = kEventCashLevel1;
    cheers = 1;
  } else if (cash <= stats::statsActorGetCashLevel(stats, 2)) {
    event = kEventCashLevel2;
    cheers = 1;
  } else if (cash <= stats::statsActorGetCashLevel(stats, 3)) {
    event = kEventCashLevel3;
    cheers = 2;
  } else {
    event = kEventCashLevel4;
    cheers = 3;
  }
  entity::entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, event, kHappyValue);
  if (event == kEventCashTooLittle) {
    QueueStandThenTransition(mind, kTransitionDisappoint);
    return 1;
  }
  for (; cheers != 0; --cheers) {
    QueueStandThenTransition(mind, kTransitionCheer);
  }
  return 1;
}
DETIP_NATIVE(sub_82550008, supportPinataActorInteractionHandleCashGiven);

}  // namespace detip::native::support
