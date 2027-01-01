// entity_strategy_pinata_animal_id_evolve, native: the Evolve strategy: an animal evolves into another kind (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_evolve.cpp).

#include <bit>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id03.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/modding/variants/variant_change.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements_types.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id03;

namespace {

constexpr uint32_t kStrategyIdEvolve = 1093;
constexpr int32_t kTagBluebottle = 11;
constexpr int32_t kTagBluebottleTarget = 730;
constexpr int32_t kTagFrog = 44;
constexpr int32_t kTagDinosaur = 29;
constexpr uint32_t kDinosaurEvolvedColour = 4;  // the colour an evolved dinosaur takes

// Whether a bluebottle's lantern (a prop of tag 730) is lit: its locator emitters run.
bool LanternLit(avatar::avatarInst_s* lantern) {
  return PropOf(lantern)->particlesOn != 0;
}

// The evolve glow the pinata body links to while the evolve runs (an effectPinataEvolve), null for none.
fx::effectPinataEvolve* EvolveGlow(pinataactor::pinataactorBodyInst_s* body) {
  return reinterpret_cast<fx::effectPinataEvolve*>(static_cast<pinataactor::pinataactorBodyLink_s*>(body->link));
}

// The sub states this strategy sets.
constexpr uint32_t kSubStateApproachTarget = 12;
constexpr uint32_t kSubStateLand = 13;
constexpr uint32_t kSubStateBurn = 14;
constexpr uint32_t kSubStateBurnAnim = 15;
constexpr uint32_t kSubStateReleaseBundle = 48;
constexpr uint32_t kSubStateEvolved = 56;
constexpr uint32_t kSubStateFrog = 61;
constexpr uint32_t kSubStatePreEvolve = 135;
constexpr uint32_t kSubStateEvolve = 151;
constexpr uint32_t kSubStateWaitForAlert = 157;

// The evolve types: 1 and 15 a bluebottle's evolve, 2 to 4 the variants (entityBodyPinataAnimalSetVariantColour with
// one of the stats' three colours), 5 to 13 the garden species. Native only: a mod's custom variant has a type after them
// (kEvolveTypeCustomVariant), which changes as the game's variants do.
constexpr int32_t kTypeVariant1 = 2;
constexpr int32_t kTypeVariant3 = 4;

bool IsVariant(int32_t type) {
  return (type >= kTypeVariant1 && type <= kTypeVariant3) || type == modding::variants::kEvolveTypeCustomVariant;
}

bool IsBluebottleEvolve(int32_t type) {
  return type == 1 || type == 15;
}

// The target's model locator a bluebottle walks to, and the burn callout.
constexpr uint32_t kLocatorEvolveTarget = 284;
constexpr int32_t kCalloutBurn = 151;

constexpr uint32_t kAlertUnanswered = 0xEEEEEEEE;

// The mask handled outside the walk and the land (0x820E6ED4).
constexpr interruptMask_s kInterruptsEvolving = {{0x10000048u, 0x20000000u}};

constexpr float kFailedHealth = 0.25f;                                      // 0x8212F904
constexpr float kNewJuiceMultiplier = std::bit_cast<float>(0x3F866666u);   // 0x82161D80: 1.05
constexpr float kEvolveChanceScale = 0.01f;                                // 0x820E62A4: the stats' chance is a percentage
constexpr float kBurnScale = 6.0f;                                         // 0x821319B0
constexpr float kLandTimeOut = 60.0f;                                      // 0x821611C0
constexpr float kEvolveSeconds = 8.0f;                                     // 0x82152408

constexpr uint32_t kHealthEventFailed = 2;
constexpr uint32_t kFrogRequirement = 10;  // the requirement whose memories a failed frog forgets
constexpr uint32_t kJuiceValueEvolved = 7;
constexpr uint32_t kNewResidentEvolved = 4;

constexpr uint32_t kMsgTargetRemoved = 160;  // +4 the avatar going away
constexpr uint32_t kMsgEvolved = 159;        // +4 the old actor, +8 the new one
constexpr uint32_t kMsgPlayAnim = 561;       // +4 the anim name (32 bytes), +44 its speed, +48 the answer

constexpr const char* kAnimPreEvolveBurp = "preevolveburp";  // 0x82134298
constexpr const char* kAnimPreEvolve = "preevolve";          // 0x821342A8
constexpr const char* kAnimFlirt = "flirt1";                 // 0x8212CB04

constexpr uint32_t kStatEvolves = 10;
constexpr uint32_t kStatFirstEvolve = 9253;
constexpr uint32_t kStatEvolved = 9252;
constexpr uint32_t kStatFirstVariant = 9251;
constexpr uint32_t kStatVariant = 9250;

const evolveParams_s* EvolveParams(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const evolveParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdEvolve));
}

