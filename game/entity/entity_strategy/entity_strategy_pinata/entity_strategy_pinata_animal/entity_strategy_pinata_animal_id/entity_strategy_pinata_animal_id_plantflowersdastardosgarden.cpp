// entity_strategy_pinata_animal_id_plantflowersdastardosgarden, native: the strategy that has Seedos (tag 383) plant
// flowers in Dastardos' garden.

#include <bit>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/db/db.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kTagSeedos = 383;

constexpr int32_t kStateMove = 3;
constexpr int32_t kStateStart = 43;
constexpr int32_t kStatePlant = 66;
constexpr int32_t kStatePlanted = 95;

constexpr uint32_t kTutorialKey = 9999;
constexpr uint16_t kLocatorSeed = 20;  // the locator id seeds drop from
constexpr int32_t kTagSeed = 441;
constexpr uint32_t kMsgPlanted = 610;  // +4 the avatar made, +16 1

constexpr float kSpotBack = -10.0f;                                // 0x82BF7BFC
constexpr float kSpotUp = 35.0f;                                   // 0x82161834
constexpr float kDropSeconds = std::bit_cast<float>(0x3E99999Au);  // 0x8210AA10: 0.3

// The seed's set up as the original does it: a seed's mode (+0xED0, 2), its first action (+0xED4, 7) and its velocity
// (+0xCC8) are written through the actor (r31) instead of the new seed (r29), so they land on Seedos himself: the two
// words in his talk data's speech asset name (bytes 104 to 111, past where a name ends), the zeroed velocity over his
// juice's pickup (the carrier's id and the old deflect mask, both unused while nobody carries him). The seed keeps the
// mode and action its create gave it.
void MisplacedSeedSetUp(avatar::avatarInst_s* actor) {
  constexpr uint8_t kMisplacedWords[8] = {0, 0, 0, 2, 0, 0, 0, 7};  // big endian, as the guest stored them
  constexpr size_t kMisplacedAt = 0xED0 - 0xE64 - offsetof(support::supportPinataTalkToPlayerData_s, speechAsset);
  static_assert(kMisplacedAt + sizeof(kMisplacedWords) <= support::kTalkSpeechAssetSize);
  std::memcpy(pinataactor::PinataActorOf(actor)->talkToPlayerData.speechAsset + kMisplacedAt, kMisplacedWords, sizeof(kMisplacedWords));
  pinatajuice::pinatajuicePickup_s& pickup = pinataactor::PinataActorOf(actor)->juice.pickup;
  pickup.pickedUpBy.id = {};
  pickup.pickedUpBy.unknown_0A[0] = 0;
  pickup.pickedUpBy.unknown_0A[1] = 0;
  pickup.oldDeflectMask = 0;
}

// meDropSeed(actor, key): the drop timer (the strategy's idTimer) runs down by the tick; when it runs out it starts
// again at 0.3 seconds and a seed (tag 441) is made at the first locator of id 20 of his model (the origin without
// one), and the garden's controllers are told it was planted (message 610).
void meDropSeed(avatar::avatarInst_s* actor, uint32_t key) {
  entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
  if (!WordSet(strategy->idTimer)) {
    return;
  }
  const float timer = CountDown(&strategy->idTimer, actor);
  if (!(timer == 0.0f)) {
    return;
  }
  strategy->idTimer = kDropSeconds;
  Ptr<const db::dbLocatorUnit_s> found = nullptr;
  const db::dbLocatorUnit_s* locator = nullptr;
  const db::dbLocator_s* locators = actor->_model.locators;
  if (locators != nullptr && db::dbLocatorGetNextUnitWithId(locators, &found, kLocatorSeed) != 0) {
    locator = found;
  }
  model::modelInst_s* model = actor->_model.draw;
  anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec pos;
  db::dbLocatorGetPosition(locator, &actor->_mtx.basis, pose, &pos);
  const ml::mlRot_s zeroRot{};
  avatar::avatarInst_s* seed = spawn::spawn_supportPinataCreateGeneral(actor->scene, &pos, &zeroRot, 1.0f, kTagSeed, 0.0f, 0u);
  MisplacedSeedSetUp(actor);
  app::appScene_s* scene = garden::gardenMainGetScene(garden::gardenMainGetGarden());
  struct MsgPlanted_s {
    obj::objMsg_s header;
    Ptr<avatar::avatarInst_s> seed;
    uint32_t unknown_08;
    uint32_t unknown_0C;
    uint32_t planted;
  } planted;
  obj::objMsgInit(&planted.header, kMsgPlanted);
  planted.seed = seed;
  planted.unknown_08 = 0;
  planted.unknown_0C = 0;
  planted.planted = 1;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetControlList(scene)->nextPtr; node != nullptr;) {
    auto* controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    obj::objInstSendMsg(&controller->objInstance, &planted.header);
  }
  ui::uiSystemMessageHandler(&planted.header);
}
DETIP_NATIVE(sub_82481B48, meDropSeed);

}  // namespace

