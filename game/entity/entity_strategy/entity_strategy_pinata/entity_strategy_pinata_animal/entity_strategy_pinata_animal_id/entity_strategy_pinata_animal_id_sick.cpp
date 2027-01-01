// entity_strategy_pinata_animal_id_sick, native: the strategy while an animal is ill: it alerts the player and waits
// for the doctor (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_sick.cpp).

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/generator2/generator2.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodySick = 1048;        // body flag bytes
constexpr uint32_t kBodyIsGrounded = 1053;
constexpr uint32_t kBodyIsHelper = 1094;    // a helper's illness, cured by the helper's own rules
constexpr uint32_t kBodyRested = 1120;
constexpr uint32_t kBodyPoisoned = 1122;
constexpr uint32_t kBodyAwake = 1139;

// The food source flags of an illness: all three set marks the source as having made the animal ill.
constexpr uint32_t kFoodSickA = 0x00040000;
constexpr uint32_t kFoodSickUsed = 0x00100000;

constexpr uint32_t kPropertySick = 0x10;     // in the juice's properties
constexpr int32_t kStrategyHealing = 1087;
constexpr int32_t kStrategySick = 1211;
constexpr uint32_t kMsgAlertGone = 667;      // +4: the alert to take down
constexpr uint32_t kMsgIll = 601;            // to the doctor: +4 the animal
constexpr uint32_t kMsgWell = 600;           // to the doctor: +4 the animal
constexpr uint32_t kMsgRomance = 517;        // +4 35, +8 32000

constexpr uint32_t kStateOutside = 3;
constexpr uint32_t kStateBrokenHeart = 17;
constexpr uint32_t kStateDie = 35;
constexpr uint32_t kStateInGarden = 62;
constexpr uint32_t kStatePoisoned = 113;
constexpr uint32_t kStateWell = 120;
constexpr uint32_t kStateIll = 131;
constexpr uint32_t kStateHelperIll = 139;

constexpr uint32_t kMemoryIllness = 4;
constexpr uint32_t kBonusCure = 6;           // accessory bonuses (pinataactorAccessoryGetBonus)
constexpr uint32_t kBonusHealDiscount = 8;   // the share of the doctor's fee saved, in percent
constexpr uint32_t kStatSickTutorial = 4634;
constexpr uint32_t kStatIllAlerted = 9032;
constexpr uint32_t kStatIllnessSeen = 9281;  // and 9282 to 9290 by how it fell ill
constexpr uint32_t kStatRecovered = 9291;
constexpr int32_t kTagDoctor = 394;
constexpr uint32_t kEventDied = 383;
constexpr uint32_t kEventIll = 394;
constexpr uint32_t kCharacterDoctor = 15;
constexpr uint32_t kTextArgName = 36;
constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kRememberRecovered = 3;
constexpr uint32_t kRememberIll = 4;
constexpr uint32_t kRememberPoisoned = 17;

constexpr float kGardenMargin = 16.0f;        // 0x8200843C
constexpr float kOutsideWaitLeast = 3.0f;     // 0x8212B3DC
constexpr float kOutsideWaitMost = 5.0f;      // 0x820E6E90
constexpr float kWanderNear = 8.0f;           // 0x82152408
constexpr float kPestWaitFactor = 4.0f;       // 0x8216118C
constexpr float kPercent = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01

// A message about an avatar at +4 (600, 601, 667).
struct MsgWord_s {
  obj::objMsg_s header;
  uint32_t word;
};

// Message 517: the romance state (+4) and the tag it is about (+8).
struct MsgRomance_s {
  obj::objMsg_s header;
  uint32_t state;
  int32_t tag;
};

// Message 457: the health set (+4).
struct MsgHealth_s {
  obj::objMsg_s header;
  float health;
};

// Message 467: the avatar named at +8.
struct MsgNamed_s {
  obj::objMsg_s header;
  uint32_t unknown_04;
  Ptr<avatar::avatarInst_s> avatar;
};

