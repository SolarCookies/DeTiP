// entity_strategy_pinata_animal_tables, native: the strategy tables the animal's selectors are built on, as the retail
// data has them (guest .data, read from the IDB: the main selector's 189 strategies and the five sub selectors'), and
// their static runtime records (83DBE25C to 83DBE270). Each entry is a strategy's id, block time, its seven functions
// (CanDo, IntendToDo, Init, Tick, Message, Release, ExitInterrupted; none where the retail table has the empty
// function), its name (which names its parameter asset), and whether tag classes 0 and 2 may follow it. The first
// selector built on a table opens each strategy's parameter asset and fills its flags in place.
//
// The small functions the tables share that the IDB has no function for (bare leaves reached only through the tables)
// are written here, each with the address it has on the guest.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_types.h"
#include "game/entity/entity_strategy/entity_strategy.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/garden/garden_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/player/player.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using strategy::Actor;
using strategy::Body;

namespace {

// The messages the shared message functions answer: an avatar gone (160), smashed (316) or removed (317), the home
// asked for (536), a cutscene ended (173) and a stuck animal told to trample (615); each has the avatar at +4.
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAvatarSmashed = 316;
constexpr uint32_t kMsgAvatarRemoved = 317;
constexpr uint32_t kMsgGetHome = 536;
constexpr uint32_t kMsgCutsceneEnded = 173;
constexpr uint32_t kMsgTrampleAvatar = 615;

struct AvatarMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

AvatarMsg* AsAvatarMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<AvatarMsg*>(msg);
}

// The unblock alert of an approach that has none (a xui handle).
constexpr uint32_t kNoAlert = 0xEEEEEEEEu;

// The tag of Seedos and the tag class of the strategies kept to class 2 (an actor's +0x84 and +0x88).
constexpr int32_t kTagSeedos = 387;
constexpr uint32_t kTagClassTwo = 2;

// A pinata body's trampling flag (+1114 of the body, its flag bytes from +1040).
constexpr uint32_t kBodyFlagTrampling = 1114 - 1040;

// The sub state RuffianPoison and DastardosGiveOrdersToRuffians start in.
constexpr int32_t kSubStateStart = 3;

// 82465D40: the score of a strategy that may always be done (or always intended).
float AlwaysScore([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy) {
  return 1.0f;
}

// 82491C38: Seedos's strategies (SeedosAfterTalk, SeedosLookForSeeds): 1 for Seedos.
float SeedosCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tag == kTagSeedos ? 1.0f : 0.0f;
}

// 82487F98: ReactToSpadeHit and BeingGivenMoney: 1 for an actor of tag class 2.
float TagClassTwoCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<uint32_t>(Actor(strategy)->_pinata.tagClass) == kTagClassTwo ? 1.0f : 0.0f;
}

// 82493718: SeedosThrowIntoGarden and SeedosThrowWeeds: not in the just for fun game.
float NotJustForFunCanDo([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy) {
  return player::playerInstGetJustForFunFlag() != 0 ? 0.0f : 1.0f;
}

// 82448110: RuffianPoison and DastardosGiveOrdersToRuffians start in sub state 3.
void StartSubStateInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kSubStateStart;
}

// 8246E460: the many strategies whose Release only clears the sub state.
void ResetSubStateRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 0;
}

// 82486FE0: Rampage's Release: the body stops trampling.
void RampageRelease(entityStrategyPinataAnimalInst_s* strategy) {
  reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(Body(strategy))->flags[kBodyFlagTrampling] = 0;
}

// 8249F4C8: Unpack's Release: the actor's deflection surface mask put back from its backup, the sub state cleared.
void UnpackRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor->_deflect.surfaceMask = actor->_deflect.backupSurfaceMask;
  strategy->subState = 0;
}

// 82492218: SeedosAtHome's and StorkAtHome's Release: the animal's own food source enabled again, the partition told.
void HomeFoodSourceRelease(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* source = strategy->_selfFoodSource;
  if (source == nullptr || (source->flags & scene::kFoodSourceEnabled) != 0) {
    return;
  }
  source->flags |= scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeUpdateOccupancy(app::appSceneGetPartitionCubeWorkspace(source->manager->scene), &source->partition);
}

// 82493CB0: SeedosThrowWeeds's Release: the prop's assets freed.
void SeedosThrowWeedsRelease(entityStrategyPinataAnimalInst_s* strategy) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->propLoadUnit.unit);
}

// 8245E728: GoGym's Message: its target gone (160, 316, 317) is forgotten; the home asked for (536) is answered with it.
void GoGymMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgGetHome) {
    AsAvatarMsg(msg)->avatar = strategy->_now.target;
    return;
  }
  if ((id == kMsgAvatarGone || id == kMsgAvatarSmashed || id == kMsgAvatarRemoved) && AsAvatarMsg(msg)->avatar == strategy->_now.target) {
    strategy->_now.target = nullptr;
  }
}

// 82464008: GoProducing's Message: as GoGym's, but a removed target (317) is kept.
void GoProducingMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgGetHome) {
    AsAvatarMsg(msg)->avatar = strategy->_now.target;
    return;
  }
  if ((id == kMsgAvatarGone || id == kMsgAvatarSmashed) && AsAvatarMsg(msg)->avatar == strategy->_now.target) {
    strategy->_now.target = nullptr;
  }
}

// 82478760: the pests' Message: an avatar gone (160, 316, 317) taken out of the pest's items.
void PestItemMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarGone || id == kMsgAvatarSmashed || id == kMsgAvatarRemoved) {
    entityStrategyPinataAnimalIdPestCommonRemoveItem(strategy, AsAvatarMsg(msg)->avatar);
  }
}

// 8243EBE8: ApproachGarden's Message: a cutscene ended (173) with no unblock alert up sends the sighted alert.
void ApproachGardenMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgCutsceneEnded || strategy->_approachGarden.unblockAlert != kNoAlert) {
    return;
  }
  entityStrategyPinataAnimalIdApproachGarden_meSendSightedAlert(Actor(strategy), strategy);
}

// 82446D08: DastardosApproachSickAnimal's and DastardosReturnHome's Message: told to trample (615) for himself, the
// garden's Dastardos controller is marked stuck.
void DastardosStuckMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (msg->id != kMsgTrampleAvatar || AsAvatarMsg(msg)->avatar != actor) {
    return;
  }
  garden::gardenMain_s* garden = actor->scene->game->garden;
  garden->dastardos.dastardosControllerInst->isStuck = 1;
}