// The game event of a bluebottle's evolve (type 3), as the Evolve fills it.
struct evolveGameEvent_s {
  uint32_t words[9];                // +0x00 the type (3) and its words
  Ptr<avatar::avatarInst_s> actor;  // +0x24
  uint32_t unknown_28;              // +0x28
  int32_t tag;                      // +0x2C the evolve tag
};

// Message 561: the body is asked to play an anim at a speed; it answers once it does.
struct evolvePlayAnimMsg_s {
  obj::objMsg_s header;
  char anim[32];          // +0x04
  uint8_t unknown_24[8];  // +0x24
  float speed;            // +0x2C
  uint32_t answer;        // +0x30
};

// Message 159: an animal evolved into another.
struct evolveEvolvedMsg_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> oldActor;
  Ptr<avatar::avatarInst_s> newActor;
};

// The body's trail (the bluebottle's burn trail rides in it) as the avatar a callout is given it as.
avatar::avatarInst_s* TrailAsAvatar(actor::actorBodyInst_s* body) {
  return reinterpret_cast<avatar::avatarInst_s*>(&pinataactor::PinataBodyOf(body)->trailFx);
}

// The landing goal (43): anywhere in region 3 within 60 seconds, landing on reluctant surfaces, then a quick stand.
void AddLandGoals(actor::actorMindInst_s* mind) {
  auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
  land->extra.timeOutTimer = kLandTimeOut;
  land->extra.runOnlyIfLastGoalFailed = 0;
  land->extra.canLandOnReluctantSurface = 1;
  land->extra._common.flyRegion = 3;
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalIdEvolve_meSetSubState(strategy, subState);
}

// The stats' chance (a percentage) drawn from the calling thread's random seed.
bool EvolveChance(stats::statsActorAnimal_s* stats) {
  return ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), *stats::statsActorAnimalGetEvolveChance(stats) * kEvolveChanceScale) != 0;
}

// A failed evolve: the animal's health a quarter, then it picks something else (a frog forgets its calls first).
void EvolveFailed(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, bool frog) {
  support::supportPinataMsg_Send_SetHealth(actor, kFailedHealth, kHealthEventFailed, 0);
  if (frog) {
    requirements::requirementsMetResetMemory(actor, kFrogRequirement);
  }
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}

// The burn emitter released (when there is one) and the burning ended on the net.
void ReleaseBurnEmitter(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  const uint32_t emitter = strategy->_evolve.burnEmitter;
  if (emitter != 0) {
    avatar::avatarEmitterReleaseFromRef(actor, emitter);
    pinataactor::pinataactorNetSyncSendBurning(actor, 0);
  }
}

// meGetEvolveTag(strategy): the tag the animal evolves into: for a bluebottle evolve (type 1 or 15) its stats' +1720,
// for a garden species (types 5 to 13) the garden's species table; 0 otherwise. Retail quirk: without stats the tag is
// read from address 1720.
int32_t meGetEvolveTag(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t type = strategy->_evolve.evolveType;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (IsBluebottleEvolve(type)) {
    return *stats::statsActorAnimalGetEvolveTag(Stats(actor));
  }
  if (type < 5 || !(type < 14)) {
    return 0;
  }
  return garden::gardenMainGetSpeciesTag(garden::gardenMainGetGarden(), type);
}
DETIP_NATIVE(sub_824547B0, meGetEvolveTag);

// meStartLoadingBundle(strategy): the bundle of the kind the animal evolves into starts loading.
void meStartLoadingBundle(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t tag = meGetEvolveTag(strategy);
  if (tag == 0) {
    return;
  }
  char name[64];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &strategy->_evolve.bundle.unit, 0, 1);
}
DETIP_NATIVE(sub_82454EA0, meStartLoadingBundle);

// meRecordVariant(strategy) (name proposed, 82454F00 has none in IDA): for a variant evolve (type 2 to 4) the
// player's auto stat of the variant (7, 8 or 9) for the species: stat 9251 set the first time, the count raised (here
// and over the net), and stat 9250 set.
void meRecordVariant(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t type = strategy->_evolve.evolveType;
  if (!IsVariant(type)) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  if (type == modding::variants::kEvolveTypeCustomVariant) {
    modding::variants::VariantChangeEnded(actor);  // none of the game's stats: its awards count its own variants
    return;
  }
  const uint32_t stat = static_cast<uint32_t>(type) + 5;
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, actor->_pinata.tag, player::playerWorkspaceGetStoryPlayer()) == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstVariant);
  }
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(stat, actor->_pinata.tag, 1);
  player::playerNetSyncSendIncDecPinataAutoScriptStat(stat, actor->_pinata.tag);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatVariant);
}
DETIP_NATIVE(sub_82454F00, meRecordVariant);