bool SickMarks(uint32_t flags) {
  return (flags & kFoodSickA) != 0 && (flags & scene::kFoodSourceValid) != 0 && (flags & scene::kFoodSourceEnabled) != 0;
}

// The animal's first memory of falling ill, or null.
actor::actorMindPinataMemory_s* IllnessMemory(actor::actorMindInst_s* mind) {
  return support::supportPinataMemoryGetFirstMemory(mind, kMemoryIllness);
}

bool IllnessIs(actor::actorMindInst_s* mind, int32_t kind) {
  const actor::actorMindPinataMemory_s* memory = IllnessMemory(mind);
  return memory != nullptr && memory->extra == kind;
}

// The doctor's scene control (the garden's +19408), or null.
scene::sceneControl_s* Doctor(avatar::avatarInst_s* actor) {
  return garden::gardenMainGetDoctorController(app::appSceneGetGarden(actor->scene));
}

// A message to the doctor's scene control, through its class.
void TellDoctor(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  scene::sceneControl_s* control = Doctor(actor);
  if (control != nullptr) {
    obj::objInstSendMsg(&control->objInstance, msg);
  }
}

// meIsSafelyInGarden(actor): whether the actor stands inside the garden's square (its half size less 16) in x and z.
int32_t meIsSafelyInGarden(avatar::avatarInst_s* actor) {
  const int32_t size = garden::gardenMainGetHalfSize(pinataactor::PinataActorOf(actor)->juice.garden);
  const float half = static_cast<float>(size) - kGardenMargin;
  const ml::mlVec pos = AvatarPos(actor);
  if (pos.x < -half || !(pos.x < half)) {
    return 0;
  }
  if (pos.z < -half) {
    return 0;
  }
  return pos.z < half ? 1 : 0;
}
DETIP_NATIVE(sub_82496AB0, meIsSafelyInGarden);

// meSendIllAlert(actor, strategy): the doctor's "is ill" alert (event 394 of character 15) with the animal's name (the
// one the player gave it, else its kind's), unless the player had it already (stat 9032); its handle kept by the
// strategy, and the event sent over the net.
void meSendIllAlert(avatar::avatarInst_s* actor, entityStrategyPinataAnimalInst_s* strategy) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(juice);
  if (name == nullptr) {
    name = pinataobj::pinataobjGetLocName(actor->_pinata.tag);
  }
  ui::uiLocTextArgListAddTextArg(args, name, kTextArgName);
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatIllAlerted, SeedPlayer()) == 0) {
    strategy->_sick.unknown_00 = static_cast<int32_t>(gameEventSendCharacterFromTableEx(kEventIll, kCharacterDoctor, kNone, actor, 0, 0, 0, 0, args, 0, 0, 0, 1, kNone, 0, kNone));
    game_event::gameEventNetSyncSendCharacterEvent(kNone, kEventIll, kCharacterDoctor, 0, actor, 0);
  }
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_824968E8, meSendIllAlert);

// The animal healed: its health back to full and the illness over.
void Heal(avatar::avatarInst_s* actor) {
  support::supportPinataMsg_Send_SetHealth(actor, 1.0f, 0, 0);
  entityStrategyPinataAnimalIdSick_meStopBeingSick(actor);
}

// The inlined rest test of the actor: an animal or kind 2 avatar's body flag +1120, else 1.
uint32_t BodyRested(avatar::avatarInst_s* actor) {
  const uint32_t kind = actor->_pinata.tagClass;
  if ((kind == 0 || kind == 2) && ActorBody(actor) != nullptr) {
    return BodyFlag(ActorBody(actor), kBodyRested);
  }
  return 1;
}

// The illness timer counted down by the tick's step (left alone while its bits are all clear). Whether it ran out.
bool IllnessRanOut(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(strategy->idTimer) != 0) {
    const float left = strategy->idTimer - actor->_timer.secs;
    strategy->idTimer = std::max(left, 0.0f);
  }
  return !(strategy->idTimer > 0.0f);
}

