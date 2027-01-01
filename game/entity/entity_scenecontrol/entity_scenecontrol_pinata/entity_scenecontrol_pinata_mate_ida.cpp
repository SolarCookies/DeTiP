// entity_scenecontrol_pinata_mate_ida, native: the mate controller told how the mini game ended (retail 0x823EC280)
// and its mode change, the romance's steps (retail 0x823EA6B8). Neither was decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate.cpp, so both are converted
// straight from the IDB.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_ida.h"

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/cheats/cheats_garden.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_support.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/stats/stats.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_rnd.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The pulse of an actor's float icons once it may be interacted with again (0x821611C4).
constexpr float kNoInteractionPulse = std::bit_cast<float>(0xC0133333u);  // -2.3

// The mode the mini game is played in, and the modes its end goes to: won and lost.
constexpr uint32_t kModeMinigame = 14;
constexpr uint32_t kModeMinigameWon = 8;
constexpr uint32_t kModeMinigameLost = 7;

constexpr uint32_t kActors = 2;

// The music let go once the mini game is over: the main tune's flirt tune and its stream, then the playing tune's
// ambient stream (the pushed tune, else the main one).
void ReleaseMusicStreams() {
  audio::audioMusicPlayer_s* const base = audio::audioGetMusicPlayer();
  const int32_t flirtStream = audio::audioMusicPlayerGetFlirtStream(base);
  *audio::audioMusicPlayerGetFlirtIsSceneIndependent(base) = 0;
  if (flirtStream != -1) {
    *audio::audioMusicPlayerGetStreamKeepThroughSceneChange(base, flirtStream) = 0;
  }
  audio::audioMusicPlayer_s* tune = audio::audioGetMusicPlayerPushed();
  if (tune == nullptr) {
    tune = audio::audioGetMusicPlayer();
    if (tune == nullptr) {
      return;
    }
  }
  const int32_t ambientStream = audio::audioMusicPlayerGetAmbientStream(tune);
  if (ambientStream != -1) {
    *audio::audioMusicPlayerGetStreamKeepThroughSceneChange(tune, ambientStream) = 0;
  }
}

// An actor made one that may be interacted with again: its float icons' pulse stopped, the flag set and sent to the
// other boxes unless this box is a client in a running session.
void AllowInteraction(avatar::avatarInst_s* actor) {
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  if (juice->floaticons.pulseActive != 0) {
    juice->floaticons.pulseSpeed = kNoInteractionPulse;
    juice->floaticons.pulseActive = 0;
    juice->floaticons.fadesHaveCompleted = 0;
  }
  juice->interactionPossible = 1;
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1, juice->floaticons.pulseActive);
  }
}

}  // namespace

// entitySceneControlPinataMateHandleMinigameResult(inst, success, a, b, c): the mini game's outcome kept (whether the
// romance is a wildcard opportunity, the owner's fixed wildcard and the word at +0x148), the music's streams let go,
// both actors made interactable again, and while the controller waits on the mini game it goes on to the won or the
// lost mode.
void entitySceneControlPinataMateHandleMinigameResult(entitySceneControlPinataMateInst_s* inst, uint32_t success, uint32_t a, uint32_t b, uint32_t c) {
  inst->_wildcard.isOpportunityFromMinigame = a;
  inst->_wildcard.ownersFixedWildcardId = static_cast<int32_t>(b);
  std::memcpy(inst->unknown_148, &c, sizeof(c));
  ReleaseMusicStreams();
  avatar::avatarInst_s* actors[kActors] = {support::supportPinataStageGetActor(inst->stage, 0), support::supportPinataStageGetActor(inst->stage, 1)};
  for (avatar::avatarInst_s* actor : actors) {
    AllowInteraction(actor);
  }
  if (inst->mode == kModeMinigame) {
    entitySceneControlPinataMate_meSetMode(inst, success != 0 ? kModeMinigameWon : kModeMinigameLost);
  }
}
DETIP_NATIVE(sub_823EC280, entitySceneControlPinataMateHandleMinigameResult);

