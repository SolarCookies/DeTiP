// entity_body_pinata_animal_tricks, native: an animal's tricks: learning them in their window, the trick the player
// asks for, the alerts and player stats a trick fires, and the cheer of the animals nearby.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_tricks.h"

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr float kRequestTime = 5.0f;
constexpr uint32_t kHelperDedos = 383;          // supportPinataTag_Helper_dedos, who comments on the trick
constexpr uint32_t kAutoStatTrick = 32;         // pinatascriptAutoPlayerStat_e of any trick performed
constexpr uint32_t kPlayerStatFirstTrick = 9247;
constexpr uint32_t kPlayerStatAnyTrick = 9212;

// meFireAlert(actor, autoStat, gameEvent, anyTrick): the first time the player's auto stat fires for the actor's tag
// it counts, dedos comments on the game event and the player stat is set; anyTrick counts the trick stat too, setting
// its player stat the first time.
void meFireAlert(avatar::avatarInst_s* actor, uint32_t autoStat, uint32_t gameEvent, uint32_t anyTrick) {
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(autoStat, actor->_pinata.tag, player::playerInstGetCurrentPlayer()) == 0) {
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(autoStat, actor->_pinata.tag, 1);
    game::gameEventSendCharacterFromTable(kHelperDedos, gameEvent, actor, nullptr, nullptr, 1);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kPlayerStatFirstTrick);
  }
  if (anyTrick == 0) {
    return;
  }
  const uint32_t counted = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatTrick, actor->_pinata.tag, player::playerInstGetCurrentPlayer());
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatTrick, actor->_pinata.tag, 1);
  if (counted == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kPlayerStatAnyTrick);
  }
}
DETIP_NATIVE(sub_823826D8, meFireAlert);

// The cheer of the animals nearby: the classes it reaches, its radius and how long they are cheered.
constexpr uint32_t kSearchClassMask = 0x200000;
constexpr float kCheerRadius = 100.0f;  // 0x8215C72C
constexpr float kCheerTime = 4.0f;      // 0x8216118C

// The tricks finish cue, the auto player stats, game events and juice value the tricks give.
constexpr const char* kCueTricksFinish = "XACT_CUE_TRICKS_FINISH";
constexpr uint32_t kCueNameSize = 128;
constexpr uint32_t kAutoStatPrimaryTrick = 26;
constexpr uint32_t kAutoStatSecondaryTrick = 27;
constexpr uint32_t kGameEventPrimaryTrick = 16;
constexpr uint32_t kGameEventSecondaryTrick = 17;
constexpr uint32_t kJuiceTrickValue = 8;
constexpr uint32_t kFlagPrimary = 1;    // the net sync flag of the primary trick learnt, 0 for the secondary
constexpr uint32_t kFlagSecondary = 0;
constexpr float kNoTrickValue = 1.0f;         // 0x8215C734
constexpr float kPrimaryTrickValue = 1.5f;    // 0x820F5AA8
constexpr float kSecondaryTrickBonus = 0.5f;  // 0x820CC70C

// The session key of the ui system's user (liveUserGroupGetSessionKey, as a byte), -1 when the user is not set.
int32_t DefaultUserKey() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) == 0) {
    return -1;
  }
  return static_cast<int8_t>(live::liveUserGroupGetSessionKey(user, 0));
}

}  // namespace

// entityBodyPinataAnimalTricksRequestTrick(body, trick): 0 while a requested trick still waits; otherwise the trick is
// requested for 5 seconds and sent to the other boxes unless the running session holds it back, and 1 comes back.
uint32_t entityBodyPinataAnimalTricksRequestTrick(entityBodyPinataAnimalInst_s* body, int32_t trick) {
  entityBodyPinataAnimalTricks_s* tricks = &body->_tricks;
  if (tricks->trickRequestedTimer > 0.0f && tricks->requestedTrick != 0) {
    return 0;
  }
  tricks->requestedTrick = trick;
  tricks->timerDisabled = 1;
  tricks->trickRequestedTimer = kRequestTime;
  if (SessionLetsSend()) {
    entityStatePinataPerformTrickInstSendTrickId(Actor(body), static_cast<uint32_t>(trick));
  }
  return 1;
}
DETIP_NATIVE(sub_82382328, entityBodyPinataAnimalTricksRequestTrick);

// entityBodyPinataAnimalTricksSetLearningWindow(body, active): the learning window opened or closed; opening it on a
// box that is not a client makes the requested trick the current one.
void entityBodyPinataAnimalTricksSetLearningWindow(entityBodyPinataAnimalInst_s* body, uint32_t active) {
  entityBodyPinataAnimalTricks_s* tricks = &body->_tricks;
  const uint32_t client = live::liveSessionInstIsClient(0);
  tricks->learningWindowActive = active;
  if (client != 0 || active == 0) {
    return;
  }
  if (tricks->currentTrick != tricks->requestedTrick) {
    tricks->currentTrick = tricks->requestedTrick;
  }
}
DETIP_NATIVE(sub_82382670, entityBodyPinataAnimalTricksSetLearningWindow);