// entityStrategyPinataAnimalIdPlantFlowersDastardosGardenCanDo(strategy): 1 for Seedos while the flowers are not
// planted yet (the shared lawn border flag), else 0.
float entityStrategyPinataAnimalIdPlantFlowersDastardosGardenCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (Actor(strategy)->_pinata.tag == kTagSeedos && strategy->sharedPersistentData.lawnBorderAlreadySeeded == 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824816B8, entityStrategyPinataAnimalIdPlantFlowersDastardosGardenCanDo);

// entityStrategyPinataAnimalIdPlantFlowersDastardosGardenInit(strategy): sub state 3 recorded, then the start state.
void entityStrategyPinataAnimalIdPlantFlowersDastardosGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kStateMove;
  entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_824816F0, entityStrategyPinataAnimalIdPlantFlowersDastardosGardenInit);

// entityStrategyPinataAnimalIdPlantFlowersDastardosGardenTick(strategy): the walk (3) ends in the planting (66), where
// a seed drops whenever the drop timer runs out; once that walk is done he is done planting (95, then 43), after which
// he picks something else. The tutorial's player (just for fun) gets the key 9999 for the drop, any other player its
// +20.
void entityStrategyPinataAnimalIdPlantFlowersDastardosGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t justForFun = player::playerWorkspaceGetJustForFun();
  player::playerInst_s* tutorialPlayer = player::playerWorkspaceGetTutorialPlayer();
  player::playerInst_s* user = player::playerWorkspaceGetLocalPlayer();
  if ((player::playerWorkspaceGetTutorial() != 0 || justForFun != 0) && tutorialPlayer != nullptr) {
    user = tutorialPlayer;
  }
  const auto walkDone = [&] { return entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0 && GoalListEmpty(mind); };
  switch (strategy->subState) {
    case kStateMove:
      if (walkDone()) {
        entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState(strategy, kStatePlant);
      }
      return;
    case kStateStart:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kStatePlant: {
      // The original passes the player's level (+20) here, not its session key.
      const uint32_t key = justForFun != 0 && tutorialPlayer == user ? kTutorialKey : player::playerInstGetLevel(user);
      meDropSeed(actor, key);
      if (walkDone()) {
        strategy->subState = kStatePlanted;
        entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState(strategy, kStateStart);
      }
      return;
    }
    case kStatePlanted:
      if (walkDone()) {
        strategy->subState = kStateStart;
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82481700, entityStrategyPinataAnimalIdPlantFlowersDastardosGardenTick);

// entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState(strategy, state): the walk (3) and the end of
// the planting (95) go straight to 43; the planting (66) turns to and walks to a spot of his garden, ten units back and
// 35 up turned by a yaw, the drop timer set to 0.3 seconds.
void entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(state);
  if (static_cast<int32_t>(state) == kStateMove || static_cast<int32_t>(state) == kStatePlanted) {
    entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState(strategy, kStateStart);
    return;
  }
  if (static_cast<int32_t>(state) != kStatePlant) {
    return;
  }
  // Retail quirk: the yaw is read from the spot's frame slot before the spot is written there, whatever an earlier
  // call left in it. Natively nothing is there to read; the yaw is 0.
  const float yaw = 0.0f;
  ml::mlVec spot = {kSpotBack, 0.0f, kSpotUp};
  ml::mlVecRotateYaw(&spot, &spot, yaw);
  // Retail quirk: the turned spot is added to itself, so the spot is twice as far.
  spot += spot;
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &spot, 0);
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy)->urgency = 1.0f;
  meMoveToPosition(&move, &spot);
  strategy->idTimer = kDropSeconds;
}
DETIP_NATIVE(sub_824819E0, entityStrategyPinataAnimalIdPlantFlowersDastardosGarden_meSetSubState);

}  // namespace detip::native::entity