namespace {

using Inst = entitySceneControlPinataMateInst_s;

// The modes meSetMode starts (its argument).
constexpr uint32_t kModeFlirt = 1;
constexpr uint32_t kModeFaceFlirt = 2;
constexpr uint32_t kModeFlirtBack = 3;
constexpr uint32_t kModeStage = 4;
constexpr uint32_t kModeWalkToStage = 5;
constexpr uint32_t kModeWalkInGarden = 6;
constexpr uint32_t kModeFlirtLost = 7;
constexpr uint32_t kModeFlirtWon = 8;
constexpr uint32_t kModeFindHome = 9;
constexpr uint32_t kModeWalkHome = 10;
constexpr uint32_t kModeNoHome = 11;
constexpr uint32_t kModeFindFreeHome = 12;
constexpr uint32_t kModeFlirtCamOff = 13;
constexpr uint32_t kModeMinigameStart = 14;
constexpr uint32_t kModeCutScene = 16;
constexpr uint32_t kModeEggs = 17;
constexpr uint32_t kModeCheer = 18;
constexpr uint32_t kModeGiveUp = 19;
constexpr uint32_t kModeLeaveHome = 20;
constexpr uint32_t kModeClearFeelings = 21;
constexpr uint32_t kModeDisappoint = 22;
constexpr uint32_t kModeEnd = 23;

// The transitions the modes run by name, and the body flag a disappointed actor waits for.
constexpr const char* kTransitionFlirt = "supportPinataActorStateTransition_Flirt";
constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";
constexpr const char* kTransitionCheer = "supportPinataActorStateTransition_Cheer";
constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";
constexpr const char* kFlagNameIsStanding = "actorBodyFlagId_IsStanding";

// The pinata body's IsStanding flag byte (+0x41B).
constexpr uint32_t kFlagIsStanding = 11;

// The ambient tune's mate event, the flirt message (458) and the feeling of a romance (11).
constexpr uint32_t kTuneEventMate = 10;
constexpr uint32_t kMsgFlirt = 458;
constexpr uint32_t kFeelingMating = 11;

// The home walk's sub state that leaves the home (83), the stage's exclusion data (38 on, 41 off), the garden region
// the romance must stay in (3), the memory events of a romance (3 of one species, 16 of two) and the juice prop that
// keeps an animal from the mini game (0x200000).
constexpr uint32_t kHomeSubStateLeave = 83;
constexpr uint32_t kExclusionOn = 38;
constexpr uint32_t kExclusionOff = 41;
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kMemorySameSpecies = 3;
constexpr uint32_t kMemoryOtherSpecies = 16;
constexpr uint32_t kPropNoMinigame = 0x200000;

// The egg variants a wildcard romance asks the stork for, and the history event of a romance (0).
constexpr int32_t kVariantOneWildcard = 10;
constexpr int32_t kVariantOwnersFirst = 20;
constexpr int32_t kVariantOwnersSecond = 21;
constexpr uint32_t kHistoryRomance = 0;

constexpr float kTurnSeconds = 7.0f;       // 0x82161188
constexpr float kStandApart = 16.0f;       // 0x8200843C
constexpr float kFaceSeconds = 5.0f;       // 0x820E6E90
constexpr float kWanderUrgency = 0.7f;     // 0x8204E438
constexpr float kNoRadius = -1.0f;         // 0x820F5ABC
constexpr float kWanderDistance = 50.0f;   // 0x820E74EC
constexpr float kSecondEntrance = 1.5f;    // 0x820F5AA8
constexpr float kClipInset = 16.0f;        // 0x8200843C

// The flirt message (458): on, then the two actors.
struct mateFlirtMsg_s {
  obj::objMsg_s header;
  uint32_t on;
  Ptr<avatar::avatarInst_s> first;
  Ptr<avatar::avatarInst_s> second;
};

// The search the home finds use (0x820DA098).
constexpr scene::scenePinataSearchFlags_s kHomeSearch = {0x800, 4, 0};

// What meSetMode reads of the two stage actors before it changes mode: each one's avatar, strategy, mind and body, all
// null for an empty side.
struct Actors {
  avatar::avatarInst_s* avatar[kActors];
  AnimalStrategy* strategy[kActors];
  actor::actorMindInst_s* mind[kActors];
  actor::actorBodyInst_s* body[kActors];
};

Actors ReadActors(const Inst* inst) {
  Actors actors = {};
  for (uint32_t i = 0; i < kActors; ++i) {
    avatar::avatarInst_s* const avatar = inst->stage->sides[i].actor;
    actors.avatar[i] = avatar;
    if (avatar != nullptr) {
      actors.strategy[i] = AnimalStrategyOf(avatar);
      actors.mind[i] = MindOf(avatar);
      actors.body[i] = BodyOf(avatar);
    }
  }
  return actors;
}

// The animal stats of an actor's own juice (the juice's stats unit, guest actor +0xAD0), null without a unit.
const stats::statsActorAnimal_s* OwnAnimalStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorAnimal_s>(ActorStats(actor));
}

// The garden of a scene (its pinata workspace's garden) and the regions of the garden's scene.
garden::gardenMain_s* GardenOfScene(const app::appScene_s* scene) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
}

scene::sceneRegionWorkspace_s* GardenRegions(garden::gardenMain_s* garden) {
  return &garden::gardenMainGetScene(garden)->region;
}

// The home walk of a strategy failed (HomeFailX, then the strategy told its home changed).
void FailHomeWalkOf(AnimalStrategy* strategy) {
  entity::entityStrategyPinataAnimalHomeFailX(strategy);
  entity::entityStrategyPinataAnimalHomeStrategyChanged(strategy);
}