// The illness timer ran out for a sick animal: it dies, unless it rests, when it is cured once out of the garden's
// care.
void IllnessRunsOut(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t rested) {
  if (rested == 0) {
    if (IllnessRanOut(strategy, actor)) {
      entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateDie);
    }
    return;
  }
  if (BodyFlag(ActorBody(actor), kBodyAwake) != 0 || !IllnessRanOut(strategy, actor)) {
    return;
  }
  BodyFlag(body, kBodySick) = 0;
  Heal(actor);
}

// The doctor's fee for the cure, less the accessory's discount, paid when the player can afford it (the animal marked
// for healing).
void BuyCure(avatar::avatarInst_s* actor, int32_t discount) {
  const uint32_t cost = ui::uiGameShopCalloutGetCost(actor);
  const float price = static_cast<float>(cost);
  const float share = 1.0f - static_cast<float>(static_cast<uint32_t>(discount)) * kPercent;
  const uint32_t amount = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(price * share));
  player::playerInst_s* player = SeedPlayer();
  if (player::playerCreditsGetCanAfford(player, amount) == 0) {
    return;
  }
  support::supportPinataMsg_Send_ActorMarkedForHeal(actor);
  player::playerCreditsDebit(player, amount);
}

// The player stat of how the animal fell ill (its first memory's kind), 9282 to 9290; kinds 2 and 11 are also
// remembered as poisonings.
void RecordIllnessKind(avatar::avatarInst_s* actor, int32_t kind) {
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatIllnessSeen);
  uint32_t stat = 0;
  switch (kind) {
    case 0: case 7: case 8: case 10: stat = 9282; break;
    case 1: stat = 9283; break;
    case 2:
      requirements::requirementsMemoryRememberEvent(kRememberPoisoned, actor, actor, 1);
      stat = 9284;
      break;
    case 3: stat = 9285; break;
    case 4: stat = 9286; break;
    case 5: case 9: stat = 9287; break;
    case 6: stat = 9288; break;
    case 12: stat = 9289; break;
    case 11:
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9290);
      requirements::requirementsMemoryRememberEvent(kRememberPoisoned, actor, actor, 1);
      return;
    default:
      return;
  }
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
}

// Sub state 62: the animal falls ill in the garden. The food it ate is marked used, it gains experience, plays its sick
// transition and tells Dastardos; by how it fell ill it goes on to wait for the doctor (131), mourn a broken heart (17),
// suffer a poisoning (113) or, as a helper, wait as one (139; a helper not marked as one is healed at once). The doctor
// hears of it, the ill alert goes out, the player stats are kept, an accessory may buy the cure, and the illness runs
// for a random time between the parameters' bounds (four times as long for a pest).
void FallIll(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body) {
  const actor::actorMindPinataMemory_s* firstMemory = IllnessMemory(mind);
  const auto* params = reinterpret_cast<const SickParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategySick));
  scene::scenePinataFoodSource_s* food = strategy->_selfFoodSource;
  // Retail quirk: no test for a missing food source (the original reads guest address 16); natively one is needed.
  if (food != nullptr && SickMarks(food->flags)) {
    food->flags |= kFoodSickUsed;
  }
  support::supportPinataMemoryAddExperience(actor, 1, 0, 0);
  const actor::actorMindPinataMemory_s* memory = IllnessMemory(ActorMind(actor));
  const int32_t kind = memory != nullptr ? memory->extra : 0;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  AddTransitionGoal(mind, kTransitionSick);
  support::supportPinataMsg_Send_SickStateNotifyDastardos(actor, 1, kind == 2 ? 1u : 0u);
  actor::actorMindInst_s* actorMind = ActorMind(actor);
  uint32_t next;
  if (IllnessIs(actorMind, 5) || IllnessIs(actorMind, 6)) {
    if (BodyFlag(body, kBodyIsHelper) == 0) {
      Heal(actor);
      return;
    }
    next = kStateHelperIll;
  } else if (IllnessIs(actorMind, 2)) {
    next = kStatePoisoned;
  } else if (IllnessIs(actorMind, 9)) {
    next = kStateBrokenHeart;
  } else {
    next = kStateIll;
  }
  entityStrategyPinataAnimalIdSick_meSetSubState(strategy, next);
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatSickTutorial, SeedPlayer()) == 0) {
    MsgAvatar_s ill;
    obj::objMsgInit(&ill.header, kMsgIll);
    ill.avatar = actor;
    TellDoctor(actor, &ill.header);
  }
  if (BodyFlag(body, kBodyIsGrounded) != 0 && support::supportPinataTagIsUsable(kTagDoctor) != 0) {
    meSendIllAlert(actor, strategy);
  }
  requirements::requirementsMemoryRememberEvent(kRememberIll, actor, actor, 1);
  if (firstMemory != nullptr) {
    RecordIllnessKind(actor, firstMemory->extra);
  }
  const int32_t discount = pinataactor::pinataactorAccessoryGetBonus(actor, kBonusHealDiscount);
  if (discount != 0) {
    BuyCure(actor, discount);
  }
  const float roll = actor::RandomUnit();
  const float least = params->illnessTimeMin;
  const float most = params->illnessTimeMax;
  strategy->idTimer = least + (most - least) * roll;
  if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
    strategy->idTimer *= kPestWaitFactor;
  }
}