// The strategies of the main selector (82BC11B8).
entityStrategyPinataSelectorEntry_s kMainEntries[] = {
    {1141, 0.0f, entityStrategyPinataAnimalIdNever, AlwaysScore, entityStrategyPinataAnimalIdNullInit, nullptr, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Null", nullptr, 1, 1},
    {1123, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdHoverIntendToDo, entityStrategyPinataAnimalIdHoverInit, entityStrategyPinataAnimalIdHoverTick, nullptr, nullptr, entityStrategyPinataAnimalIdStandAndEnd, "Hover", nullptr, 1, 0},
    {1147, 0.0f, entityStrategyPinataAnimalIdPerchCanDo, AlwaysScore, entityStrategyPinataAnimalIdPerchInit, entityStrategyPinataAnimalIdPerchTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Perch", nullptr, 1, 0},
    {1054, 0.0f, entityStrategyPinataAnimalIdLeaveHomeCanDo, entityStrategyPinataAnimalIdAtHomeIntendToDo, entityStrategyPinataAnimalIdAtHomeInit, entityStrategyPinataAnimalIdAtHomeTick, entityStrategyPinataAnimalIdAtHomeMessage, entityStrategyPinataAnimalIdAtHomeRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "AtHome", nullptr, 1, 1},
    {1136, 0.0f, entityStrategyPinataAnimalIdLeaveHomeCanDo, entityStrategyPinataAnimalIdLeaveHomeIntendToDo, entityStrategyPinataAnimalIdLeaveHomeInit, entityStrategyPinataAnimalIdLeaveHomeTick, nullptr, entityStrategyPinataAnimalIdLeaveHomeRelease, entityStrategyPinataAnimalIdStandAndEnd, "LeaveHome", nullptr, 1, 1},
    {1084, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdDisappointedInit, entityStrategyPinataAnimalIdDisappointedTick, nullptr, nullptr, entityStrategyPinataAnimalIdStandAndEnd, "Disappointed", nullptr, 1, 1},
    {1221, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdTrampledInit, entityStrategyPinataAnimalIdTrampledTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Trampled", nullptr, 1, 0},
    {1187, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdReconstructingInit, entityStrategyPinataAnimalIdReconstructingTick, entityStrategyPinataAnimalIdReconstructingMessage, entityStrategyPinataAnimalIdReconstructingRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Reconstructing", nullptr, 1, 0},
    {1107, 0.0f, entityStrategyPinataAnimalIdGoGymCanDo, entityStrategyPinataAnimalIdGoGymIntendToDo, entityStrategyPinataAnimalIdGoGymInit, entityStrategyPinataAnimalIdGoGymTick, GoGymMessage, entityStrategyPinataAnimalIdGoGymRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GoGym", nullptr, 1, 0},
    {1109, 0.0f, entityStrategyPinataAnimalIdGoMiningCanDo, entityStrategyPinataAnimalIdGoMiningIntendToDo, entityStrategyPinataAnimalIdGoMiningInit, entityStrategyPinataAnimalIdGoMiningTick, entityStrategyPinataAnimalIdGoMiningMessage, entityStrategyPinataAnimalIdGoMiningRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GoMining", nullptr, 1, 1},
    {1110, 0.0f, entityStrategyPinataAnimalIdGoProducingCanDo, entityStrategyPinataAnimalIdGoProducingIntendToDo, entityStrategyPinataAnimalIdGoProducingInit, entityStrategyPinataAnimalIdGoProducingTick, GoProducingMessage, entityStrategyPinataAnimalIdGoProducingRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GoProducing", nullptr, 1, 0},
    {1181, 0.0f, entityStrategyPinataAnimalIdProduceReadyCanDo, AlwaysScore, entityStrategyPinataAnimalIdProduceReadyInit, entityStrategyPinataAnimalIdProduceReadyTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdStandAndEnd, "ProduceReady", nullptr, 1, 0},
    {1222, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdTrampleRuffianIntendToDo, entityStrategyPinataAnimalIdTrampleRuffianInit, entityStrategyPinataAnimalIdTrampleRuffianTick, entityStrategyPinataAnimalIdTrampleRuffianMessage, entityStrategyPinataAnimalIdTrampleRuffianRelease, entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted, "TrampleRuffian", nullptr, 1, 0},
    {1144, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdParalysedInit, entityStrategyPinataAnimalIdParalysedTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Paralysed", nullptr, 1, 1},
    {1124, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdHumanRocketInit, nullptr, nullptr, entityStrategyPinataAnimalIdHumanRocketRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "HumanRocket", nullptr, 0, 1},
    {1090, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdEmergencyLandingInit, entityStrategyPinataAnimalIdEmergencyLandingTick, entityStrategyPinataAnimalIdDragonFightProfessorMessage, entityStrategyPinataAnimalIdTrampleRuffianRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "EmergencyLanding", nullptr, 1, 0},
    {1215, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdStandInit, entityStrategyPinataAnimalIdStandTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Stand", nullptr, 1, 1},
    {1139, 0.0f, entityStrategyPinataAnimalIdMoveCanDo, AlwaysScore, entityStrategyPinataAnimalIdMoveInit, entityStrategyPinataAnimalIdMoveTick, nullptr, entityStrategyPinataAnimalIdMoveRelease, entityStrategyPinataAnimalIdMoveExitInterrupted, "Move", nullptr, 1, 1},
    {1178, 0.0f, entityStrategyPinataAnimalIdPlayWaitForLeaderCanDo, AlwaysScore, entityStrategyPinataAnimalIdPlayWaitForLeaderInit, entityStrategyPinataAnimalIdPlayWaitForLeaderTick, entityStrategyPinataAnimalIdPlayWaitForLeaderMessage, nullptr, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayWaitForLeader", nullptr, 1, 0},
    {1175, 0.0f, entityStrategyPinataAnimalIdPlayFightCanDo, entityStrategyPinataAnimalIdPlayCopycatIntendToDo, entityStrategyPinataAnimalIdPlayFightInit, entityStrategyPinataAnimalIdPlayFightTick, entityStrategyPinataAnimalIdPlayFightMessage, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayFight", nullptr, 1, 0},
    {1174, 0.0f, entityStrategyPinataAnimalIdPlayCopycatCanDo, entityStrategyPinataAnimalIdPlayCopycatIntendToDo, entityStrategyPinataAnimalIdPlayCopycatInit, entityStrategyPinataAnimalIdPlayCopycatTick, entityStrategyPinataAnimalIdPlayCopycatMessage, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayCopycat", nullptr, 1, 0},
    {1177, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdPlayCopycatCanDo, entityStrategyPinataAnimalIdPlayLeadTheWayInit, entityStrategyPinataAnimalIdPlayLeadTheWayTick, entityStrategyPinataAnimalIdPlayLeadTheWayMessage, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayLeadTheWay", nullptr, 1, 0},
    {1176, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdPlayFollowLeaderInit, entityStrategyPinataAnimalIdPlayFollowLeaderTick, nullptr, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayFollowLeader", nullptr, 1, 0},
    {1188, 0.0f, entityStrategyPinataAnimalIdRecreationCanDo, entityStrategyPinataAnimalIdRecreationIntendToDo, entityStrategyPinataAnimalIdRecreationInit, nullptr, nullptr, entityStrategyPinataAnimalIdRecreationRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Recreation", nullptr, 1, 1},
    {1137, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdLookInGardenIntendToDo, entityStrategyPinataAnimalIdLookInGardenInit, entityStrategyPinataAnimalIdLookInGardenTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "LookInGarden", nullptr, 1, 0},
    {1231, 0.0f, entityStrategyPinataAnimalIdVisitInvestigateCanDo, entityStrategyPinataAnimalIdVisitInvestigateIntendToDo, entityStrategyPinataAnimalIdVisitInvestigateInit, entityStrategyPinataAnimalIdVisitInvestigateTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "VisitInvestigate", nullptr, 1, 0},
    {1126, 0.0f, entityStrategyPinataAnimalIdIMapExploreCanDo, entityStrategyPinataAnimalIdIMapExploreIntendToDo, entityStrategyPinataAnimalIdIMapExploreInit, entityStrategyPinataAnimalIdIMapWanderTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "IMapExplore", nullptr, 1, 1},
    {1130, 0.0f, entityStrategyPinataAnimalIdIMapExploreCanDo, entityStrategyPinataAnimalIdIMapWanderIntendToDo, entityStrategyPinataAnimalIdIMapWanderInit, entityStrategyPinataAnimalIdIMapWanderTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "IMapWander", nullptr, 1, 1},
    {1105, 0.0f, entityStrategyPinataAnimalIdGetFoodCanDo, entityStrategyPinataAnimalIdGetFoodIntendToDo, entityStrategyPinataAnimalIdGetFoodInit, entityStrategyPinataAnimalIdGetFoodTick, nullptr, entityStrategyPinataAnimalEatReleaseForStrategyId, entityStrategyPinataAnimalIdGetFoodExitInterrupted, "GetFood", nullptr, 1, 0},
    {1104, 30.0f, entityStrategyPinataAnimalIdGetDrinkCanDo, entityStrategyPinataAnimalIdGetDrinkIntendToDo, entityStrategyPinataAnimalIdGetDrinkInit, entityStrategyPinataAnimalIdGetDrinkTick, nullptr, entityStrategyPinataAnimalIdGetDrinkRelease, entityStrategyPinataAnimalIdGetDrinkExitInterrupted, "GetDrink", nullptr, 1, 0},
    {1127, 0.0f, entityStrategyPinataAnimalIdIMapFeedingGroundCanDo, entityStrategyPinataAnimalIdIMapFeedingGroundIntendToDo, entityStrategyPinataAnimalIdIMapFeedingGroundInit, entityStrategyPinataAnimalIdIMapFeedingGroundTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "IMapFeedingGround", nullptr, 1, 0},
    {1128, 0.0f, entityStrategyPinataAnimalIdIMapGetFoodCanDo, entityStrategyPinataAnimalIdIMapGetFoodIntendToDo, entityStrategyPinataAnimalIdIMapGetFoodInit, entityStrategyPinataAnimalIdIMapGetFoodTick, nullptr, entityStrategyPinataAnimalIdIMapGetFoodRelease, entityStrategyPinataAnimalIdIMapGetFoodExitInterrupted, "IMapGetFood", nullptr, 1, 0},
    {1149, 0.0f, entityStrategyPinataAnimalIdPestAttackHelperCanDo, AlwaysScore, entityStrategyPinataAnimalIdCoughUpSweetInit, entityStrategyPinataAnimalIdPestAttackHelperTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PestAttackHelper", nullptr, 1, 0},
    {1151, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdPestBecomeTameInit, nullptr, entityStrategyPinataAnimalIdPestBecomeTameMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PestBecomeTame", nullptr, 1, 0},
    {1154, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestBurrowIntendToDo, entityStrategyPinataAnimalIdPestBurrowInit, entityStrategyPinataAnimalIdPestBurrowTick, nullptr, nullptr, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestBurrow", nullptr, 1, 0},
    {1157, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestEatEggIntendToDo, entityStrategyPinataAnimalIdPestEatEggInit, entityStrategyPinataAnimalIdPestEatEggTick, PestItemMessage, entityStrategyPinataAnimalIdPestEatRomanceSweetRelease, entityStrategyPinataAnimalIdPestEatEggExitInterrupted, "PestEatEgg", nullptr, 1, 0},
    {1150, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestAttackPlantIntendToDo, entityStrategyPinataAnimalIdPestAttackPlantInit, entityStrategyPinataAnimalIdPestAttackPlantTick, PestItemMessage, entityStrategyPinataAnimalIdPestAttackPlantRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestAttackPlant", nullptr, 1, 0},
    {1159, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestEatSeedIntendToDo, entityStrategyPinataAnimalIdPestEatSeedInit, entityStrategyPinataAnimalIdPestEatSeedTick, PestItemMessage, entityStrategyPinataAnimalIdPestEatRomanceSweetRelease, entityStrategyPinataAnimalIdPestEatEggExitInterrupted, "PestEatSeed", nullptr, 1, 0},
    {1160, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestEatSickAnimalIntendToDo, entityStrategyPinataAnimalIdPestEatSickAnimalInit, entityStrategyPinataAnimalIdPestEatSickAnimalTick, entityStrategyPinataAnimalIdPestEatSickAnimalMessage, entityStrategyPinataAnimalIdPestEatSickAnimalRelease, entityStrategyPinataAnimalIdPestEatSickAnimalExitInterrupted, "PestEatSickAnimal", nullptr, 1, 0},
    {1163, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestPoisonAnimalIntendToDo, entityStrategyPinataAnimalIdPestPoisonAnimalInit, entityStrategyPinataAnimalIdPestPoisonAnimalTick, PestItemMessage, entityStrategyPinataAnimalIdPestPoisonAnimalRelease, entityStrategyPinataAnimalIdPestPoisonAnimalExitInterrupted, "PestPoisonAnimal", nullptr, 1, 0},
    {1167, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestScareVisitorIntendToDo, entityStrategyPinataAnimalIdPestScareVisitorInit, entityStrategyPinataAnimalIdPestScareVisitorTick, PestItemMessage, entityStrategyPinataAnimalIdPestScareVisitorRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PestScareVisitor", nullptr, 1, 0},
    {1168, 0.0f, entityStrategyPinataAnimalIdPestSelectBehaviourCanDo, AlwaysScore, entityStrategyPinataAnimalIdPestSelectBehaviourInit, entityStrategyPinataAnimalIdPestSelectBehaviourTick, nullptr, entityStrategyPinataAnimalIdPestSelectBehaviourRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PestSelectBehaviour", nullptr, 1, 0},
    {1169, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestStartFightIntendToDo, entityStrategyPinataAnimalIdPestStartFightInit, entityStrategyPinataAnimalIdPestStartFightTick, PestItemMessage, entityStrategyPinataAnimalIdPestScareVisitorRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PestStartFight", nullptr, 1, 0},
    {1152, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, AlwaysScore, entityStrategyPinataAnimalIdPestBlowUpInit, entityStrategyPinataAnimalIdPestBlowUpTick, nullptr, nullptr, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestBlowUp", nullptr, 1, 0},
    {1165, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "PestRevertVariant", nullptr, 1, 0},
    {1158, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestEatRomanceSweetIntendToDo, entityStrategyPinataAnimalIdPestEatRomanceSweetInit, entityStrategyPinataAnimalIdPestEatRomanceSweetTick, PestItemMessage, entityStrategyPinataAnimalIdPestEatRomanceSweetRelease, entityStrategyPinataAnimalIdPestEatEggExitInterrupted, "PestEatRomanceSweet", nullptr, 1, 0},
    {1162, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestKillTheMoodIntendToDo, entityStrategyPinataAnimalIdPestKillTheMoodInit, entityStrategyPinataAnimalIdPestKillTheMoodTick, entityStrategyPinataAnimalIdPestKillTheMoodMessage, entityStrategyPinataAnimalIdPestKillTheMoodRelease, entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted, "PestKillTheMood", nullptr, 1, 0},
    {1171, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestTrampleIntendToDo, entityStrategyPinataAnimalIdPestTrampleInit, entityStrategyPinataAnimalIdPestTrampleTick, PestItemMessage, entityStrategyPinataAnimalIdPestTrampleRelease, entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted, "PestTrample", nullptr, 1, 0},
    {1170, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestStingIntendToDo, entityStrategyPinataAnimalIdPestKillTheMoodInit, entityStrategyPinataAnimalIdPestStingTick, entityStrategyPinataAnimalIdPestStingMessage, entityStrategyPinataAnimalIdPestKillTheMoodRelease, entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted, "PestSting", nullptr, 1, 0},
    {1114, 0.0f, entityStrategyPinataAnimalIdGrowUpCanDo, AlwaysScore, entityStrategyPinataAnimalIdGrowUpInit, entityStrategyPinataAnimalIdGrowUpTick, entityStrategyPinataAnimalIdGrowUpMessage, entityStrategyPinataAnimalIdGrowUpRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GrowUp", nullptr, 1, 0},
    {1148, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdPerformTrickIntendToDo, entityStrategyPinataAnimalIdPerformTrickInit, entityStrategyPinataAnimalIdPerformTrickTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PerformTrick", nullptr, 1, 0},
    {1085, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdDistractDastardosIntendToDo, entityStrategyPinataAnimalIdDistractDastardosInit, entityStrategyPinataAnimalIdDistractDastardosTick, entityStrategyPinataAnimalIdDistractDastardosMessage, nullptr, entityStrategyPinataAnimalIdDistractDastardosExitInterrupted, "DistractDastardos", nullptr, 1, 0},
    {1213, 0.0f, entityStrategyPinataAnimalIdSpecialAbilityCanDo, entityStrategyPinataAnimalIdSpecialAbilityIntendToDo, entityStrategyPinataAnimalIdSpecialAbilityInit, entityStrategyPinataAnimalIdSpecialAbilityTick, entityStrategyPinataAnimalIdSpecialAbilityMessage, entityStrategyPinataAnimalIdSpecialAbilityRelease, entityStrategyPinataAnimalIdSpecialAbilityExitInterrupted, "SpecialAbility", nullptr, 1, 0},
    {1214, 0.0f, entityStrategyPinataAnimalIdSpecialAbilityAutoCanDo, entityStrategyPinataAnimalIdSpecialAbilityAutoIntendToDo, entityStrategyPinataAnimalIdSpecialAbilityAutoInit, entityStrategyPinataAnimalIdSpecialAbilityAutoTick, entityStrategyPinataAnimalIdSpecialAbilityAutoMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SpecialAbilityAuto", nullptr, 1, 0},
    {1106, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdGetRomanceSweetsInit, entityStrategyPinataAnimalIdGetRomanceSweetsTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GetRomanceSweets", nullptr, 1, 0},
    {1089, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdDragonLeaveGardenInit, entityStrategyPinataAnimalIdDragonLeaveGardenTick, entityStrategyPinataAnimalIdDragonLeaveGardenMessage, nullptr, entityStrategyPinataAnimalIdDistractDastardosExitInterrupted, "DragonLeaveGarden", nullptr, 1, 0},
    {1088, 0.0f, entityStrategyPinataAnimalIdDragonFightProfessorCanDo, AlwaysScore, entityStrategyPinataAnimalIdDragonFightProfessorInit, entityStrategyPinataAnimalIdDragonFightProfessorTick, entityStrategyPinataAnimalIdDragonFightProfessorMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DragonFightProfessor", nullptr, 1, 0},
    {1184, 0.0f, entityStrategyPinataAnimalIdReactToNearbyInterestCanDo, entityStrategyPinataAnimalIdReactToNearbyInterestIntendToDo, entityStrategyPinataAnimalIdReactToNearbyInterestInit, entityStrategyPinataAnimalIdReactToNearbyInterestTick, entityStrategyPinataAnimalIdReactToNearbyInterestMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ReactToNearbyInterest", nullptr, 1, 0},
    {1218, 0.0f, entityStrategyPinataAnimalIdSubGardenSelectBehaviourCanDo, AlwaysScore, entityStrategyPinataAnimalIdSubGardenSelectBehaviourInit, entityStrategyPinataAnimalIdSubGardenSelectBehaviourTick, nullptr, entityStrategyPinataAnimalIdSubGardenSelectBehaviourRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SubGardenSelectBehaviour", nullptr, 1, 0},
    {1192, 0.0f, entityStrategyPinataAnimalIdRoamSubGardenCanDo, AlwaysScore, entityStrategyPinataAnimalIdRoamSubGardenInit, entityStrategyPinataAnimalIdRoamSubGardenTick, entityStrategyPinataAnimalIdRoamSubGardenMessage, entityStrategyPinataAnimalIdRoamSubGardenRelease, entityStrategyPinataAnimalIdRoamSubGardenExitInterrupted, "RoamSubGarden", nullptr, 1, 0},
    {1103, 0.0f, entityStrategyPinataAnimalIdGetCaughtCanDo, AlwaysScore, entityStrategyPinataAnimalIdGetCaughtInit, entityStrategyPinataAnimalIdGetCaughtTick, entityStrategyPinataAnimalIdGetCaughtMessage, entityStrategyPinataAnimalIdGetCaughtRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GetCaught", nullptr, 1, 0},
    {1092, 0.0f, entityStrategyPinataAnimalIdEscapeCanDo, entityStrategyPinataAnimalIdEscapeIntendToDo, entityStrategyPinataAnimalIdEscapeInit, entityStrategyPinataAnimalIdEscapeTick, nullptr, entityStrategyPinataAnimalIdEscapeRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Escape", nullptr, 1, 0},
    {1064, 0.0f, entityStrategyPinataAnimalIdConfirmFightAudienceCanDo, entityStrategyPinataAnimalIdConfirmFightAudienceIntendToDo, nullptr, entityStrategyPinataAnimalIdConfirmFightAudienceTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ConfirmFightAudience", nullptr, 1, 0},
    {1223, 0.0f, entityStrategyPinataAnimalIdTrappedAttractCanDo, entityStrategyPinataAnimalIdTrappedAttractIntendToDo, entityStrategyPinataAnimalIdTrappedAttractInit, entityStrategyPinataAnimalIdTrappedAttractTick, entityStrategyPinataAnimalIdTrappedAttractMessage, entityStrategyPinataAnimalIdTrappedAttractRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "TrappedAttract", nullptr, 0, 1},
    {1212, 0.0f, entityStrategyPinataAnimalIdSleepCanDo, AlwaysScore, entityStrategyPinataAnimalIdSleepInit, entityStrategyPinataAnimalIdSleepTick, nullptr, entityStrategyPinataAnimalIdSleepRelease, entityStrategyPinataAnimalIdSleepExitInterrupted, "Sleep", nullptr, 1, 1},
    {1211, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdSickInit, entityStrategyPinataAnimalIdSickTick, entityStrategyPinataAnimalIdSickMessage, entityStrategyPinataAnimalIdSickRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Sick", nullptr, 1, 1},
    {1108, 0.0f, entityStrategyPinataAnimalIdGoHomeCanDo, entityStrategyPinataAnimalIdGoHomeIntendToDo, entityStrategyPinataAnimalIdGoHomeInit, entityStrategyPinataAnimalIdGoHomeTick, entityStrategyPinataAnimalIdGoHomeMessage, entityStrategyPinataAnimalIdGoHomeRelease, entityStrategyPinataAnimalIdGoHomeExitInterrupted, "GoHome", nullptr, 1, 1},
    {1052, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdApproachGardenInit, entityStrategyPinataAnimalIdApproachGardenTick, ApproachGardenMessage, entityStrategyPinataAnimalIdApproachGardenRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ApproachGarden", nullptr, 1, 1},
    {1091, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdEnterInit, entityStrategyPinataAnimalIdEnterTick, nullptr, entityStrategyPinataAnimalIdEnterRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Enter", nullptr, 1, 1},
    {1230, 0.0f, entityStrategyPinataAnimalIdVisitCanDo, entityStrategyPinataAnimalIdVisitIntendToDo, entityStrategyPinataAnimalIdVisitInit, entityStrategyPinataAnimalIdVisitTick, nullptr, entityStrategyPinataAnimalIdVisitRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Visit", nullptr, 1, 0},
    {1146, 0.0f, entityStrategyPinataAnimalIdNever, AlwaysScore, entityStrategyPinataAnimalIdWalkthroughStart, entityStrategyPinataAnimalIdPeekTick, nullptr, entityStrategyPinataAnimalIdPeekRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Peek", nullptr, 1, 0},
    {1234, 0.0f, entityStrategyPinataAnimalIdNever, AlwaysScore, entityStrategyPinataAnimalIdWalkthroughStart, entityStrategyPinataAnimalIdWalkthroughTick, nullptr, entityStrategyPinataAnimalIdPeekRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Walkthrough", nullptr, 1, 0},
    {1056, 0.0f, entityStrategyPinataAnimalIdBecomeResidentCanDo, AlwaysScore, entityStrategyPinataAnimalIdBecomeResidentInit, entityStrategyPinataAnimalIdBecomeResidentTick, entityStrategyPinataAnimalIdBecomeResidentMessage, entityStrategyPinataAnimalIdBecomeResidentRelease, entityStrategyPinataAnimalIdStandAndEnd, "BecomeResident", nullptr, 1, 0},
    {1093, 0.0f, entityStrategyPinataAnimalIdEvolveCanDo, AlwaysScore, entityStrategyPinataAnimalIdEvolveInit, entityStrategyPinataAnimalIdEvolveTick, entityStrategyPinataAnimalIdEvolveMessage, entityStrategyPinataAnimalIdEvolveRelease, entityStrategyPinataAnimalIdStandAndEnd, "Evolve", nullptr, 1, 0},
    {1096, 0.0f, entityStrategyPinataAnimalIdExitCanDo, entityStrategyPinataAnimalIdExitIntendToDo, entityStrategyPinataAnimalIdExitInit, entityStrategyPinataAnimalIdExitTick, nullptr, entityStrategyPinataAnimalIdExitRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Exit", nullptr, 1, 1},
    {1101, 0.0f, entityStrategyPinataAnimalIdFollowCanDo, AlwaysScore, entityStrategyPinataAnimalIdFollowInit, entityStrategyPinataAnimalIdFollowTick, nullptr, entityStrategyPinataAnimalIdFollowRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Follow", nullptr, 1, 0},
    {1129, 0.0f, entityStrategyPinataAnimalIdIMapSleepingGroundCanDo, AlwaysScore, entityStrategyPinataAnimalIdNapInit, entityStrategyPinataAnimalIdIMapSleepingGroundTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "IMapSleepingGround", nullptr, 1, 1},
    {1097, 0.0f, entityStrategyPinataAnimalIdFindPlayMateCanDo, entityStrategyPinataAnimalIdFindPlayMateIntendToDo, entityStrategyPinataAnimalIdFindPlayMateInit, entityStrategyPinataAnimalIdFindPlayMateTick, entityStrategyPinataAnimalIdFindPlayMateMessage, entityStrategyPinataAnimalIdFindPlayMateRelease, entityStrategyPinataAnimalIdFindPlayMateExitInterrupted, "FindPlayMate", nullptr, 1, 0},
    {1233, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdWalkFromEggInit, entityStrategyPinataAnimalIdWalkFromEggTick, nullptr, entityStrategyPinataAnimalIdWalkFromEggRelease, entityStrategyPinataAnimalIdWalkFromEggExitInterrupted, "WalkFromEgg", nullptr, 1, 0},
    {1119, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdHatchedCheerInit, entityStrategyPinataAnimalIdHatchedCheerTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "HatchedCheer", nullptr, 1, 0},
    {1051, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdAnimalHitIntendToDo, entityStrategyPinataAnimalIdAnimalHitInit, entityStrategyPinataAnimalIdAnimalHitTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "AnimalHit", nullptr, 1, 0},
    {1053, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdApproachRivalIntendToDo, entityStrategyPinataAnimalIdApproachRivalInit, entityStrategyPinataAnimalIdApproachRivalTick, entityStrategyPinataAnimalIdApproachRivalMessage, entityStrategyPinataAnimalIdApproachRivalRelease, entityStrategyPinataAnimalIdPestEatEggExitInterrupted, "ApproachRival", nullptr, 1, 0},
    {1083, 0.0f, entityStrategyPinataAnimalIdDirectedCanDo, AlwaysScore, entityStrategyPinataAnimalIdDirectedInit, entityStrategyPinataAnimalIdDirectedTick, nullptr, entityStrategyPinataAnimalIdDirectedRelease, entityStrategyPinataAnimalIdDirectedExitInterrupted, "Directed", nullptr, 1, 1},
    {1183, 0.0f, entityStrategyPinataAnimalIdRampageCanDo, AlwaysScore, entityStrategyPinataAnimalIdRampageInit, entityStrategyPinataAnimalIdRampageTick, entityStrategyPinataAnimalIdRampageMessage, RampageRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Rampage", nullptr, 1, 0},
    {1061, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdCheeredInit, entityStrategyPinataAnimalIdCheeredTick, nullptr, nullptr, entityStrategyPinataAnimalIdStandAndEnd, "Cheered", nullptr, 1, 1},
    {1086, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdDizziedInit, entityStrategyPinataAnimalIdDizziedTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Dizzied", nullptr, 1, 1},
    {1199, 0.0f, entityStrategyPinataAnimalIdScaredCanDo, AlwaysScore, entityStrategyPinataAnimalIdScaredInit, entityStrategyPinataAnimalIdScaredTick, nullptr, entityStrategyPinataAnimalIdScaredRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Scared", nullptr, 1, 1},
    {1182, 0.0f, entityStrategyPinataAnimalIdProtectBabyCanDo, entityStrategyPinataAnimalIdProtectBabyIntendToDo, entityStrategyPinataAnimalIdProtectBabyInit, entityStrategyPinataAnimalIdProtectBabyTick, nullptr, entityStrategyPinataAnimalIdProtectBabyRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ProtectBaby", nullptr, 1, 0},
    {1055, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdBabyTrappedIntendToDo, entityStrategyPinataAnimalIdBabyTrappedInit, entityStrategyPinataAnimalIdBabyTrappedTick, nullptr, nullptr, nullptr, "BabyTrapped", nullptr, 1, 0},
    {1125, 0.0f, entityStrategyPinataAnimalIdHuntCanDo, entityStrategyPinataAnimalIdHuntIntendToDo, entityStrategyPinataAnimalIdHuntInit, entityStrategyPinataAnimalIdHuntTick, entityStrategyPinataAnimalIdHuntMessage, entityStrategyPinataAnimalIdHuntRelease, entityStrategyPinataAnimalIdStandAndEnd, "Hunt", nullptr, 1, 0},
    {1112, 0.0f, entityStrategyPinataAnimalIdGoSwimmingCanDo, entityStrategyPinataAnimalIdGoSwimmingIntendToDo, entityStrategyPinataAnimalIdGoSwimmingInit, entityStrategyPinataAnimalIdGoSwimmingTick, nullptr, entityStrategyPinataAnimalIdGoSwimmingRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GoSwimming", nullptr, 1, 0},
    {1190, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdReturnFromPartyInit, entityStrategyPinataAnimalIdReturnFromPartyTick, nullptr, entityStrategyPinataAnimalIdReturnFromPartyRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ReturnFromParty", nullptr, 1, 1},
    {1191, 0.0f, entityStrategyPinataAnimalIdReturnToGardenCanDo, AlwaysScore, entityStrategyPinataAnimalIdReturnToGardenInit, entityStrategyPinataAnimalIdReturnToGardenTick, nullptr, entityStrategyPinataAnimalIdReturnToGardenRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ReturnToGarden", nullptr, 1, 1},
    {1145, 0.0f, entityStrategyPinataAnimalIdParentIsMatingCanDo, AlwaysScore, entityStrategyPinataAnimalIdParentIsMatingInit, entityStrategyPinataAnimalIdParentIsMatingTick, nullptr, entityStrategyPinataAnimalIdParentIsMatingRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ParentIsMating", nullptr, 1, 0},
    {1131, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdImmobilisedIntendToDo, entityStrategyPinataAnimalIdImmobilisedInit, entityStrategyPinataAnimalIdImmobilisedTick, entityStrategyPinataAnimalIdImmobilisedMessage, entityStrategyPinataAnimalIdImmobilisedRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Immobilised", nullptr, 1, 1},
    {1239, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdWretchedInit, entityStrategyPinataAnimalIdWretchedTick, nullptr, entityStrategyPinataAnimalIdWretchedRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Wretched", nullptr, 1, 1},
    {1060, 0.0f, entityStrategyPinataAnimalIdBurningCanDo, AlwaysScore, entityStrategyPinataAnimalIdBurningInit, entityStrategyPinataAnimalIdBurningTick, entityStrategyPinataAnimalIdBurningMessage, entityStrategyPinataAnimalIdBurningRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Burning", nullptr, 1, 1},
    {1227, 0.0f, entityStrategyPinataAnimalIdTurnSelfIntoCoinsCanDo, entityStrategyPinataAnimalIdTurnSelfIntoCoinsIntendToDo, entityStrategyPinataAnimalIdTurnSelfIntoCoinsInit, nullptr, entityStrategyPinataAnimalIdDragonFightProfessorMessage, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "TurnSelfIntoCoins", nullptr, 1, 0},
    {1094, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdExcludedSurfacePanicInit, entityStrategyPinataAnimalIdExcludedSurfacePanicTick, nullptr, entityStrategyPinataAnimalIdExcludedSurfacePanicRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ExcludedSurfacePanic", nullptr, 1, 1},
    {1067, 0.0f, entityStrategyPinataAnimalIdCoughUpSweetCanDo, AlwaysScore, entityStrategyPinataAnimalIdCrapSelfInit, entityStrategyPinataAnimalIdCrapSelfTick, entityStrategyPinataAnimalIdCrapSelfMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "CrapSelf", nullptr, 1, 0},
    {1142, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdPackInit, entityStrategyPinataAnimalIdPackTick, nullptr, ResetSubStateRelease, nullptr, "Pack", nullptr, 1, 0},
    {1228, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdUnpackInit, entityStrategyPinataAnimalIdUnpackTick, nullptr, UnpackRelease, nullptr, "Unpack", nullptr, 1, 0},
    {1057, 0.0f, entityStrategyPinataAnimalIdRestCanDo, AlwaysScore, entityStrategyPinataAnimalIdBeingDirectedToInit, entityStrategyPinataAnimalIdBeingDirectedToTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdStandAndEnd, "BeingDirectedTo", nullptr, 1, 1},
    {1098, 0.0f, entityStrategyPinataAnimalIdFlirtAloneCanDo, AlwaysScore, entityStrategyPinataAnimalIdFlirtAloneInit, entityStrategyPinataAnimalIdFlirtAloneTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdStandAndEnd, "FlirtAlone", nullptr, 1, 0},
    {1180, 0.0f, entityStrategyPinataAnimalIdPointToPointCanDo, entityStrategyPinataAnimalIdPointToPointIntendToDo, entityStrategyPinataAnimalIdPointToPointInit, nullptr, nullptr, entityStrategyPinataAnimalIdPointToPointRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PointToPoint", nullptr, 1, 1},
    {1134, 0.0f, entityStrategyPinataAnimalIdInvestigateCanDo, entityStrategyPinataAnimalIdInvestigateIntendToDo, entityStrategyPinataAnimalIdInvestigateInit, entityStrategyPinataAnimalIdInvestigateTick, entityStrategyPinataAnimalIdInvestigateMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Investigate", nullptr, 1, 0},
    {1113, 0.0f, entityStrategyPinataAnimalIdGroomCanDo, AlwaysScore, entityStrategyPinataAnimalIdGroomInit, entityStrategyPinataAnimalIdGroomTick, nullptr, entityStrategyPinataAnimalIdGroomRelease, entityStrategyPinataAnimalIdStandAndEnd, "Groom", nullptr, 1, 0},
    {1140, 0.0f, entityStrategyPinataAnimalIdNapCanDo, AlwaysScore, entityStrategyPinataAnimalIdNapInit, entityStrategyPinataAnimalIdNapTick, nullptr, entityStrategyPinataAnimalIdNapRelease, entityStrategyPinataAnimalIdStandAndEnd, "Nap", nullptr, 1, 0},
    {1095, 0.0f, entityStrategyPinataAnimalIdExerciseCanDo, entityStrategyPinataAnimalIdExerciseIntendToDo, entityStrategyPinataAnimalIdExerciseInit, entityStrategyPinataAnimalIdExerciseTick, entityStrategyPinataAnimalIdExerciseMessage, entityStrategyPinataAnimalIdExerciseRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Exercise", nullptr, 1, 0},
    {1189, 0.0f, entityStrategyPinataAnimalIdRestCanDo, AlwaysScore, entityStrategyPinataAnimalIdRestInit, entityStrategyPinataAnimalIdRestTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdStandAndEnd, "Rest", nullptr, 1, 1},
    {1116, 0.0f, entityStrategyPinataAnimalIdGuardEggCanDo, AlwaysScore, entityStrategyPinataAnimalIdGuardEggInit, entityStrategyPinataAnimalIdGuardEggTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GuardEgg", nullptr, 1, 0},
    {1133, 0.0f, entityStrategyPinataAnimalIdInvestigateCanDo, entityStrategyPinataAnimalIdInteractWithHelperIntendToDo, entityStrategyPinataAnimalIdInteractWithHelperInit, entityStrategyPinataAnimalIdInteractWithHelperTick, entityStrategyPinataAnimalIdInteractWithHelperMessage, nullptr, entityStrategyPinataAnimalIdInteractWithHelperExitInterrupted, "InteractWithHelper", nullptr, 1, 0},
    {1229, 0.0f, entityStrategyPinataAnimalIdUseToyPodCanDo, entityStrategyPinataAnimalIdUseToyPodIntendToDo, entityStrategyPinataAnimalIdUseToyPodInit, entityStrategyPinataAnimalIdUseToyPodTick, entityStrategyPinataAnimalIdUseToyPodMessage, entityStrategyPinataAnimalIdUseToyPodRelease, entityStrategyPinataAnimalIdUseToyPodExitInterrupted, "UseToyPod", nullptr, 1, 0},
    {1235, 0.0f, entityStrategyPinataAnimalIdWanderCanDo, entityStrategyPinataAnimalIdWanderIntendToDo, entityStrategyPinataAnimalIdWanderInit, entityStrategyPinataAnimalIdWanderTick, nullptr, entityStrategyPinataAnimalIdWanderRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Wander", nullptr, 1, 1},
    {1062, 0.0f, entityStrategyPinataAnimalIdClimbCanDo, entityStrategyPinataAnimalIdClimbIntendToDo, entityStrategyPinataAnimalIdClimbInit, entityStrategyPinataAnimalIdClimbTick, nullptr, entityStrategyPinataAnimalIdClimbRelease, entityStrategyPinataAnimalIdClimbExitInterrupted, "Climb", nullptr, 1, 0},
    {1100, 0.0f, entityStrategyPinataAnimalIdFlyToPerchCanDo, entityStrategyPinataAnimalIdFlyToPerchIntendToDo, entityStrategyPinataAnimalIdFlyToPerchInit, entityStrategyPinataAnimalIdFlyToPerchTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "FlyToPerch", nullptr, 1, 0},
    {1099, 0.0f, entityStrategyPinataAnimalIdFlyAroundCanDo, entityStrategyPinataAnimalIdFlyAroundIntendToDo, entityStrategyPinataAnimalIdFlyAroundInit, entityStrategyPinataAnimalIdFlyAroundTick, nullptr, entityStrategyPinataAnimalIdFlyAroundRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "FlyAround", nullptr, 1, 0},
    {1066, 0.0f, entityStrategyPinataAnimalIdCoughUpSweetCanDo, AlwaysScore, entityStrategyPinataAnimalIdCoughUpSweetInit, entityStrategyPinataAnimalIdCoughUpSweetTick, nullptr, nullptr, entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted, "CoughUpSweet", nullptr, 1, 1},
    {1153, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestBreakProduceIntendToDo, entityStrategyPinataAnimalIdPestBreakProduceInit, entityStrategyPinataAnimalIdPestBreakProduceTick, PestItemMessage, entityStrategyPinataAnimalIdPestBreakProduceRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestBreakProduce", nullptr, 1, 0},
    {1155, 0.0f, entityStrategyPinataAnimalIdPestCoughUpSmellyCanDo, AlwaysScore, entityStrategyPinataAnimalIdPestCoughUpSmellyInit, entityStrategyPinataAnimalIdCoughUpSweetTick, nullptr, entityStrategyPinataAnimalIdPestCoughUpSmellyRelease, entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted, "PestCoughUpSmelly", nullptr, 1, 0},
    {1156, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestDryUpPlantIntendToDo, entityStrategyPinataAnimalIdPestDryUpPlantInit, entityStrategyPinataAnimalIdPestDryUpPlantTick, PestItemMessage, entityStrategyPinataAnimalIdPestDryUpPlantRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestDryUpPlant", nullptr, 1, 0},
    {1161, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestFillInPondIntendToDo, entityStrategyPinataAnimalIdPestFillInPondInit, entityStrategyPinataAnimalIdPestFillInPondTick, nullptr, entityStrategyPinataAnimalIdPestFillInPondRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestFillInPond", nullptr, 1, 0},
    {1164, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestRemoveSurfaceIntendToDo, entityStrategyPinataAnimalIdPestRemoveSurfaceInit, entityStrategyPinataAnimalIdPestRemoveSurfaceTick, nullptr, entityStrategyPinataAnimalIdPestRemoveSurfaceRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestRemoveSurface", nullptr, 1, 0},
    {1166, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestRotFruitVegIntendToDo, entityStrategyPinataAnimalIdPestRotFruitVegInit, entityStrategyPinataAnimalIdPestRotFruitVegTick, PestItemMessage, entityStrategyPinataAnimalIdPestDryUpPlantRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestRotFruitVeg", nullptr, 1, 0},
    {1236, 0.0f, entityStrategyPinataAnimalIdWaterCanDo, entityStrategyPinataAnimalIdWaterIntendToDo, entityStrategyPinataAnimalIdWaterInit, entityStrategyPinataAnimalIdWaterTick, entityStrategyPinataAnimalIdWaterMessage, entityStrategyPinataAnimalIdWaterRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Water", nullptr, 0, 1},
    {1102, 0.0f, entityStrategyPinataAnimalIdGatherCanDo, entityStrategyPinataAnimalIdGatherIntendToDo, entityStrategyPinataAnimalIdGatherInit, entityStrategyPinataAnimalIdGatherTick, nullptr, nullptr, entityStrategyPinataAnimalIdStandAndEnd, "Gather", nullptr, 0, 1},
    {1173, 0.0f, entityStrategyPinataAnimalIdPlantSeedCanDo, entityStrategyPinataAnimalIdPlantSeedIntendToDo, entityStrategyPinataAnimalIdPlantSeedInit, entityStrategyPinataAnimalIdPlantSeedTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PlantSeed", nullptr, 0, 1},
    {1210, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdSellSomethingInit, entityStrategyPinataAnimalIdSellSomethingTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SellSomething", nullptr, 0, 1},
    {1059, 0.0f, entityStrategyPinataAnimalIdBuildCanDo, entityStrategyPinataAnimalIdBuildIntendToDo, entityStrategyPinataAnimalIdBuildInit, entityStrategyPinataAnimalIdBuildTick, entityStrategyPinataAnimalIdBuildMessage, entityStrategyPinataAnimalIdBuildRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Build", nullptr, 0, 1},
    {1220, 0.0f, entityStrategyPinataAnimalIdTinkerCanDo, entityStrategyPinataAnimalIdTinkerIntendToDo, entityStrategyPinataAnimalIdTinkerInit, entityStrategyPinataAnimalIdTinkerTick, entityStrategyPinataAnimalIdTinkerMessage, entityStrategyPinataAnimalIdTinkerRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Tinker", nullptr, 0, 1},
    {1138, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdMineIntendToDo, entityStrategyPinataAnimalIdMineInit, entityStrategyPinataAnimalIdMineTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Mine", nullptr, 0, 1},
    {1087, 0.0f, entityStrategyPinataAnimalIdDoctorCalloutCanDo, entityStrategyPinataAnimalIdDoctorCalloutIntendToDo, entityStrategyPinataAnimalIdDoctorCalloutInit, entityStrategyPinataAnimalIdDoctorCalloutTick, entityStrategyPinataAnimalIdDoctorCalloutMessage, entityStrategyPinataAnimalIdDoctorCalloutRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DoctorCallout", nullptr, 0, 1},
    {1219, 0.0f, entityStrategyPinataAnimalIdTalkToPlayerCanDo, AlwaysScore, entityStrategyPinataAnimalIdTalkToPlayerInit, entityStrategyPinataAnimalIdTalkToPlayerTick, entityStrategyPinataAnimalIdTalkToPlayerMessage, entityStrategyPinataAnimalIdTalkToPlayerRelease, entityStrategyPinataAnimalIdTalkToPlayerExitInterrupted, "TalkToPlayer", nullptr, 0, 1},
    {1200, 60.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "SeedLawnBorder", nullptr, 0, 1},
    {1237, 60.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "WaterLawnBorder", nullptr, 0, 1},
    {1143, 60.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "PaintFrontDoor", nullptr, 0, 1},
    {1172, 60.0f, entityStrategyPinataAnimalIdPlantFlowersDastardosGardenCanDo, AlwaysScore, entityStrategyPinataAnimalIdPlantFlowersDastardosGardenInit, entityStrategyPinataAnimalIdPlantFlowersDastardosGardenTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PlantFlowersDastardosGarden", nullptr, 0, 1},
    {1135, 60.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "LeaveGiftForSeedos", nullptr, 0, 1},
    {1111, 60.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "GoShopping", nullptr, 0, 1},
    {1118, 60.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, nullptr, nullptr, nullptr, nullptr, nullptr, "HarvestVegetables", nullptr, 0, 1},
    {1082, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdDedosCryInit, entityStrategyPinataAnimalIdDedosCryTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DedosCry", nullptr, 0, 1},
    {1120, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdHelperEnterGardenInit, entityStrategyPinataAnimalIdHelperEnterGardenTick, entityStrategyPinataAnimalIdHelperEnterGardenMessage, entityStrategyPinataAnimalIdHelperEnterGardenRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "HelperEnterGarden", nullptr, 0, 1},
    {1121, 0.0f, entityStrategyPinataAnimalIdHelperGivePropCanDo, AlwaysScore, entityStrategyPinataAnimalIdHelperGivePropInit, entityStrategyPinataAnimalIdHelperGivePropTick, nullptr, entityStrategyPinataAnimalIdHelperGivePropRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "HelperGiveProp", nullptr, 0, 1},
    {1179, 0.0f, entityStrategyPinataAnimalIdPointToAlertCanDo, AlwaysScore, entityStrategyPinataAnimalIdPointToAlertInit, entityStrategyPinataAnimalIdPointToAlertTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PointToAlert", nullptr, 0, 1},
    {1232, 0.0f, entityStrategyPinataAnimalIdWaitForInterruptCanDo, AlwaysScore, entityStrategyPinataAnimalIdWaitForInterruptInit, nullptr, nullptr, nullptr, nullptr, "WaitForInterrupt", nullptr, 0, 1},
    {1201, 0.0f, SeedosCanDo, AlwaysScore, entityStrategyPinataAnimalIdSeedosAfterTalkInit, entityStrategyPinataAnimalIdSeedosAfterTalkTick, entityStrategyPinataAnimalIdSeedosAfterTalkMessage, entityStrategyPinataAnimalIdSeedosAfterTalkRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosAfterTalk", nullptr, 0, 1},
    {1202, 0.0f, entityStrategyPinataAnimalIdSeedosAtHomeCanDo, AlwaysScore, entityStrategyPinataAnimalIdSeedosAtHomeInit, entityStrategyPinataAnimalIdSeedosAtHomeTick, nullptr, HomeFoodSourceRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosAtHome", nullptr, 0, 1},
    {1203, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdSeedosHitInit, entityStrategyPinataAnimalIdSeedosHitTick, nullptr, entityStrategyPinataAnimalIdSeedosHitRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosHit", nullptr, 0, 1},
    {1204, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdSeedosInspectPlantsInit, entityStrategyPinataAnimalIdSeedosInspectPlantsTick, entityStrategyPinataAnimalIdSeedosInspectPlantsMessage, entityStrategyPinataAnimalIdSeedosInspectPlantsRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosInspectPlants", nullptr, 0, 1},
    {1205, 0.0f, SeedosCanDo, AlwaysScore, entityStrategyPinataAnimalIdSeedosLookForSeedsInit, entityStrategyPinataAnimalIdSeedosLookForSeedsTick, nullptr, entityStrategyPinataAnimalIdSeedosLookForSeedsRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosLookForSeeds", nullptr, 0, 1},
    {1206, 0.0f, NotJustForFunCanDo, AlwaysScore, entityStrategyPinataAnimalIdSeedosThrowIntoGardenInit, entityStrategyPinataAnimalIdSeedosThrowIntoGardenTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosThrowIntoGarden", nullptr, 0, 1},
    {1207, 0.0f, NotJustForFunCanDo, AlwaysScore, entityStrategyPinataAnimalIdSeedosThrowWeedsInit, entityStrategyPinataAnimalIdSeedosThrowWeedsTick, nullptr, SeedosThrowWeedsRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosThrowWeeds", nullptr, 0, 1},
    {1208, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkInit, entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosWaitForPlayerTalk", nullptr, 0, 1},
    {1209, 0.0f, entityStrategyPinataAnimalIdSeedosWarpToPerimeterCanDo, AlwaysScore, entityStrategyPinataAnimalIdSeedosWarpToPerimeterInit, entityStrategyPinataAnimalIdSeedosWarpToPerimeterTick, entityStrategyPinataAnimalIdSeedosWarpToPerimeterMessage, entityStrategyPinataAnimalIdSeedosWarpToPerimeterRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "SeedosWarpToPerimeter", nullptr, 0, 1},
    {1216, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdStorkAtHomeInit, entityStrategyPinataAnimalIdStorkAtHomeTick, nullptr, HomeFoodSourceRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "StorkAtHome", nullptr, 0, 1},
    {1217, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdStorkDeliverEggIntendToDo, entityStrategyPinataAnimalIdStorkDeliverEggInit, entityStrategyPinataAnimalIdStorkDeliverEggTick, entityStrategyPinataAnimalIdStorkDeliverEggMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "StorkDeliverEgg", nullptr, 0, 1},
    {1185, 0.0f, TagClassTwoCanDo, AlwaysScore, entityStrategyPinataAnimalIdReactToSpadeHitInit, entityStrategyPinataAnimalIdReactToSpadeHitTick, entityStrategyPinataAnimalIdReactToSpadeHitMessage, entityStrategyPinataAnimalIdReactToSpadeHitRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ReactToSpadeHit", nullptr, 0, 1},
    {1186, 0.0f, entityStrategyPinataAnimalIdReactToWateringCanCanDo, AlwaysScore, entityStrategyPinataAnimalIdReactToWateringCanInit, entityStrategyPinataAnimalIdReactToWateringCanTick, entityStrategyPinataAnimalIdReactToWateringCanMessage, entityStrategyPinataAnimalIdReactToWateringCanRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "ReactToWateringCan", nullptr, 0, 1},
    {1224, 0.0f, entityStrategyPinataAnimalIdTrappedBreakoutCanDo, AlwaysScore, entityStrategyPinataAnimalIdTrappedBreakoutInit, entityStrategyPinataAnimalIdTrappedBreakoutTick, entityStrategyPinataAnimalIdTrappedBreakoutMessage, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "TrappedBreakout", nullptr, 0, 1},
    {1065, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdConjureAlertInit, nullptr, nullptr, nullptr, nullptr, "ConjureAlert", nullptr, 0, 1},
    {1238, 0.0f, entityStrategyPinataAnimalIdWeedCanDo, entityStrategyPinataAnimalIdWeedIntendToDo, entityStrategyPinataAnimalIdWeedInit, entityStrategyPinataAnimalIdWeedTick, entityStrategyPinataAnimalIdWeedMessage, entityStrategyPinataAnimalIdWeedRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Weed", nullptr, 0, 1},
    {1117, 0.0f, entityStrategyPinataAnimalIdHarvestCanDo, entityStrategyPinataAnimalIdHarvestIntendToDo, entityStrategyPinataAnimalIdHarvestInit, entityStrategyPinataAnimalIdHarvestTick, entityStrategyPinataAnimalIdHarvestMessage, entityStrategyPinataAnimalIdHarvestRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Harvest", nullptr, 0, 1},
    {1115, 0.0f, entityStrategyPinataAnimalIdGuardCanDo, entityStrategyPinataAnimalIdGuardIntendToDo, entityStrategyPinataAnimalIdGuardInit, entityStrategyPinataAnimalIdGuardTick, entityStrategyPinataAnimalIdGuardMessage, entityStrategyPinataAnimalIdGuardRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Guard", nullptr, 0, 1},
    {1225, 0.0f, entityStrategyPinataAnimalIdTrappedByGateCanDo, AlwaysScore, entityStrategyPinataAnimalIdTrappedByGateInit, entityStrategyPinataAnimalIdTrappedByGateTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "TrappedByGate", nullptr, 0, 1},
    {1122, 0.0f, entityStrategyPinataAnimalIdHelperInteractWithAnimalCanDo, AlwaysScore, entityStrategyPinataAnimalIdHelperInteractWithAnimalInit, entityStrategyPinataAnimalIdHelperInteractWithAnimalTick, entityStrategyPinataAnimalIdHelperInteractWithAnimalMessage, nullptr, entityStrategyPinataAnimalIdHelperInteractWithAnimalExitInterrupted, "HelperInteractWithAnimal", nullptr, 0, 1},
    {1063, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdCollectCoinsInit, entityStrategyPinataAnimalIdCollectCoinsTick, entityStrategyPinataAnimalIdCollectCoinsMessage, entityStrategyPinataAnimalIdCollectCoinsRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "CollectCoins", nullptr, 0, 1},
    {1226, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsIntendToDo, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsInit, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsTick, entityStrategyPinataAnimalIdTurnAnimalIntoCoinsMessage, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "TurnAnimalIntoCoins", nullptr, 0, 1},
    {1193, 0.0f, entityStrategyPinataAnimalIdRuffianFreeHelperCanDo, entityStrategyPinataAnimalIdRuffianFreeHelperIntendToDo, entityStrategyPinataAnimalIdRuffianFreeHelperInit, entityStrategyPinataAnimalIdRuffianFreeHelperTick, nullptr, entityStrategyPinataAnimalIdRuffianFreeHelperRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "RuffianFreeHelper", nullptr, 0, 1},
    {1195, 0.0f, entityStrategyPinataAnimalIdRuffianPickFightCanDo, entityStrategyPinataAnimalIdRuffianPickFightIntendToDo, entityStrategyPinataAnimalIdRuffianPickFightInit, entityStrategyPinataAnimalIdRuffianPickFightTick, entityStrategyPinataAnimalIdRuffianPickFightMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "RuffianPickFight", nullptr, 0, 1},
    {1196, 0.0f, entityStrategyPinataAnimalIdNever, AlwaysScore, StartSubStateInit, nullptr, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "RuffianPoison", nullptr, 0, 1},
    {1197, 0.0f, entityStrategyPinataAnimalIdRuffianStealCanDo, entityStrategyPinataAnimalIdRuffianStealIntendToDo, entityStrategyPinataAnimalIdRuffianStealInit, entityStrategyPinataAnimalIdRuffianStealTick, entityStrategyPinataAnimalIdRuffianStealMessage, entityStrategyPinataAnimalIdRuffianStealRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "RuffianSteal", nullptr, 0, 1},
    {1198, 0.0f, entityStrategyPinataAnimalIdRuffianVandaliseCanDo, entityStrategyPinataAnimalIdRuffianVandaliseIntendToDo, entityStrategyPinataAnimalIdRuffianVandaliseInit, entityStrategyPinataAnimalIdRuffianVandaliseTick, entityStrategyPinataAnimalIdRuffianVandaliseMessage, entityStrategyPinataAnimalIdRuffianVandaliseRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "RuffianVandalise", nullptr, 0, 1},
    {1194, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdRuffianParalysedInit, entityStrategyPinataAnimalIdRuffianParalysedTick, entityStrategyPinataAnimalIdRuffianParalysedMessage, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "RuffianParalysed", nullptr, 0, 1},
    {1068, 0.0f, entityStrategyPinataAnimalIdDastardosApproachSickAnimalCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosApproachSickAnimalInit, entityStrategyPinataAnimalIdDastardosApproachSickAnimalTick, DastardosStuckMessage, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosApproachSickAnimal", nullptr, 0, 1},
    {1069, 0.0f, entityStrategyPinataAnimalIdDastardosAtHomeCanDo, AlwaysScore, nullptr, nullptr, entityStrategyPinataAnimalIdReconstructingMessage, entityStrategyPinataAnimalIdDastardosAtHomeRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosAtHome", nullptr, 0, 1},
    {1070, 0.0f, entityStrategyPinataAnimalIdDastardosCollectSickAnimalCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosCollectSickAnimalInit, entityStrategyPinataAnimalIdDastardosCollectSickAnimalTick, entityStrategyPinataAnimalIdDastardosCollectSickAnimalMessage, entityStrategyPinataAnimalIdDastardosCollectSickAnimalRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosCollectSickAnimal", nullptr, 0, 1},
    {1071, 0.0f, entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansCanDo, AlwaysScore, StartSubStateInit, entityStrategyPinataAnimalIdDastardosGiveOrdersToRuffiansTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosGiveOrdersToRuffians", nullptr, 0, 1},
    {1072, 0.0f, entityStrategyPinataAnimalIdDastardosInteruptedCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosInteruptedInit, entityStrategyPinataAnimalIdDastardosInteruptedTick, entityStrategyPinataAnimalIdDastardosInteruptedMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosInterupted", nullptr, 0, 1},
    {1074, 0.0f, entityStrategyPinataAnimalIdNever, AlwaysScore, entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenInit, entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosKillPlantsInDedosGarden", nullptr, 0, 1},
    {1073, 0.0f, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenInit, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosKillPlantsInDastardosGarden", nullptr, 0, 1},
    {1075, 0.0f, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorInit, entityStrategyPinataAnimalIdDastardosRemovePaintFromDoorTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosRemovePaintFromDoor", nullptr, 0, 1},
    {1076, 0.0f, entityStrategyPinataAnimalIdDastardosReturnHomeCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosReturnHomeInit, entityStrategyPinataAnimalIdDastardosReturnHomeTick, DastardosStuckMessage, entityStrategyPinataAnimalIdDastardosReturnHomeRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosReturnHome", nullptr, 0, 1},
    {1077, 0.0f, entityStrategyPinataAnimalIdDastardosRewardPestsCanDo, entityStrategyPinataAnimalIdDastardosRewardPestsIntendToDo, entityStrategyPinataAnimalIdDastardosRewardPestsInit, entityStrategyPinataAnimalIdDastardosRewardPestsTick, entityStrategyPinataAnimalIdDastardosRewardPestsMessage, entityStrategyPinataAnimalIdDastardosRewardPestsRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosRewardPests", nullptr, 0, 1},
    {1078, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdDastardosTalkToRuffiansInit, entityStrategyPinataAnimalIdDastardosTalkToRuffiansTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosTalkToRuffians", nullptr, 0, 1},
    {1079, 0.0f, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdNever, entityStrategyPinataAnimalIdDastardosTrickSeedosInit, entityStrategyPinataAnimalIdDastardosTrickSeedosTick, nullptr, entityStrategyPinataAnimalIdDastardosTrickSeedosRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosTrickSeedos", nullptr, 0, 1},
    {1080, 0.0f, entityStrategyPinataAnimalIdDastardosVisitGraveCanDo, AlwaysScore, entityStrategyPinataAnimalIdDastardosVisitGraveInit, entityStrategyPinataAnimalIdDastardosVisitGraveTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosVisitGrave", nullptr, 0, 1},
    {1081, 0.0f, AlwaysScore, AlwaysScore, entityStrategyPinataAnimalIdDastardosWalkThroughObstacleInit, entityStrategyPinataAnimalIdDastardosWalkThroughObstacleTick, nullptr, entityStrategyPinataAnimalIdDastardosWalkThroughObstacleRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "DastardosWalkThroughObstacle", nullptr, 0, 1},
    {1058, 0.0f, TagClassTwoCanDo, AlwaysScore, entityStrategyPinataAnimalIdBeingGivenMoneyInit, entityStrategyPinataAnimalIdBeingGivenMoneyTick, entityStrategyPinataAnimalIdBeingGivenMoneyMessage, entityStrategyPinataAnimalIdBeingGivenMoneyRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "BeingGivenMoney", nullptr, 0, 1},
    {1132, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdInplayerFocusIntendToDo, entityStrategyPinataAnimalIdInplayerFocusInit, entityStrategyPinataAnimalIdInplayerFocusTick, entityStrategyPinataAnimalIdInplayerFocusMessage, ResetSubStateRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "InplayerFocus", nullptr, 1, 1},
};

// The strategies of the point to point selector (82BD26A0).
entityStrategyPinataSelectorEntry_s kPointToPointEntries[] = {
    {1235, 0.0f, entityStrategyPinataAnimalIdWanderCanDo, entityStrategyPinataAnimalIdWanderIntendToDo, entityStrategyPinataAnimalIdWanderInit, entityStrategyPinataAnimalIdWanderTick, nullptr, entityStrategyPinataAnimalIdWanderRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Wander", nullptr, 1, 1},
    {1062, 0.0f, entityStrategyPinataAnimalIdClimbCanDo, entityStrategyPinataAnimalIdClimbIntendToDo, entityStrategyPinataAnimalIdClimbInit, entityStrategyPinataAnimalIdClimbTick, nullptr, entityStrategyPinataAnimalIdClimbRelease, entityStrategyPinataAnimalIdClimbExitInterrupted, "Climb", nullptr, 1, 0},
    {1100, 0.0f, entityStrategyPinataAnimalIdFlyToPerchCanDo, entityStrategyPinataAnimalIdFlyToPerchIntendToDo, entityStrategyPinataAnimalIdFlyToPerchInit, entityStrategyPinataAnimalIdFlyToPerchTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "FlyToPerch", nullptr, 1, 0},
    {1099, 0.0f, entityStrategyPinataAnimalIdFlyAroundCanDo, entityStrategyPinataAnimalIdFlyAroundIntendToDo, entityStrategyPinataAnimalIdFlyAroundInit, entityStrategyPinataAnimalIdFlyAroundTick, nullptr, entityStrategyPinataAnimalIdFlyAroundRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "FlyAround", nullptr, 1, 0},
};

// The strategies of the recreation selector (82BD18B8).
entityStrategyPinataSelectorEntry_s kRecreationEntries[] = {
    {1098, 0.0f, entityStrategyPinataAnimalIdFlirtAloneCanDo, AlwaysScore, entityStrategyPinataAnimalIdFlirtAloneInit, entityStrategyPinataAnimalIdFlirtAloneTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdStandAndEnd, "FlirtAlone", nullptr, 1, 0},
    {1180, 0.0f, entityStrategyPinataAnimalIdPointToPointCanDo, entityStrategyPinataAnimalIdPointToPointIntendToDo, entityStrategyPinataAnimalIdPointToPointInit, nullptr, nullptr, entityStrategyPinataAnimalIdPointToPointRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "PointToPoint", nullptr, 1, 1},
    {1134, 0.0f, entityStrategyPinataAnimalIdInvestigateCanDo, entityStrategyPinataAnimalIdInvestigateIntendToDo, entityStrategyPinataAnimalIdInvestigateInit, entityStrategyPinataAnimalIdInvestigateTick, entityStrategyPinataAnimalIdInvestigateMessage, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Investigate", nullptr, 1, 0},
    {1113, 0.0f, entityStrategyPinataAnimalIdGroomCanDo, AlwaysScore, entityStrategyPinataAnimalIdGroomInit, entityStrategyPinataAnimalIdGroomTick, nullptr, entityStrategyPinataAnimalIdGroomRelease, entityStrategyPinataAnimalIdStandAndEnd, "Groom", nullptr, 1, 0},
    {1140, 0.0f, entityStrategyPinataAnimalIdNapCanDo, AlwaysScore, entityStrategyPinataAnimalIdNapInit, entityStrategyPinataAnimalIdNapTick, nullptr, entityStrategyPinataAnimalIdNapRelease, entityStrategyPinataAnimalIdStandAndEnd, "Nap", nullptr, 1, 0},
    {1095, 0.0f, entityStrategyPinataAnimalIdExerciseCanDo, entityStrategyPinataAnimalIdExerciseIntendToDo, entityStrategyPinataAnimalIdExerciseInit, entityStrategyPinataAnimalIdExerciseTick, entityStrategyPinataAnimalIdExerciseMessage, entityStrategyPinataAnimalIdExerciseRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "Exercise", nullptr, 1, 0},
    {1189, 0.0f, entityStrategyPinataAnimalIdRestCanDo, AlwaysScore, entityStrategyPinataAnimalIdRestInit, entityStrategyPinataAnimalIdRestTick, nullptr, ResetSubStateRelease, entityStrategyPinataAnimalIdStandAndEnd, "Rest", nullptr, 1, 1},
    {1116, 0.0f, entityStrategyPinataAnimalIdGuardEggCanDo, AlwaysScore, entityStrategyPinataAnimalIdGuardEggInit, entityStrategyPinataAnimalIdGuardEggTick, nullptr, nullptr, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GuardEgg", nullptr, 1, 0},
    {1133, 0.0f, entityStrategyPinataAnimalIdInvestigateCanDo, entityStrategyPinataAnimalIdInteractWithHelperIntendToDo, entityStrategyPinataAnimalIdInteractWithHelperInit, entityStrategyPinataAnimalIdInteractWithHelperTick, entityStrategyPinataAnimalIdInteractWithHelperMessage, nullptr, entityStrategyPinataAnimalIdInteractWithHelperExitInterrupted, "InteractWithHelper", nullptr, 1, 0},
    {1229, 0.0f, entityStrategyPinataAnimalIdUseToyPodCanDo, entityStrategyPinataAnimalIdUseToyPodIntendToDo, entityStrategyPinataAnimalIdUseToyPodInit, entityStrategyPinataAnimalIdUseToyPodTick, entityStrategyPinataAnimalIdUseToyPodMessage, entityStrategyPinataAnimalIdUseToyPodRelease, entityStrategyPinataAnimalIdUseToyPodExitInterrupted, "UseToyPod", nullptr, 1, 0},
};

// The strategies of the pest selector (82BD3088).
entityStrategyPinataSelectorEntry_s kPestEntries[] = {
    {1066, 0.0f, entityStrategyPinataAnimalIdCoughUpSweetCanDo, AlwaysScore, entityStrategyPinataAnimalIdCoughUpSweetInit, entityStrategyPinataAnimalIdCoughUpSweetTick, nullptr, nullptr, entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted, "CoughUpSweet", nullptr, 1, 1},
    {1153, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestBreakProduceIntendToDo, entityStrategyPinataAnimalIdPestBreakProduceInit, entityStrategyPinataAnimalIdPestBreakProduceTick, PestItemMessage, entityStrategyPinataAnimalIdPestBreakProduceRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestBreakProduce", nullptr, 1, 0},
    {1155, 0.0f, entityStrategyPinataAnimalIdPestCoughUpSmellyCanDo, AlwaysScore, entityStrategyPinataAnimalIdPestCoughUpSmellyInit, entityStrategyPinataAnimalIdCoughUpSweetTick, nullptr, entityStrategyPinataAnimalIdPestCoughUpSmellyRelease, entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted, "PestCoughUpSmelly", nullptr, 1, 0},
    {1156, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestDryUpPlantIntendToDo, entityStrategyPinataAnimalIdPestDryUpPlantInit, entityStrategyPinataAnimalIdPestDryUpPlantTick, PestItemMessage, entityStrategyPinataAnimalIdPestDryUpPlantRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestDryUpPlant", nullptr, 1, 0},
    {1161, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestFillInPondIntendToDo, entityStrategyPinataAnimalIdPestFillInPondInit, entityStrategyPinataAnimalIdPestFillInPondTick, nullptr, entityStrategyPinataAnimalIdPestFillInPondRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestFillInPond", nullptr, 1, 0},
    {1164, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestRemoveSurfaceIntendToDo, entityStrategyPinataAnimalIdPestRemoveSurfaceInit, entityStrategyPinataAnimalIdPestRemoveSurfaceTick, nullptr, entityStrategyPinataAnimalIdPestRemoveSurfaceRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestRemoveSurface", nullptr, 1, 0},
    {1166, 0.0f, entityStrategyPinataAnimalIdPestTrampleCanDo, entityStrategyPinataAnimalIdPestRotFruitVegIntendToDo, entityStrategyPinataAnimalIdPestRotFruitVegInit, entityStrategyPinataAnimalIdPestRotFruitVegTick, PestItemMessage, entityStrategyPinataAnimalIdPestDryUpPlantRelease, entityStrategyPinataAnimalIdPestFillInPondExitInterrupted, "PestRotFruitVeg", nullptr, 1, 0},
};

// The strategies of the sub garden selector (82BC0EF0).
entityStrategyPinataSelectorEntry_s kSubGardenEntries[] = {
    {1192, 0.0f, entityStrategyPinataAnimalIdRoamSubGardenCanDo, AlwaysScore, entityStrategyPinataAnimalIdRoamSubGardenInit, entityStrategyPinataAnimalIdRoamSubGardenTick, entityStrategyPinataAnimalIdRoamSubGardenMessage, entityStrategyPinataAnimalIdRoamSubGardenRelease, entityStrategyPinataAnimalIdRoamSubGardenExitInterrupted, "RoamSubGarden", nullptr, 1, 0},
    {1103, 0.0f, entityStrategyPinataAnimalIdGetCaughtCanDo, AlwaysScore, entityStrategyPinataAnimalIdGetCaughtInit, entityStrategyPinataAnimalIdGetCaughtTick, entityStrategyPinataAnimalIdGetCaughtMessage, entityStrategyPinataAnimalIdGetCaughtRelease, entityStrategyPinataAnimalIdGetCaughtExitInterrupted, "GetCaught", nullptr, 1, 0},
};

// The strategies of the play selector (82BD2C30).
entityStrategyPinataSelectorEntry_s kPlayEntries[] = {
    {1175, 0.0f, entityStrategyPinataAnimalIdPlayFightCanDo, entityStrategyPinataAnimalIdPlayCopycatIntendToDo, entityStrategyPinataAnimalIdPlayFightInit, entityStrategyPinataAnimalIdPlayFightTick, entityStrategyPinataAnimalIdPlayFightMessage, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayFight", nullptr, 1, 0},
    {1174, 0.0f, entityStrategyPinataAnimalIdPlayCopycatCanDo, entityStrategyPinataAnimalIdPlayCopycatIntendToDo, entityStrategyPinataAnimalIdPlayCopycatInit, entityStrategyPinataAnimalIdPlayCopycatTick, entityStrategyPinataAnimalIdPlayCopycatMessage, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayCopycat", nullptr, 1, 0},
    {1177, 0.0f, AlwaysScore, entityStrategyPinataAnimalIdPlayCopycatCanDo, entityStrategyPinataAnimalIdPlayLeadTheWayInit, entityStrategyPinataAnimalIdPlayLeadTheWayTick, entityStrategyPinataAnimalIdPlayLeadTheWayMessage, entityStrategyPinataAnimalIdPlayFollowLeaderRelease, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted, "PlayLeadTheWay", nullptr, 1, 0},
};

// The static runtime records (83DBE25C to 83DBE270): how many selectors are built on each table.
entityStrategyPinataSelectorStatic_s g_statics[6];

}  // namespace

entityStrategyPinataSelectorEntry_s* entityStrategyPinataAnimalTableEntries(entityStrategyPinataAnimalTableId_e table) {
  entityStrategyPinataSelectorEntry_s* const tables[] = {kMainEntries, kPointToPointEntries, kRecreationEntries, kPestEntries, kSubGardenEntries, kPlayEntries};
  return tables[table];
}

entityStrategyPinataSelectorStatic_s* entityStrategyPinataAnimalTableStatic(entityStrategyPinataAnimalTableId_e table) {
  return &g_statics[table];
}

}  // namespace detip::native::entity