// A move to a position as the modes set one up: the urgency, whether it may clip and whether it may cross boundaries
// differ, the rest is the same.
void MoveTo(AnimalStrategy* strategy, const ml::mlVec* position, float urgency, uint32_t allowClipping, uint32_t crossBoundaries) {
  entity::entityStrategyPinataAnimalMoveContext_s context = {};
  context.animalStrategy = strategy;
  context.moveMask = 1;
  context.urgency = urgency;
  context.decel = 1;
  context.isPlayerDirected = 0;
  context.allowClipping = allowClipping;
  context.ignoreActorOccupancy = 0;
  context.radiusThreshold = kNoRadius;
  context.isWillingToCrossBoundaries = crossBoundaries;
  context.startMovingQuickly = 1;
  context.forceGardenRegion = 0;
  context.finishWhenStationary = 1;
  context.ignoreObstructions = 0;
  context.makeDestinationSafe = 1;
  context.useFrontPosition = 0;
  context.selectPointGrabFlags = 1;
  context.moveCloseWhenFail = 0;
  context.failIfCantMatchTargetMoveMode = 0;
  context.obeyNoFlyPeriod = 0;
  context.ignoreCloseEnoughCheck = 0;
  context.startFromRun = 1;
  entity::meMoveToPosition(&context, position);
}

// A goal of `id` put in after the mind's current goal and made the current one.
actor::actorMindGoal_s* InsertGoal(actor::actorMindInst_s* mind, uint32_t id) {
  actor::actorMindGoal_s* const goal = actor::meAllocateAndInitialiseGoal(id);
  InsertGoalAfterCurrent(mind, goal);
  return goal;
}

// A turn to face goal (5 seconds) towards a point.
void SetTurn(actor::actorMindGoal_TurnToFacePoint_s* turn, const ml::mlVec& point) {
  turn->extra.tolerance = kFaceSeconds;
  turn->extra.targetPosition = point;
}

// The turn to face goal put in after the mind's current goal, then a pop of the state, the turn facing the stage's
// centre.
void FaceStageCentre(actor::actorMindInst_s* mind, const support::supportPinataStage_s* stage) {
  auto* const turn = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(InsertGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransition(mind, kTransitionPopState);
  SetTurn(turn, stage->centre);
}

// The animal's mating feeling set for no time.
void SetMatingFeeling(actor::actorBodyInst_s* body) {
  entity::entityBodyPinataAnimalInst_s* const animal = EntityBodyOf(body);
  entity::entityBodyPinataAnimalFeelingsSet(animal, entity::entityBodyGetFeelings(animal), kFeelingMating, 0.0f, nullptr);
}

// An actor sent home through the mate house: its walk state 4, the house its home and its target, and the sub state
// that leaves it.
void SendThroughHome(Inst* inst, uint32_t index, AnimalStrategy* strategy) {
  inst->walkStates[index] = 4;
  avatar::avatarInst_s* const home = inst->mateHouse;
  entity::entityStrategyPinataAnimalSetHome(strategy, home);
  entity::entityStrategyPinataAnimalSetHomeTarget(strategy, home);
  entity::entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeSubStateLeave);
}

// The stage's exclusion zone taken down when it is up.
void ExclusionOff(Inst* inst) {
  if (inst->exclusion != 0) {
    support::supportPinataStageDoExclusionZone(inst->stage, 0, 0, kExclusionOff);
    inst->exclusion = 0;
  }
}

// An actor kept from interaction while the mini game runs: its float icons' pulse started, the flag cleared and sent
// to the other boxes unless this box is a client in a running session.
void DenyInteraction(avatar::avatarInst_s* actor) {
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  if (juice->floaticons.pulseActive != 1) {
    juice->floaticons.pulseSpeed = kNoInteractionPulse;
    juice->floaticons.pulseActive = 1;
    juice->floaticons.fadesHaveCompleted = 0;
  }
  juice->interactionPossible = 0;
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 0, juice->floaticons.pulseActive);
  }
}

// The music's streams held while the mini game plays, as ReleaseMusicStreams lets them go.
void HoldMusicStreams() {
  audio::audioMusicPlayer_s* const base = audio::audioGetMusicPlayer();
  const int32_t flirtStream = audio::audioMusicPlayerGetFlirtStream(base);
  *audio::audioMusicPlayerGetFlirtIsSceneIndependent(base) = 1;
  if (flirtStream != -1) {
    *audio::audioMusicPlayerGetStreamKeepThroughSceneChange(base, flirtStream) = 1;
  }
  audio::audioMusicPlayer_s* tune = audio::audioGetMusicPlayerPushed();
  if (tune == nullptr) {
    tune = audio::audioGetMusicPlayer();
    if (tune == nullptr) {
      return;
    }
  }
  const int32_t ambientStream = audio::audioMusicPlayerGetAmbientStream(tune);
  if (ambientStream != -1) {
    *audio::audioMusicPlayerGetStreamKeepThroughSceneChange(tune, ambientStream) = 1;
  }
}