// entityBodyPinataAnimalTricks_Serialise(stream, tricks): the tricks (28 bytes): primaryTrickLearnt,
// secondaryTrickLearnt, trickRequestedTimer, timerDisabled, requestedTrick, currentTrick, learningWindowActive.
int32_t entityBodyPinataAnimalTricks_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalTricks_s* tricks) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalTricks_s>(stream);
  RWBool(stream, &tricks->primaryTrickLearnt, "primaryTrickLearnt");
  RWBool(stream, &tricks->secondaryTrickLearnt, "secondaryTrickLearnt");
  RWFloat(stream, &tricks->trickRequestedTimer, "trickRequestedTimer");
  RWBool(stream, &tricks->timerDisabled, "timerDisabled");
  RWIntLeaveSuccess(stream, &tricks->requestedTrick, "requestedTrick");
  RWIntLeaveSuccess(stream, &tricks->currentTrick, "currentTrick");
  RWBool(stream, &tricks->learningWindowActive, "learningWindowActive");
  return 1;
}
DETIP_NATIVE(sub_82382968, entityBodyPinataAnimalTricks_Serialise);

// entityBodyPinataAnimalTricks_meCheerNearbyAnimals(actor): every animal within 100 of the actor that reacts to being
// cheered (body flag 13) is cheered by it for 4 seconds, found with meFindClose into a list. The search's class is 0
// (not the any class), so it matches the class of tag class 0 (meMatchPinataClass), of type 1.
void entityBodyPinataAnimalTricks_meCheerNearbyAnimals(avatar::avatarInst_s* actor) {
  scene::scenePinataSearchFlags_s classes{kSearchClassMask, scene::kSearchLocationGarden, 0};
  const int32_t match[2] = {0, 1};  // the class to match, then the original's unused word
  app::appScene_s* scene = actor->scene;
  ds::dsList2_s found;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);  // 4 on the guest
  const int32_t tagClass = match[0];
  scene::scenePinataSearchMatchFunc matcher = nullptr;
  const void* matchData = nullptr;
  uint32_t sameKind = 0;
  if (tagClass != scene::kScenePinataClassAny) {
    matchData = match;
    matcher = scene::meMatchPinataClass;
    sameKind = scene::scenePinataClassType(tagClass) == 1 ? 1u : 0u;
  }
  scene::meFindClose(scene, actor, nullptr, sameKind, matcher, matchData, &classes, 0, kCheerRadius, nullptr, 1, nullptr, nullptr, &found);
  if (found.base != found.top) {
    for (const uint8_t* entry = found.base; entry < found.top; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
      avatar::avatarInst_s* animal = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
      if (Flags(BodyOfActor(animal))[kFlagResident] != 0) {
        support::supportPinataMsg_Send_SetCheered(animal, kCheerTime, actor);
      }
    }
  }
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_823827E0, entityBodyPinataAnimalTricks_meCheerNearbyAnimals);

// entityBodyPinataAnimalTricksLearnTrick(body, learner, trick): the animal learns its current trick (`trick` when it
// is one, -1 keeps the current): the tricks finish cue plays unless that trick was learnt already; the first time a
// trick is learnt by the box's own player (learner, a session key), the trick alert fires for it; the trick is marked
// learnt and, on the hosting box, sent to the others. The animal's trick juice value then counts its tricks: 1, 1.5
// with the primary trick, 0.5 more with the secondary.
void entityBodyPinataAnimalTricksLearnTrick(entityBodyPinataAnimalInst_s* body, uint32_t learner, int32_t trick) {
  char cue[kCueNameSize] = {};
  std::memcpy(cue, kCueTricksFinish, std::strlen(kCueTricksFinish) + 1);
  avatar::avatarInst_s* actor = Actor(body);
  entityBodyPinataAnimalTricks_s* tricks = &body->_tricks;
  if (trick > -1) {
    tricks->currentTrick = trick;
  }
  const int32_t current = tricks->currentTrick;
  const bool learnt = (current == kTrickPrimary && tricks->primaryTrickLearnt == 1) || (current == kTrickSecondary && tricks->secondaryTrickLearnt == 1);
  if (!learnt) {
    const uint32_t token = audio::audioCueIdGetToken(cue);
    scene::sceneSfxOneShotHash(actor->scene, &token, &actor->position, nullptr, 1.0f);
  }
  float value = kNoTrickValue;
  bool primaryValue = false;
  const int32_t now = tricks->currentTrick;
  const int32_t learnerKey = static_cast<int8_t>(learner);
  if (now == kTrickPrimary) {
    if (tricks->primaryTrickLearnt != 1 && learnerKey == DefaultUserKey()) {
      meFireAlert(actor, kAutoStatPrimaryTrick, kGameEventPrimaryTrick, tricks->secondaryTrickLearnt == 1 ? 1u : 0u);
    }
    tricks->primaryTrickLearnt = 1;
    if (live::liveSessionInstIsHosting(0) != 0) {
      pinataactor::pinataactorNetSyncSendFlagWithKey(actor, kFlagPrimary, learner);
    }
    primaryValue = true;
  } else if (now == kTrickSecondary) {
    if (tricks->secondaryTrickLearnt != 1 && learnerKey == DefaultUserKey()) {
      meFireAlert(actor, kAutoStatSecondaryTrick, kGameEventSecondaryTrick, tricks->primaryTrickLearnt == 1 ? 1u : 0u);
    }
    tricks->secondaryTrickLearnt = 1;
    if (live::liveSessionInstIsHosting(0) != 0) {
      pinataactor::pinataactorNetSyncSendFlagWithKey(actor, kFlagSecondary, learner);
    }
  }
  if (primaryValue || tricks->primaryTrickLearnt != 0) {
    value = kPrimaryTrickValue;
  }
  if (tricks->secondaryTrickLearnt != 0) {
    value += kSecondaryTrickBonus;
  }
  if (IsLocal(actor)) {
    pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(actor), kJuiceTrickValue, value);
  }
}
DETIP_NATIVE(sub_823823D0, entityBodyPinataAnimalTricksLearnTrick);

}  // namespace detip::native::entity