// Sub state 120: well again. Dastardos and the doctor hear of it; a broken heart heals into romance (message 517 to the
// animal itself); it stands and the recovery is remembered.
void GetWell(avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body) {
  support::supportPinataMsg_Send_SickStateNotifyDastardos(actor, 0, 0);
  MsgAvatar_s msg;
  obj::objMsgInit(&msg.header, kMsgWell);
  msg.avatar = actor;
  TellDoctor(actor, &msg.header);
  BodyFlag(body, kBodyPoisoned) = 0;
  if (IllnessIs(ActorMind(actor), 12)) {
    MsgRomance_s romance;
    obj::objMsgInit(&romance.header, kMsgRomance);
    romance.state = 35;
    romance.tag = 32000;
    obj::objInstSendMsg(&actor->objectInstance, &romance.header);
  }
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  requirements::requirementsMemoryRememberEvent(kRememberRecovered, actor, actor, 1);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatRecovered);
}

// Sub state 3: the animal heads into the garden, to the closest safe point (hurrying unless it is out of the garden's
// care) or else to a random point as far as its stats let it wander.
void HeadIntoGarden(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  ++strategy->_sick.approachRetries;
  const uint32_t hurry = BodyFlag(ActorBody(actor), kBodyAwake) == 0 ? 1u : 0u;
  ml::mlVec point;
  if (entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX(strategy, &point) != 0) {
    entityStrategyPinataAnimalGardenMoveToPointInGarden(strategy, &point, hurry, 1, 0);
    return;
  }
  const stats::statsManagerUnit_s* unit = pinataactor::PinataActorOf(actor)->juice.statsUnit;
  auto* stats = stats::StatsAs<stats::statsActorCommon_s>(unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr);
  entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, kWanderNear, *statsActorCommonGetWanderRange(stats), hurry, 0);
}

}  // namespace

// entityStrategyPinataAnimalIdSickInit(strategy): the illness counters reset, then the state for where the animal is.
void entityStrategyPinataAnimalIdSickInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_sick.approachRetries = 0;
  strategy->_sick.lastStage = -1;
  const int32_t safe = meIsSafelyInGarden(Actor(strategy));
  entityStrategyPinataAnimalIdSick_meSetSubState(strategy, safe != 0 ? kStateInGarden : kStateOutside);
}
DETIP_NATIVE(sub_82495320, entityStrategyPinataAnimalIdSickInit);