// The search filter of a free home (meIsMateFree; the search hands it no controller).
int32_t IsMateFree(void* context, avatar::avatarInst_s* candidate) {
  return meIsMateFree(static_cast<Inst*>(context), candidate);
}

// The flirt's start: the ambient tune's mate event here or on the owner's box, then the first actor turns to the
// second and flirts.
void StartFlirt(Inst* inst, const Actors& actors) {
  const uint32_t owner = inst->owner;
  if (live::liveSessionInstIsUserLocal(0, owner) != 0) {
    entitySceneControlPinataAmbientTuneSetEvent(kTuneEventMate);
  } else {
    support::supportPinataAudioNetSyncSendAmbientTuneSet(owner, kTuneEventMate);
  }
  inst->disappointId = 0;
  inst->mateTunePlaying = 1;
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actors.mind[0], actors.avatar[1], kTurnSeconds);
  AddTransition(actors.mind[0], kTransitionFlirt);
}

// The second actor told about the flirt: the scene's controllers and the ui hear message 458 (on, the two actors), then
// it flirts back.
void FlirtBack(Inst* inst, const Actors& actors) {
  mateFlirtMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgFlirt);
  msg.on = 1;
  msg.first = actors.avatar[0];
  msg.second = actors.avatar[1];
  for (ds::dsLinkedListNode_s* node = inst->base.scene->control.sentinel.nextPtr; node != nullptr;) {
    auto* const controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    obj::objInstSendMsg(&controller->objInstance, &msg.header);
  }
  ui::uiSystemMessageHandler(&msg.header);
  AddTransition(actors.mind[1], kTransitionFlirt);
  meResetFlirtDelayTimer(&inst->preFlirtDelayTimer);
}

// The stage's distances: each actor stands its body's radius (scaled by its actor's z scale, over its own size) and
// 16 apart, its audience twice that.
void SetStageDistances(Inst* inst, const Actors& actors) {
  float stand[kActors];
  for (uint32_t i = 0; i < kActors; ++i) {
    const actor::actorBodyInst_s* const body = actors.body[i];
    const avatar::avatarInst_s* const avatar = actors.avatar[i];
    const float size = avatar->_model.scale.z * avatar->scale.z;
    stand[i] = body->actor->scale.z * body->radius / size + kStandApart;
  }
  inst->stage->sides[0].standDistance = stand[0];
  inst->stage->sides[1].standDistance = stand[1];
  inst->stage->sides[0].audienceDistance = stand[0] * 2.0f;
  inst->stage->sides[1].audienceDistance = stand[1] * 2.0f;
}

// Both actors walk to their places on the stage when both stand in the garden (the stage's exclusion zone up, each
// then turned to the centre); otherwise they first walk into the garden.
void WalkToStage(Inst* inst, const Actors& actors) {
  ml::mlVec positions[kActors];
  for (uint32_t i = 0; i < kActors; ++i) {
    avatar::avatarPosGet(inst->stage->sides[i].actor, &positions[i]);
  }
  garden::gardenMain_s* const garden = GardenOfScene(inst->base.scene);
  if (garden::gardenRegionContainsPosition(GardenRegions(garden), &positions[0], kRegionGarden) == 0 || garden::gardenRegionContainsPosition(GardenRegions(garden), &positions[1], kRegionGarden) == 0) {
    entitySceneControlPinataMate_meSetMode(inst, kModeWalkInGarden);
    return;
  }
  support::supportPinataStageDoExclusionZone(inst->stage, 0, 1, kExclusionOn);
  inst->exclusion = 1;
  for (uint32_t i = 0; i < kActors; ++i) {
    MoveTo(AnimalStrategyOf(inst->stage->sides[i].actor), &inst->stage->sides[i].standingWp, 1.0f, 1, 0);
  }
  FaceStageCentre(actors.mind[0], inst->stage);
  FaceStageCentre(actors.mind[1], inst->stage);
}

// Each actor walks back inside the garden when it stands outside it, then turns to the stage's centre.
void WalkInGarden(Inst* inst, const Actors& actors) {
  garden::gardenMain_s* const garden = GardenOfScene(inst->base.scene);
  for (uint32_t i = 0; i < kActors; ++i) {
    avatar::avatarInst_s* const avatar = inst->stage->sides[i].actor;
    ml::mlVec position;
    avatar::avatarPosGet(avatar, &position);
    if (garden::gardenRegionClipOffset(garden, kRegionGarden, &position, kClipInset) != 0) {
      MoveTo(AnimalStrategyOf(avatar), &position, 1.0f, 0, 1);
    }
    FaceStageCentre(actors.mind[i], inst->stage);
  }
}