// meSendEvolveAlert(strategy): the evolve game event sent for the actor, with the evolve tag and an alert record
// pointing at the strategy's alert reply. Answers what the event send answers, which the evolve tick tests.
uint32_t meSendEvolveAlert(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  game::gameEventAlert_s alert{};
  alert.dismissable = 1;
  alert.automatic = 0;
  alert.answer = &strategy->_evolve.alertHandle;
  alert.keepOpen = 1;
  alert.timed = 1;
  alert.viewedCancelled = 0;
  const int32_t tag = meGetEvolveTag(strategy);
  return game::gameEventSendEvolve(actor, 1, tag, &alert);
}
DETIP_NATIVE(sub_82454850, meSendEvolveAlert);

// meDoBluebottleBurnEffect(strategy): once (no emitter yet, not landed), the burn emitter named by the Evolve
// parameters, scaled by the actor's model scale, its scale and 6, inserted on the actor and its burning synced.
void meDoBluebottleBurnEffect(entityStrategyPinataAnimalInst_s* strategy) {
  const evolveParams_s* params = EvolveParams(strategy);
  if (strategy->_evolve.burnEmitter != 0 || strategy->_evolve.bluebottleWatered != 0) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = strategy->_evolve.bluebottleWatered;
  runTime->scale = actor->_model.scale.x * actor->scale.x * kBurnScale;
  runTime->flags = avatar::kRunTimeHasScale;
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(params->burnEmitter, aid);
  strategy->_evolve.burnEmitter = avatar::avatarEmitterInsertFromAidVolumes(actor, aid, 0xFFFFFFFFu, 0, runTime);
  pinataactor::pinataactorNetSyncSendBurning(actor, 1);
}
DETIP_NATIVE(sub_82454A78, meDoBluebottleBurnEffect);

// meUpdateAnim(strategy) (name proposed): a burp waiting runs its timer down and then lets the pre evolve anim play.
// While the anim is to play the body's state is asked to play it (message 561 at speed 1): in 15 the pre evolve anim,
// in 61 the burp or the pre evolve anim, in 135 and 151 (without a burp) the flirt anim; the anim is sent on the net,
// and once the state answers it is no longer to play.
void meUpdateAnim(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (strategy->_evolve.burping != 0) {
    RunDown(strategy->_evolve.burpAnimTimer, actor->_timer.secs);
    if (!(strategy->_evolve.burpAnimTimer > 0.0f)) {
      strategy->_evolve.burping = 0;
      strategy->_evolve.shouldUpdateAnim = 1;
    }
  }
  if (strategy->_evolve.shouldUpdateAnim == 0) {
    return;
  }
  evolvePlayAnimMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgPlayAnim);
  msg.speed = 1.0f;
  const char* anim;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateBurnAnim:
      anim = kAnimPreEvolve;
      break;
    case kSubStateFrog:
      anim = strategy->_evolve.burping != 0 ? kAnimPreEvolveBurp : kAnimPreEvolve;
      break;
    case kSubStatePreEvolve:
    case kSubStateEvolve:
      if (strategy->_evolve.burping != 0) {
        return;
      }
      anim = kAnimFlirt;
      break;
    default:
      return;
  }
  CopyName(msg.anim, sizeof(msg.anim), anim);
  actor::actorStateInst_s* state = body->_state.controller;
  if (state != nullptr) {
    obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(state), &msg.header);
  }
  pinataactor::pinataactorNetSyncSendEvolveStuff(actor, 1, msg.anim, 0);
  if (msg.answer != 0) {
    strategy->_evolve.shouldUpdateAnim = 0;
  }
}
DETIP_NATIVE(sub_82454B18, meUpdateAnim);