// entityStrategyPinataAnimalIdSickRelease(strategy): the body no longer sick, the food source's used mark cleared when
// all three of its sick marks are set, and the alert taken down.
void entityStrategyPinataAnimalIdSickRelease(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlag(Body(strategy), kBodySick) = 0;
  scene::scenePinataFoodSource_s* food = strategy->_selfFoodSource;
  if (food != nullptr && SickMarks(food->flags)) {
    food->flags &= ~kFoodSickUsed;
  }
  const uint32_t alert = static_cast<uint32_t>(strategy->_sick.unknown_00);
  if (alert != 0) {
    MsgWord_s msg;
    obj::objMsgInit(&msg.header, kMsgAlertGone);
    msg.word = alert;
    ui::uiSystemMessageHandler(&msg);
    strategy->_sick.unknown_00 = 0;
  }
}
DETIP_NATIVE(sub_82495370, entityStrategyPinataAnimalIdSickRelease);

// entityStrategyPinataAnimalIdSick_meStopBeingSick(actor) (name proposed, 82496A10 has none in IDA): the sick property
// cleared (the hosting box tells the others) and the actor taken off the doctor's heal list, unless the doctor is
// healing and still busy with it.
void entityStrategyPinataAnimalIdSick_meStopBeingSick(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
  const uint32_t properties = juice->props;
  const uint32_t cleared = properties & ~kPropertySick;
  if (cleared != properties) {
    juice->props = cleared;
    if (live::liveSessionInstIsHosting(0) != 0) {
      pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, cleared);
    }
  }
  scene::sceneControl_s* control = Doctor(actor);
  if (control != nullptr) {
    avatar::avatarInst_s* doctor = scenecontrol::entitySceneControlPinataDoctorGetActor(control);
    if (doctor != nullptr && ActorStrategy(doctor)->_strategy.strategyId == static_cast<uint32_t>(kStrategyHealing)) {
      if (support::supportPinataMsg_Send_QueryCanCancelCallout(doctor, actor) == 0) {
        return;
      }
    }
  }
  scenecontrol::entitySceneControlDoctorRemoveFromHealList(actor);
}
DETIP_NATIVE(sub_82496A10, entityStrategyPinataAnimalIdSick_meStopBeingSick);

// entityStrategyPinataAnimalIdSickMessage(strategy, msg): 574 is answered (+4 set); the animal itself named by 467
// while not fighting dies (sub state 35); its health back to at least 1 (457, +4) ends the sickness (120).
void entityStrategyPinataAnimalIdSickMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  switch (msg->id) {
    case 574:
      reinterpret_cast<MsgWord_s*>(msg)->word = 1;
      return;
    case 467: {
      avatar::avatarInst_s* avatar = Body(strategy)->actor;
      avatar::avatarInst_s* named = reinterpret_cast<MsgNamed_s*>(msg)->avatar;
      if (named != nullptr && named == avatar && scenecontrol::entitySceneControlPinataFight2IsActorFighting(avatar) == 0) {
        entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateDie);
      }
      return;
    }
    case 457:
      if (!(reinterpret_cast<MsgHealth_s*>(msg)->health < 1.0f)) {
        entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateWell);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82495EE0, entityStrategyPinataAnimalIdSickMessage);

// entityStrategyPinataAnimalIdSick_meSetSubState(strategy, subState): 3 heads into the garden, 35 dies (exploding,
// the species marked as died, the death event), 62 falls ill, 113 is poisoned, 120 is well again.
void entityStrategyPinataAnimalIdSick_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateOutside:
      HeadIntoGarden(strategy, actor);
      return;
    case kStateDie:
      support::supportPinataMsg_Send_SickStateNotifyDastardos(actor, 0, 0);
      support::supportPinataActorExplodeAndReconstruct(actor);
      generator2::generator2GeneratorSetSpeciesHasDied(app::appSceneGetGenerator(actor->scene), actor->_pinata.tag);
      game::gameEventSendCharacterFromTable(kEventDied, 1, actor, nullptr, nullptr, 1);
      return;
    case kStateInGarden:
      FallIll(strategy, actor, mind, body);
      return;
    case kStatePoisoned:
      BodyFlag(body, kBodyPoisoned) = 1;
      return;
    case kStateWell:
      GetWell(actor, mind, body);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82495F88, entityStrategyPinataAnimalIdSick_meSetSubState);