// The flirt lost: one of the two, at even odds, is the disappointed one and flirts; then both stand.
void FlirtLost(Inst* inst, const Actors& actors) {
  if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), 0.5f)) {
    inst->disappointId = 1;
    AddTransition(actors.mind[1], kTransitionFlirt);
  } else {
    inst->disappointId = 0;
    AddTransition(actors.mind[0], kTransitionFlirt);
  }
  actor::actorMindGoalAdd(actors.mind[0], actor::actorMindGoalId_GetStanding);
  actor::actorMindGoalAdd(actors.mind[1], actor::actorMindGoalId_GetStanding);
}

// The home of the romance: the home tag (once) from the stats of the species the first actor's mate data for the
// second names (else the first actor's own), then the closest home of that tag not busy already, else the closest one.
void FindHome(Inst* inst, const Actors& actors) {
  avatar::avatarInst_s* const first = actors.avatar[0];
  if (inst->homeTag == 0) {
    const stats::statsActorAnimal_MateData_s* const mate = stats::statsActorAnimalGetMateData(OwnAnimalStats(first), actors.avatar[1]->_pinata.tag);
    int32_t species = mate != nullptr ? stats::statsActorAnimalMateDataGetHomeSpecies(mate) : first->_pinata.tag;
    if (static_cast<uint32_t>(species) < 2) {
      species = first->_pinata.tag;
    }
    stats::statsManagerUnit_s* const unit = stats::meLoadStats(species);
    const auto* const animal = stats::StatsAs<stats::statsActorAnimal_s>(unit != nullptr ? unit->common.get() : nullptr);
    inst->homeTag = stats::statsActorAnimalMateDataGetHomeTag(&animal->mateData);
    --unit->refCount;
    if (support::supportPinataTagIsUsable(inst->homeTag) == 0) {
      entitySceneControlPinataMate_meSetMode(inst, kModeGiveUp);
      return;
    }
  }
  // The original hands the search the address of its actor list as the distance out.
  float distance = 0.0f;
  avatar::avatarInst_s* home = scene::scenePinataSearchFindClosestPinataTagCustom(first->scene, first, nullptr, inst->homeTag, 0, &distance, &kHomeSearch, scene::scenePinataSearchExcludeListCallback, 0.0f, &inst->houseBusyList);
  if (home != nullptr) {
    ds::dsList2InsertAndSetBlock(&inst->houseBusyList, &home);
    inst->mateHouse = home;
    entitySceneControlPinataMate_meSetMode(inst, kModeWalkHome);
    return;
  }
  if (inst->mateHouse == nullptr) {
    inst->mateHouse = scene::scenePinataSearchFindClosestPinataTag(first->scene, first, nullptr, inst->homeTag, 0, &distance, &kHomeSearch, 0, 0.0f);
  }
  entitySceneControlPinataMate_meSetMode(inst, inst->mateHouse != nullptr ? kModeNoHome : kModeGiveUp);
}

// Both actors walk to the home's entrance, the second a little behind; either failing gives the romance up.
void WalkHome(Inst* inst, const Actors& actors) {
  actor::actorMindGoalListClear(actors.mind[0]);
  actor::actorMindGoalListClear(actors.mind[1]);
  meStopMateTune(inst);
  inst->walkStates[0] = 1;
  inst->walkStates[1] = 1;
  FailHomeWalkOf(actors.strategy[0]);
  FailHomeWalkOf(actors.strategy[1]);
  // The original leaves MoveToEntrance's third argument (r5) as HomeStrategyChanged left it; 0 here.
  if (entity::entityStrategyPinataAnimalHomeMoveToEntrance(actors.strategy[0], inst->mateHouse, 0, 1, 1.0f) == 0 || entity::entityStrategyPinataAnimalHomeMoveToEntrance(actors.strategy[1], inst->mateHouse, 0, 1, kSecondEntrance) == 0) {
    entitySceneControlPinataMate_meSetMode(inst, kModeGiveUp);
  }
}

// No free home: each actor wanders to a random point 50 from the home and turns to face the home, popping its state;
// the cuddle timer gets 5 to 10 seconds. Without a home the romance ends.
void NoHome(Inst* inst, const Actors& actors) {
  avatar::avatarInst_s* const home = inst->mateHouse;
  if (home == nullptr) {
    entitySceneControlPinataMate_meSetMode(inst, kModeEnd);
    return;
  }
  ml::mlVec homePosition;
  avatar::avatarPosGet(home, &homePosition);
  for (uint32_t i = 0; i < kActors; ++i) {
    AnimalStrategy* const strategy = actors.strategy[i];
    const float angle = actor::RandomUnit() * ml::kTwoPi;
    ml::mlVec target;
    target.x = homePosition.x + math::mathSin(angle) * kWanderDistance;
    target.y = 0.0f;
    target.z = homePosition.z + math::mathCos(angle) * kWanderDistance;
    actor::actorMindInst_s* const mind = actors.mind[i];
    actor::actorMindGoalListClear(mind);
    MoveTo(strategy, &target, kWanderUrgency, 1, 0);
    auto* const turn = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_TurnToFacePoint));
    AddTransition(mind, kTransitionPopState);
    SetTurn(turn, homePosition);
  }
  inst->waitTimer = actor::RandomUnit() * kFaceSeconds + kFaceSeconds;
}