// The new kind made in the animal's place: at its position and rotation, resident, with its colour blend reset, the
// label and accessories of the old one and its juice worth more; the scene and its controllers told (159), the old
// animal's requirement memory emptied and the old animal taken out. A wildcard switch carries over to a garden
// species. False while the bundle still loads.
bool meSpawnEvolved(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, int32_t tag) {
  asset::assetDbPackageManagerLoadUnit_s* unit = &strategy->_evolve.bundle.unit;
  if (asset::assetDbPackageManagerIsUnitLoaded(unit) == 0) {
    return false;
  }
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarRotGetPYR(actor, &rot);
  garden::gardenBudgetSetException(tag, 0);
  avatar::avatarInst_s* evolved = spawn::spawn_supportPinataCreateGeneral(actor->scene, &pos, &rot, 1.0f, tag, actor->_pinata.age, actor);
  garden::gardenBudgetSetException(1, 46);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
  asset::assetDbPackageManagerInitLoadUnit(unit);
  support::supportPinataMsg_Send_SetResident(evolved, 1, 1);
  pinataactor::PinataActorOf(evolved)->resColBlendTimer = 0.0f;
  ui::uiGameAvatarNewResident(evolved, kNewResidentEvolved);
  const int32_t type = strategy->_evolve.evolveType;
  if (type >= 5 && type < 14 && actor->_pinata.tagClass == 0) {
    entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
    if (body->isWildcard != 0) {
      entityBodyPinataAnimalSetIsWildcard(reinterpret_cast<entityBodyPinataAnimalInst_s*>(ActorBody(evolved)), std::bit_cast<uint32_t>(body->wildcardSwitchId));
    }
  }
  support::supportPinataLabelApplyPlayersLabel(evolved);
  pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(evolved), kJuiceValueEvolved, kNewJuiceMultiplier);
  *garden::gardenBudgetGetIgnoreAccessories() = 1;
  ds::dsList_s* accessories = pinataactor::PinataActorOf(actor)->accessoryWorkspace.list;
  if (accessories != nullptr) {
    const auto* end = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(static_cast<uint8_t*>(accessories->top));
    for (auto* entry = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(static_cast<uint8_t*>(accessories->base)); entry < end; ++entry) {
      pinataactor::meAddAccessory(&pinataactor::PinataActorOf(evolved)->accessoryWorkspace, entry->tag, entry->fadeTimer, entry->scaleOverride.x, static_cast<uint32_t>(entry->useAnimatedSections), static_cast<uint32_t>(entry->temporary), entry->colour);
    }
  }
  *garden::gardenBudgetGetIgnoreAccessories() = 0;
  evolveEvolvedMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgEvolved);
  msg.oldActor = actor;
  msg.newActor = evolved;
  scene::sceneObjMsgSendToAllInScene(actor->scene, &msg.header);
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  ds::dsList_s* memory = static_cast<requirements::requirementsMemoryUnit_s*>(JuiceOf(actor)->memoryRequirements)->memory;
  uint8_t* const base = memory->base;
  memory->listSize = 0;
  memory->top = base;
  pinataactor::PinataActorOf(actor)->shouldGeneratorSaveDetails = 0;
  scene::sceneAvatarRemoveInstX(actor);
  return true;
}

}  // namespace