// entityStrategyPinataAnimalIdSickTick(strategy): an animal out of the garden's care in its first two trips that is ill
// is sent back into the garden (3); a tutorial that prevents sickness heals it at once. 3 waits outside (3 to 5
// seconds at a time) until safely in the garden (62), or after two trips is healed (or falls ill there when out of the
// garden's care). 131 and 17/113 run the illness out: an accessory cure or the timer heals it, else it dies; 139 waits
// for a helper's cure; 120 picks something to do once its goals ran out.
void entityStrategyPinataAnimalIdSickTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  avatar::avatarInst_s* actor = body->actor;
  actor::actorBodyInst_s* actorBody = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  if (BodyFlag(actorBody, kBodyAwake) == 0 && strategy->_sick.approachRetries < 2) {
    switch (subState) {
      case kStateBrokenHeart:
      case kStatePoisoned:
      case kStateIll:
      case kStateHelperIll:
        entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateOutside);
        break;
      default:
        break;
    }
  }
  if (support::supportPinataScriptTutorialPreventsSickness(actor->_pinata.tag, actor->scene) != 0) {
    switch (static_cast<uint32_t>(strategy->subState)) {
      case kStateOutside:
      case kStateBrokenHeart:
      case kStatePoisoned:
      case kStateIll:
      case kStateHelperIll:
        BodyFlag(body, kBodySick) = 0;
        BodyFlag(body, kBodyIsHelper) = 0;
        Heal(actor);
        return;
      default:
        break;
    }
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateOutside: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (meIsSafelyInGarden(actor) != 0) {
        entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateInGarden);
        return;
      }
      if (strategy->_sick.approachRetries >= 2) {
        if (BodyFlag(ActorBody(actor), kBodyAwake) != 0) {
          entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateInGarden);
        } else {
          Heal(actor);
        }
        return;
      }
      actor::actorMindGoalListClear(mind);
      AddWaitGoal(mind, kOutsideWaitLeast, kOutsideWaitMost);
      entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateOutside);
      return;
    }
    case kStateBrokenHeart:
    case kStatePoisoned: {
      const uint32_t rested = BodyRested(actor);
      if (BodyFlag(body, kBodySick) == 0) {
        if (pinataactor::pinataactorAccessoryGetBonus(actor, kBonusCure) == 0) {
          entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateDie);
        } else {
          Heal(actor);
        }
        return;
      }
      IllnessRunsOut(strategy, actor, body, rested);
      return;
    }
    case kStateWell:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    case kStateIll: {
      if (BodyFlag(body, kBodySick) == 0) {
        return;
      }
      const uint32_t rested = BodyRested(actor);
      if (pinataactor::pinataactorAccessoryGetBonus(actor, kBonusCure) != 0) {
        if (!IllnessRanOut(strategy, actor)) {
          return;
        }
        BodyFlag(body, kBodySick) = 0;
        Heal(actor);
        return;
      }
      IllnessRunsOut(strategy, actor, body, rested);
      return;
    }
    case kStateHelperIll:
      if (BodyFlag(body, kBodyIsHelper) == 0) {
        Heal(actor);
        return;
      }
      if (BodyFlag(body, kBodySick) == 0) {
        entityStrategyPinataAnimalIdSick_meSetSubState(strategy, kStateDie);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82495400, entityStrategyPinataAnimalIdSickTick);

}  // namespace detip::native::entity