// A free home of the tag, searched again: the walk home when there is one, else no home.
void FindFreeHome(Inst* inst, const Actors& actors) {
  avatar::avatarInst_s* const first = actors.avatar[0];
  avatar::avatarInst_s* const home = scene::scenePinataSearchFindClosestPinataTagCustom(first->scene, first, nullptr, inst->homeTag, 0, nullptr, &kHomeSearch, IsMateFree, 0.0f, nullptr);
  if (home == nullptr) {
    entitySceneControlPinataMate_meSetMode(inst, kModeNoHome);
    return;
  }
  inst->mateHouse = home;
  entitySceneControlPinataMate_meSetMode(inst, kModeWalkHome);
}

// The mini game: straight to the won flirt in the just for fun game; otherwise both actors kept from interaction (a
// decoy or an animal that sits mini games out ends the romance), the music held, and the mini game launched here or
// asked of the owner's box.
void StartMinigame(Inst* inst, const Actors& actors) {
  if (player::playerInstGetJustForFunFlag() != 0) {
    entitySceneControlPinataMate_meSetMode(inst, kModeFlirtWon);
    return;
  }
  for (uint32_t i = 0; i < kActors; ++i) {
    avatar::avatarInst_s* const avatar = actors.avatar[i];
    DenyInteraction(avatar);
    const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
    if (support::supportPinataObjIsDecoy(avatar) != 0 || (juice->props & kPropNoMinigame) != 0) {
      entitySceneControlPinataMate_meSetMode(inst, kModeEnd);
      return;
    }
  }
  HoldMusicStreams();
  const uint32_t owner = inst->owner;
  if (live::liveSessionInstIsUserLocal(0, owner) != 0) {
    garden::gardenMateLaunchMateMiniGame(garden::gardenMainGetGarden(), &inst->base.objInstance._id.complete);
    return;
  }
  uint64_t script = 0;
  std::memcpy(&script, inst->_mmg.scriptAid, sizeof(script));
  entitySceneControlPinataMateNetSyncSendStartMinigame(owner, inst, inst->stage->sides[0].actor, inst->stage->sides[1].actor, script);
}

// The cut scene: both actors' romance memories reset and their events sent (one species or two), the home's interior
// loaded for the mating and the home told whose mating it holds; the leave timer gets the wait after the mating.
void StartCutScene(Inst* inst, const Actors& actors) {
  avatar::avatarInst_s* const first = actors.avatar[0];
  avatar::avatarInst_s* const second = actors.avatar[1];
  const uint32_t memory = first->_pinata.tag == second->_pinata.tag ? kMemorySameSpecies : kMemoryOtherSpecies;
  requirements::requirementsMetResetMemory(first, memory);
  requirements::requirementsMetResetMemory(second, memory);
  requirements::requirementsMemorySendEvent(first, memory);
  requirements::requirementsMemorySendEvent(second, memory);
  // The cut scene alert answers into the controller's alert handle.
  support::supportPinataHouseLoadInteriorForMating(inst->mateHouse, first, second, 1, &inst->base.objInstance._id.complete, &inst->alertHandle);
  entity::entityAvatarPinataHomeSetMatingByUser(inst->mateHouse, inst->owner, &inst->base.objInstance._id.complete);
  inst->mateLeaveTimer += inst->postMateWaitTime;
}