// entityStrategyPinataAnimalIdEvolve_meSetSubState(strategy, subState) (name proposed): leaving a burn state (14 or 15)
// releases the body's burn trail; then the sub state is set and starts:
//  12: the animal turns to the target's locator and walks there (urgency 2, within 10), ignoring the target as it goes.
//  13: it lands (goal 43: 60, region 3) and gets standing quickly.
//  14: the burn callout (151) creates the trail's emitters, and the timer gets the stats' evolve time.
//  15: the burn callout again, the test anim transition and the pre evolve anim.
//  48: the evolve bundle is freed and its load unit set up again.
//  61: the timer gets the stats' evolve time, no burp, the pre evolve anim and the test anim transition.
//  135: the test anim transition and the pre evolve anim; a burn emitter is released and the burning ends on the net.
//  151: the evolve itself waits 8 seconds; a variant (type 2, 3 or 4) gets the stats' first, second or third variant
//       colour on its body now.
void entityStrategyPinataAnimalIdEvolve_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  stats::statsActorAnimal_s* stats = Stats(actor);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  const int32_t previous = strategy->subState;
  if (previous >= static_cast<int32_t>(kSubStateBurn) && previous <= static_cast<int32_t>(kSubStateBurnAnim)) {
    support::supportAvatarTrailRelease(actor, &pinataactor::PinataBodyOf(body)->trailFx);
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateApproachTarget: {
      avatar::avatarInst_s* target = strategy->_evolve.bluebottleLantern;
      ml::mlVec pos;
      const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(target, kLocatorEvolveTarget);
      avatar::avatarModelLocatorGetPosition(target, locator, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.moveMask = 2;
      move.isPlayerDirected = 1;
      move.radiusThreshold = 10.0f;  // 0x8210A9F4
      move.makeDestinationSafe = 0;
      move.obeyNoFlyPeriod = 0;
      meMoveToPosition(&move, &pos);
      avatar::avatarDeflectAddIgnoreAvatar(actor, strategy->_evolve.bluebottleLantern);
      return;
    }
    case kSubStateLand:
      AddLandGoals(mind);
      return;
    case kSubStateBurn:
      avatar::avatarCalloutExec(&actor->_callout, kCalloutBurn, support::meCreateEmittersCalloutCallback, nullptr, actor, TrailAsAvatar(body));
      strategy->_evolve.timer = *stats::statsActorAnimalGetEvolveTime(stats);
      return;
    case kSubStateBurnAnim:
      avatar::avatarCalloutExec(&actor->_callout, kCalloutBurn, support::meCreateEmittersCalloutCallback, nullptr, actor, TrailAsAvatar(body));
      AddTransitionGoal(mind, kTransitionTestAnim);
      strategy->_evolve.shouldUpdateAnim = 1;
      return;
    case kSubStateReleaseBundle:
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_evolve.bundle.unit);
      asset::assetDbPackageManagerInitLoadUnit(&strategy->_evolve.bundle.unit);
      return;
    case kSubStateFrog:
      strategy->_evolve.timer = *stats::statsActorAnimalGetEvolveTime(stats);
      strategy->_evolve.burping = 0;
      strategy->_evolve.shouldUpdateAnim = 1;
      AddTransitionGoal(mind, kTransitionTestAnim);
      return;
    case kSubStatePreEvolve:
      AddTransitionGoal(mind, kTransitionTestAnim);
      strategy->_evolve.shouldUpdateAnim = 1;
      ReleaseBurnEmitter(strategy, actor);
      return;
    case kSubStateEvolve: {
      const int32_t type = strategy->_evolve.evolveType;
      strategy->_evolve.timer = kEvolveSeconds;
      if (type == modding::variants::kEvolveTypeCustomVariant) {
        modding::variants::VariantPutOn(actor);
      } else if (IsVariant(type)) {
        entityBodyPinataAnimalSetVariantColour(reinterpret_cast<entityBodyPinataAnimalInst_s*>(body), static_cast<int32_t>(stats::statsActorAnimalGetVariantColour(&stats->actorCommon.common, static_cast<uint32_t>(type - kTypeVariant1))));
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82453570, entityStrategyPinataAnimalIdEvolve_meSetSubState);

// entityStrategyPinataAnimalIdEvolveCanDo(strategy): 1 when the animal can evolve (unless the script says nothing
// happens), keeping what into: a bluebottle (tag 11) offered a waiting target of tag 730 walks up to it first (type 1);
// otherwise the evolve its eating made possible (its canEvolveType; type 1 not for a bluebottle), only without an
// offered target.
float entityStrategyPinataAnimalIdEvolveCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  float result = 0.0f;
  if (support::supportPinataScriptGetNothingHappens() == 0) {
    avatar::avatarInst_s* avatar = ActorBody(Actor(strategy))->actor;
    auto possible = static_cast<int32_t>(pinataactor::PinataActorOf(avatar)->canEvolveType);
    if (possible == modding::variants::kEvolveTypeCustomVariant && !modding::variants::VariantIsChanging(avatar)) {
      possible = 0;  // a save's, of a mod that is not loaded
    }
    if (avatar->_pinata.tag == kTagBluebottle) {
      if (target != nullptr && target->_pinata.tag == kTagBluebottleTarget && LanternLit(target)) {
        strategy->_evolve.bluebottleLantern = target;
        strategy->_evolve.evolveType = 1;
        result = 1.0f;
      } else if (possible != 0 && possible != 1 && target == nullptr) {
        strategy->_evolve.evolveType = possible;
        result = 1.0f;
      }
    } else if (possible != 0 && target == nullptr) {
      strategy->_evolve.evolveType = possible;
      result = 1.0f;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82453AD0, entityStrategyPinataAnimalIdEvolveCanDo);

// entityStrategyPinataAnimalIdEvolveInit(strategy): the bundle's load unit set up and its load started, the body
// flagged evolving (+1046), the evolve state cleared; then the first sub state: 61 for a frog (tag 44) evolving, for a
// bluebottle 12 (walk to the target) or 13 (land, type 15), else 135 (the pre evolve anim).
void entityStrategyPinataAnimalIdEvolveInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_evolve.bundle.unit);
  ActorBodyFlags(Actor(strategy))[kFlagEntering] = 1;
  strategy->_evolve.sentEndGameEvent = 0;
  strategy->_evolve.alertHandle = 0xFFFFFFFFu;
  strategy->_evolve.bluebottleWatered = 0;
  strategy->_evolve.shouldUpdateAnim = 0;
  strategy->_evolve.burnEmitter = 0;
  meStartLoadingBundle(strategy);
  const int32_t type = strategy->_evolve.evolveType;
  uint32_t subState = kSubStatePreEvolve;
  if (type == 1 && actor->_pinata.tag == kTagFrog) {
    subState = kSubStateFrog;
  } else if (actor->_pinata.tag == kTagBluebottle) {
    if (type == 1) {
      subState = kSubStateApproachTarget;
    } else if (type == 15) {
      subState = kSubStateLand;
    }
  }
  entityStrategyPinataAnimalIdEvolve_meSetSubState(strategy, subState);
}
DETIP_NATIVE(sub_82453BC0, entityStrategyPinataAnimalIdEvolveInit);

// entityStrategyPinataAnimalIdEvolveRelease(strategy): the body's evolving flag cleared and a variant recorded; a
// bluebottle evolve (type 1 or 15) not announced yet sends its game event (3) with the evolve tag; the burn emitter
// released, the possible evolve worked out again, the body's trail link and the target's mutual deflection ignores
// dropped, and the bundle freed.
void entityStrategyPinataAnimalIdEvolveRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = 0;
  ActorBodyFlags(actor)[kFlagEntering] = 0;
  meRecordVariant(strategy);
  const int32_t type = strategy->_evolve.evolveType;
  if (IsBluebottleEvolve(type) && strategy->_evolve.sentEndGameEvent == 0) {
    const int32_t tag = meGetEvolveTag(strategy);
    evolveGameEvent_s event{};
    constexpr uint32_t kWords[9] = {3, 0, 1, 1, 1, 0, 0, 0, 0};
    std::memcpy(event.words, kWords, sizeof(kWords));
    event.actor = actor;
    event.tag = tag;
    support::supportPinataMsg_Send_GameEvent(reinterpret_cast<const support::supportPinataGameEvent_s*>(&event));
    strategy->_evolve.sentEndGameEvent = 1;
  }
  ReleaseBurnEmitter(strategy, actor);
  const uint32_t possible = support::supportPinataAnimalEvolveGetTypePossible(actor);
  // A custom variant's meal still counts when it was interrupted, as the game's requirements would still be met.
  pinataactor::PinataActorOf(actor)->canEvolveType = possible == 0 && modding::variants::VariantIsChanging(actor) ? modding::variants::kEvolveTypeCustomVariant : possible;
  pinataactor::pinataactorBodyInst_s* pinataBody = pinataactor::PinataBodyOf(body);
  fx::effectPinataEvolve* glow = EvolveGlow(pinataBody);
  if (glow != nullptr) {
    glow->avatar = nullptr;
    pinataBody->link = nullptr;
  }
  avatar::avatarInst_s* target = strategy->_evolve.bluebottleLantern;
  if (target != nullptr) {
    if (avatar::meRemoveIgnoreAvatar(actor, target) != 0) {
      avatar::meRemoveIgnoreAvatar(target, actor);
    }
    support::supportAvatarTrailRelease(actor, &pinataBody->trailFx);
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_evolve.bundle.unit);
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_evolve.bundle.unit);
}
DETIP_NATIVE(sub_82453C98, entityStrategyPinataAnimalIdEvolveRelease);