// The eggs: the stork asked for the romance's egg (the offspring tag of the first actor's mate data for the second, a
// wildcard variant when the mini game gave a wildcard opportunity), the second actor waits two seconds, the romance
// goes in the player's history (and to the other boxes), and both actors leave through the home with the mating
// feeling.
void Eggs(Inst* inst, const Actors& actors) {
  avatar::avatarInst_s* const first = actors.avatar[0];
  avatar::avatarInst_s* const second = actors.avatar[1];
  garden::gardenMain_s* const garden = GardenOfScene(first->scene);
  const stats::statsActorAnimal_s* const stats = OwnAnimalStats(first);
  uint32_t wildcards = 0;
  if (first->_pinata.tagClass == 0 && entity::entityBodyPinataAnimalGetIsWildcard(EntityBodyOf(actors.body[0])) != 0) {
    wildcards = 1;
  }
  if (second->_pinata.tagClass == 0 && entity::entityBodyPinataAnimalGetIsWildcard(EntityBodyOf(actors.body[1])) != 0) {
    ++wildcards;
  }
  int32_t variant = 0;
  uint32_t variantFlag = 0;
  if (inst->_wildcard.isOpportunityFromMinigame != 0) {
    if (wildcards <= 1) {
      variant = kVariantOneWildcard;
    } else if (inst->_wildcard.ownersFixedWildcardId == 0) {
      variant = kVariantOwnersFirst;
    } else if (inst->_wildcard.ownersFixedWildcardId == 1) {
      variant = kVariantOwnersSecond;
    }
    variantFlag = 1;
  }
  uint32_t flag = 0;
  std::memcpy(&flag, inst->unknown_148, sizeof(flag));
  const stats::statsActorAnimal_MateData_s* const mate = stats::statsActorAnimalGetMateData(stats, second->_pinata.tag);
  const int32_t eggTag = mate != nullptr ? stats::statsActorAnimalMateDataGetOffspringTag(mate) : 1;
  inst->eggDeliveryRef = entitySceneControlPinataStorkRequestEggDelivery(garden, eggTag, inst->mateHouse, &first->objectInstance._id.complete, &second->objectInstance._id.complete, variantFlag, variant, flag, entity::entityAvatarPinataEggSpeciesOf(first->_pinata.tag, second->_pinata.tag));
  auto* const wait = reinterpret_cast<actor::actorMindGoal_Wait_s*>(actor::actorMindGoalAdd(actors.mind[1], actor::actorMindGoalId_Wait));
  wait->extra.timeMin = 2.0f;
  wait->extra.timeMax = 2.0f;
  player::playerHistoryAddEventEx(player::playerInstGetHistory(TutorialOrLocalPlayer()), kHistoryRomance, support::supportPinataAnimalGetBaseTag(first->_pinata.tag), 1);
  player::playerNetSyncSendAddPlayerHistoryEvent(static_cast<uint32_t>(first->_pinata.tag));
  for (uint32_t i = 0; i < kActors; ++i) {
    SendThroughHome(inst, i, actors.strategy[i]);
    SetMatingFeeling(BodyOf(inst->stage->sides[i].actor));
  }
}

// Both actors cheer, then stand (each goal put in after the current one), and their mating feelings go.
void Cheer(Inst* inst, const Actors& actors) {
  for (uint32_t i = 0; i < kActors; ++i) {
    actor::actorMindInst_s* const mind = actors.mind[i];
    actor::actorMindGoalListClear(mind);
    auto* const cheer = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(InsertGoal(mind, actor::actorMindGoalId_GoToStateUsingButtons));
    CopyName(cheer->extra.transitionDb, kTransitionCheer);
    InsertGoal(mind, actor::actorMindGoalId_GetStanding);
    avatar::avatarInst_s* const avatar = inst->stage->sides[i].actor;
    if (avatar != nullptr) {
      ClearMatingFeeling(BodyOf(avatar));
    }
  }
}

// The romance given up: the exclusion zone down, the disappointed actor disappointed, both stand, both heartbroken by
// their own stats' amount, and the tune stopped.
void GiveUp(Inst* inst, const Actors& actors) {
  ExclusionOff(inst);
  AddTransition(inst->disappointId != 0 ? actors.mind[1] : actors.mind[0], kTransitionDisappoint);
  actor::actorMindGoalAdd(actors.mind[0], actor::actorMindGoalId_GetStanding);
  actor::actorMindGoalAdd(actors.mind[1], actor::actorMindGoalId_GetStanding);
  // The original reads the amount through a null stats pointer (guest address 0x680) when an actor has none; 0 here.
  const stats::statsActorAnimal_s* const firstStats = OwnAnimalStats(actors.avatar[0]);
  const stats::statsActorAnimal_s* const secondStats = OwnAnimalStats(actors.avatar[1]);
  support::supportPinataMsg_Send_SetHeartbroken(actors.avatar[0], firstStats != nullptr ? stats::statsActorAnimalMateDataGetHeartbreak(&firstStats->mateData) : 0.0f);
  support::supportPinataMsg_Send_SetHeartbroken(actors.avatar[1], secondStats != nullptr ? stats::statsActorAnimalMateDataGetHeartbreak(&secondStats->mateData) : 0.0f);
  meStopMateTune(inst);
}

// Both stage actors' mating feelings cleared and the exclusion zone taken down.
void ClearFeelings(Inst* inst) {
  for (uint32_t i = 0; i < kActors; ++i) {
    avatar::avatarInst_s* const avatar = inst->stage->sides[i].actor;
    if (avatar != nullptr) {
      ClearMatingFeeling(BodyOf(avatar));
    }
  }
  ExclusionOff(inst);
}

// Both actors disappointed, then waiting until they stand (an actor standing already is only cleared of its goals).
void Disappoint(const Actors& actors) {
  for (uint32_t i = 0; i < kActors; ++i) {
    actor::actorMindInst_s* const mind = actors.mind[i];
    actor::actorMindGoalListClear(mind);
    if (PinataBodyOf(actors.body[i])->flags[kFlagIsStanding] != 0) {
      continue;
    }
    AddTransition(mind, kTransitionDisappoint);
    auto* const wait = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_WaitForFlag));
    CopyName(wait->extra.flag, kFlagNameIsStanding);
    wait->extra.value = 1;
  }
}

// The romance over: an interrupted cut scene interrupted here or on the owner's box, each actor not inside the home
// stood up quickly, and both mating feelings cleared.
void End(Inst* inst, const Actors& actors, uint32_t previousMode) {
  if (previousMode == kModeCutScene) {
    const uint32_t owner = inst->owner;
    if (live::liveSessionInstIsUserLocal(0, owner) != 0) {
      support::supportPinataSceneInterruptMateCutScene(&inst->base.objInstance._id.complete, inst->interruptReason);
    } else {
      entityAvatarSceneControlPinataMateNetSyncSendInterruptCutScene(owner, inst, inst->interruptReason);
    }
  }
  for (uint32_t i = 0; i < kActors; ++i) {
    actor::actorMindInst_s* const mind = actors.mind[i];
    if (mind != nullptr && (inst->walkStates[i] < 2 || inst->walkStates[i] > 4)) {
      actor::actorMindGoalListClear(mind);
      actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
    }
    if (actors.avatar[i] != nullptr) {
      ClearMatingFeeling(actors.body[i]);
    }
  }
}

}  // namespace

// entitySceneControlPinataMate_meSetMode(inst, mode): the romance moved on to mode. Leaving the walk home first fails
// both home walks and cleans the flirt cam up; then each mode starts its part of the romance (see the helpers above;
// 0 and 15 start nothing).
void entitySceneControlPinataMate_meSetMode(entitySceneControlPinataMateInst_s* inst, uint32_t mode) {
  mode = cheats::cheatsRomanceMateMode(mode);  // native only: the cheat Skip the Romance Maze (game/cheats)
  const Actors actors = ReadActors(inst);
  if (inst->mode == kModeWalkHome) {
    for (uint32_t i = 0; i < kActors; ++i) {
      if (actors.strategy[i] != nullptr) {
        FailHomeWalkOf(actors.strategy[i]);
      }
    }
    meCleanUpFlirtCam(inst, 0, 1);
  }
  const uint32_t previousMode = inst->mode;
  inst->mode = mode;
  switch (mode) {
    case kModeFlirt:
      StartFlirt(inst, actors);
      break;
    case kModeFaceFlirt: {
      ml::mlVec position;
      avatar::avatarPosGet(actors.avatar[0], &position);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(actors.mind[1], &position, 0);
      actor::actorMindGoalAdd(actors.mind[1], actor::actorMindGoalId_GetStanding);
      break;
    }
    case kModeFlirtBack:
      FlirtBack(inst, actors);
      break;
    case kModeStage:
      SetStageDistances(inst, actors);
      break;
    case kModeWalkToStage:
      WalkToStage(inst, actors);
      break;
    case kModeWalkInGarden:
      WalkInGarden(inst, actors);
      break;
    case kModeFlirtLost:
      FlirtLost(inst, actors);
      break;
    case kModeFlirtWon:
      AddTransition(actors.mind[0], kTransitionFlirt);
      SetMatingFeeling(BodyOf(inst->stage->sides[0].actor));
      meResetFlirtDelayTimer(&inst->flirtDelayTimer);
      break;
    case kModeFindHome:
      FindHome(inst, actors);
      break;
    case kModeWalkHome:
      WalkHome(inst, actors);
      break;
    case kModeNoHome:
      NoHome(inst, actors);
      break;
    case kModeFindFreeHome:
      FindFreeHome(inst, actors);
      break;
    case kModeFlirtCamOff:
      meCleanUpFlirtCam(inst, 1, 0);
      break;
    case kModeMinigameStart:
      StartMinigame(inst, actors);
      break;
    case kModeCutScene:
      StartCutScene(inst, actors);
      break;
    case kModeEggs:
      Eggs(inst, actors);
      break;
    case kModeCheer:
      Cheer(inst, actors);
      break;
    case kModeGiveUp:
      GiveUp(inst, actors);
      break;
    case kModeLeaveHome:
      for (uint32_t i = 0; i < kActors; ++i) {
        SendThroughHome(inst, i, actors.strategy[i]);
      }
      break;
    case kModeClearFeelings:
      ClearFeelings(inst);
      break;
    case kModeDisappoint:
      Disappoint(actors);
      break;
    case kModeEnd:
      End(inst, actors, previousMode);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823EA6B8, entitySceneControlPinataMate_meSetMode);

}  // namespace detip::native::entity::scenecontrol