// entityStrategyPinataAnimalIdEvolveMessage(strategy, msg): 264 ends the burn (14, 15): no more burn effect, its
// emitter released and the burning sent off; 173 sends the evolve alert when it was not answered yet and loads the
// bundle; the target going away (160) is forgotten, and without a burn running the animal does something else; the
// frog's call (455 while waiting, 61) is counted and plays the test anim with its burn callout; 574 answers 1 while
// waiting, 624 answers 0.
void entityStrategyPinataAnimalIdEvolveMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  pinataactor::pinataactorMsgWords_s* words = pinataactor::AsWords(msg);
  const auto id = static_cast<int32_t>(msg->id);
  const int32_t subState = strategy->subState;
  switch (id) {
    case 264:
      if (subState == static_cast<int32_t>(kSubStateBurn) || subState == static_cast<int32_t>(kSubStateBurnAnim)) {
        strategy->_evolve.bluebottleWatered = 1;
        ReleaseBurnEmitter(strategy, actor);
      }
      return;
    case 173:
      if (strategy->_evolve.alertHandle == kAlertUnanswered) {
        meSendEvolveAlert(strategy);
      }
      meStartLoadingBundle(strategy);
      return;
    case static_cast<int32_t>(kMsgTargetRemoved): {
      if (reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar != strategy->_evolve.bluebottleLantern) {
        return;
      }
      const auto emitter = static_cast<int32_t>(strategy->_evolve.burnEmitter);
      strategy->_evolve.bluebottleLantern = nullptr;
      if (emitter == 0) {
        actor::actorMindGoalListClear(mind);
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      return;
    }
    case 455:
      if (subState == static_cast<int32_t>(kSubStateFrog)) {
        ++strategy->_evolve.frogNumTimesPoked;
        AddTransitionGoal(mind, kTransitionTestAnim);
        strategy->_evolve.burping = 1;
        strategy->_evolve.shouldUpdateAnim = 1;
        strategy->_evolve.burpAnimTimer = 1.0f;  // 0x8215C734
        avatar::avatarCalloutExec(&actor->_callout, kCalloutBurn, nullptr, nullptr, actor, actor);
      }
      return;
    case 574:
      if (subState == static_cast<int32_t>(kSubStateFrog)) {
        words->arg[0] = 1;
      }
      return;
    case 624:
      words->arg[0] = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824548D8, entityStrategyPinataAnimalIdEvolveMessage);

// entityStrategyPinataAnimalIdEvolveTick(strategy): the walk (12) and the land (13) handle the common interrupts first
// (any handled ends the tick); the other sub states handle the evolve mask. The anim is updated, then:
//  12: without a target (or one no longer waiting) the animal picks something else; once its goals ran out it lands
//      and the burn (14) starts. 13 burns at once.
//  14: the burn effect, then the burn anim (15) once the goals ran out.
//  15: the burn effect until its time is up: then the stats' chance decides between evolving (135) and failing (a
//      quarter of its health, something else). Landed it evolves at once.
//  61: the frog calls until the stats' count; past the wait the chance decides as in 15 (a failed frog gives up too).
//  135: a bluebottle evolve sends its alert and waits for it (157) when the mate cutscene can launch and the alert has
//       a reply record, else evolves (151).
//  157: evolves once the alert opened. 151: the evolve's own trail burns down (not for a variant), then 56.
//  56: the evolve stats counted (not for a variant); the dinosaur evolves its own way, an animal with no evolve tag
//      picks something else, any other is replaced by the new kind once its bundle loaded. A bluebottle evolve then
//      sends its game event (3).
// The evolve mask is handled again at the end, except where a sub state ends the tick early.
void entityStrategyPinataAnimalIdEvolveTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  stats::statsActorAnimal_s* stats = Stats(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const evolveParams_s* params = EvolveParams(strategy);
  const auto first = static_cast<uint32_t>(strategy->subState);
  if (first == kSubStateApproachTarget || first == kSubStateLand) {
    if (meHandleCommonInterrupts(strategy) != 0) {
      return;
    }
  } else {
    entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsEvolving);
  }
  meUpdateAnim(strategy);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateApproachTarget: {
      avatar::avatarInst_s* target = strategy->_evolve.bluebottleLantern;
      if (target == nullptr || !LanternLit(target)) {
        actor::actorMindGoalListClear(mind);
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      AddLandGoals(mind);
      SetSubState(strategy, kSubStateBurn);
      return;
    }
    case kSubStateLand:
      SetSubState(strategy, kSubStateBurn);
      return;
    case kSubStateBurn:
      meDoBluebottleBurnEffect(strategy);
      if (!GoalListEmpty(mind)) {
        return;
      }
      SetSubState(strategy, kSubStateBurnAnim);
      return;
    case kSubStateBurnAnim:
      if (strategy->_evolve.bluebottleWatered != 0) {
        SetSubState(strategy, kSubStatePreEvolve);
        break;
      }
      meDoBluebottleBurnEffect(strategy);
      RunDown(strategy->_evolve.timer, actor->_timer.secs);
      if (strategy->_evolve.timer > 0.0f) {
        break;
      }
      if (EvolveChance(stats)) {
        SetSubState(strategy, kSubStatePreEvolve);
        break;
      }
      EvolveFailed(strategy, actor, false);
      break;
    case kSubStateFrog:
      RunDown(strategy->_evolve.timer, actor->_timer.secs);
      if (strategy->_evolve.frogNumTimesPoked < *stats::statsActorAnimalGetFrogCalls(stats)) {
        if (strategy->_evolve.timer > 0.0f) {
          break;
        }
        if (!EvolveChance(stats)) {
          EvolveFailed(strategy, actor, true);
          break;
        }
      }
      SetSubState(strategy, kSubStatePreEvolve);
      break;
    case kSubStatePreEvolve: {
      const int32_t type = strategy->_evolve.evolveType;
      uint32_t next = kSubStateEvolve;
      if (IsBluebottleEvolve(type)) {
        const uint32_t canLaunch = live::liveSessionInstIsMultiplayerGame(0) != 0 ? support::supportPinataSceneCanLaunchMateCutscene() : 1u;
        const uint32_t sent = meSendEvolveAlert(strategy);
        if (canLaunch != 0 && sent != 0 && static_cast<int32_t>(strategy->_evolve.alertHandle) != -1) {
          next = kSubStateWaitForAlert;
        }
      }
      SetSubState(strategy, next);
      break;
    }
    case kSubStateWaitForAlert:
      if (ui::uiGameAlertCheckOpened(strategy->_evolve.alertHandle) != 0) {
        SetSubState(strategy, kSubStateEvolve);
      }
      break;
    case kSubStateEvolve: {
      RunDown(strategy->_evolve.timer, actor->_timer.secs);
      if (!IsVariant(strategy->_evolve.evolveType)) {
        pinataactor::pinataactorBodyInst_s* pinataBody = pinataactor::PinataBodyOf(body);
        if (EvolveGlow(pinataBody) == nullptr) {
          void* memory = Allocate(sizeof(fx::effectPinataEvolve));
          fx::effectPinataEvolve* made = memory != nullptr ? fx::effectPinataEvolve__effectPinataEvolve(static_cast<fx::effectPinataEvolve*>(memory), actor->scene, actor, params->trailParams, 0u) : nullptr;
          pinataBody->link = reinterpret_cast<pinataactor::pinataactorBodyLink_s*>(made);
          pinataactor::pinataactorNetSyncSendEvolveStuff(actor, 0, nullptr, 1);
        }
        RunDown(strategy->_evolve.timer, actor->_timer.secs);
        fx::effectPinataEvolve* glow = EvolveGlow(pinataBody);
        const float left = strategy->_evolve.timer;
        glow->timeLeft = left;
        if (!(left > 0.0f) && fx::effectPinataEvolve__setTimeLeft(glow) != 0) {
          pinataactor::pinataactorNetSyncSendEvolveStuff(actor, 0, nullptr, 0);
          pinataBody->link = nullptr;
        }
      }
      if (!(strategy->_evolve.timer > 0.0f)) {
        SetSubState(strategy, kSubStateEvolved);
      }
      break;
    }
    case kSubStateEvolved: {
      if (!IsVariant(strategy->_evolve.evolveType)) {
        player::playerInst_s* player = player::playerWorkspaceGetStoryPlayer();
        if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatEvolves, actor->_pinata.tag, player) == 0) {
          support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstEvolve);
        }
        support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatEvolves, actor->_pinata.tag, 1);
        player::playerNetSyncSendIncDecPinataAutoScriptStat(kStatEvolves, actor->_pinata.tag);
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatEvolved);
      }
      const int32_t tag = meGetEvolveTag(strategy);
      if (actor->_pinata.tag == kTagDinosaur) {
        support::supportPinataAnimalDinosaurReleaseTextures(actor);
        support::supportPinataAnimalDinosaurSetColour(actor, reinterpret_cast<entityBodyPinataAnimalInst_s*>(body), kDinosaurEvolvedColour);
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      } else if (tag == 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      } else if (!meSpawnEvolved(strategy, actor, tag)) {
        return;
      }
      if (IsBluebottleEvolve(strategy->_evolve.evolveType)) {
        evolveGameEvent_s event{};
        event.tag = meGetEvolveTag(strategy);
        event.words[0] = 3;
        event.actor = actor;
        event.unknown_28 = 0;
        event.words[4] = 1;
        event.words[1] = 0;
        event.words[2] = 1;
        event.words[3] = 1;
        support::supportPinataMsg_Send_GameEvent(reinterpret_cast<const support::supportPinataGameEvent_s*>(&event));
        strategy->_evolve.sentEndGameEvent = 1;
      }
      break;
    }
    default:
      return;
  }
  entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsEvolving);
}
DETIP_NATIVE(sub_82453DC8, entityStrategyPinataAnimalIdEvolveTick);

}  // namespace detip::native::entity
