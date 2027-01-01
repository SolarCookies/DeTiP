// entity_strategy_pinata_animal_id_dastardosreturnhome, native: the DastardosReturnHome strategy: Dastardos walks home.

#include <cstring>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/db/db.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/pinatabg/pinatabg.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr int32_t kSubStateWalkHome = 3;
constexpr int32_t kSubStateGoHome = 4;
constexpr int32_t kSubStateIdle = 85;
constexpr int32_t kSubStateIdleToo = 91;

constexpr uint32_t kInterruptHitBySpade = 0x10000008;
constexpr uint32_t kBodyFlagGoingHome = 1160;  // set while he walks home
constexpr uint32_t kStatEntryPointUnlocked = 29;
constexpr uint32_t kUsableSize = 256;
constexpr float kNowhere = -999.0f;            // 0x82161450

// The player the entry point stats are asked of: the tutorial's while the tutorial runs and it has one, else the local
// player.
player::playerInst_s* EntryPointPlayer() {
  player::playerInst_s* player = player::playerInstGetLocalPlayer();
  if (player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr) {
    player = player::playerInstGetTutorialPlayer();
  }
  return player;
}

// Whether the controller has a sick animal to deal with (the first node of its +424 list holds one).
bool HasSickAnimals(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  scene::sceneControl_s* controller = DastardosController(workspace);
  return controller != nullptr && FirstOf(scenecontrol::entitySceneControlPinataDastardosGetFirstSickAnimal(controller)) != nullptr;
}

// The mind of Dastardos as the controller has him: its destination index cleared. Retail quirk: without a controller
// the original writes into guest memory; here nothing happens.
void ClearDestinationIndex(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  avatar::avatarInst_s* dastardos = DastardosActor(workspace);
  if (dastardos != nullptr) {
    ActorMind(dastardos)->destinationPositionIndex = 0;
  }
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosReturnHomeCanDo(strategy): 1 for Dastardos when the controller's actor (+160)
// is him, else 0.
float entityStrategyPinataAnimalIdDastardosReturnHomeCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  if (Tag(actor) == kTagDastardos && actor == DastardosActor(workspace)) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8244A018, entityStrategyPinataAnimalIdDastardosReturnHomeCanDo);

// entityStrategyPinataAnimalIdDastardosReturnHomeInit(strategy): Dastardos heads home: his ai first deals with any sick
// animal, then he takes an unused spawn point among the entry points the player has unlocked and the far end of the
// path from the background's home group nearest to him; his abilities 3 (off), 4 and 17 (on) change and the ai
// records the walk (mode 1).
void entityStrategyPinataAnimalIdDastardosReturnHomeInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = Garden(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = garden::gardenMainGetDastardosWorkspace(garden);
  strategy->_dastardosReturnHome.isWhacked = 0;
  if (HasSickAnimals(workspace)) {
    scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
  }
  uint8_t aid[8];
  garden::meFindEntryPointAsset(aid, kTagDastardos);
  const auto* data = static_cast<const garden::gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  ml::mlVec pos{};
  Ptr<ds::dsHandleUnit_s> found = nullptr;
  if (data != nullptr) {
    uint8_t usable[kUsableSize];
    std::memset(usable, 0, kUsableSize);
    for (const garden::gardenEntryPointEntry_s& entry : data->entries) {
      bool unlocked = entry.stat == garden::kEntryPointOpen || player::playerInstGetJustForFunFlag() != 0;
      if (!unlocked) {
        unlocked = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatEntryPointUnlocked, entry.stat, EntryPointPlayer()) != 0;
      }
      if (unlocked && entry.markerId < kUsableSize) {
        usable[entry.markerId] = 1;
      }
    }
    asset::assetManCloseUnitX(asset::meFindUnitByData(data));
    int32_t hub = 0;
    garden::gardenWayPointsGetUnusedSpawnPoint(garden, usable, &pos, &hub, 2, kTagDastardos, &found);
  }
  // Retail quirk: without the entry point asset the handle and the position are whatever the original's frame held;
  // here they are null and the origin.
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(actor->scene);
  Ptr<ds::dsHandleUnit_s> previous = found;
  Ptr<ds::dsHandleUnit_s> group = background != nullptr ? pinatabg::PinataBgOf(background)->targetGroup : nullptr;
  Ptr<ds::dsHandleUnit_s> target = nullptr;
  support::supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(&target, background, &group, &previous, actor, 1);
  if (target != nullptr) {
    pos = static_cast<scene::scenePinataTarget_s*>(static_cast<void*>(target->object))->pos;
  }
  BodyFlag(actor, kBodyFlagGoingHome) = 1;
  ClearDestinationIndex(workspace);
  scene::sceneControl_s* controller = DastardosController(workspace);
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetGrave(workspace) = nullptr;
  *scenecontrol::entitySceneControlPinataDastardosGetDestination(controller) = pos;
  strategy->subState = kSubStateWalkHome;
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 17, 1);
  int32_t* mode = scenecontrol::entitySceneControlPinataDastardosWorkspaceGetMode(workspace);
  const int32_t was = *mode;
  *mode = 1;
  *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetPreviousMode(workspace) = was;
}
DETIP_NATIVE(sub_8244A070, entityStrategyPinataAnimalIdDastardosReturnHomeInit);

// entityStrategyPinataAnimalIdDastardosReturnHomeRelease(strategy): the sub state and the body's going home flag
// cleared.
void entityStrategyPinataAnimalIdDastardosReturnHomeRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 0;
  BodyFlag(Actor(strategy), kBodyFlagGoingHome) = 0;
}
DETIP_NATIVE(sub_8244A2C0, entityStrategyPinataAnimalIdDastardosReturnHomeRelease);

// entityStrategyPinataAnimalIdDastardosReturnHomeTick(strategy): a spade's hit is handled once as it starts. On the
// walk home his ai deals with sick animals first, else his path goes on; going home clears his goals and destination
// and he tries to go in; sub states 85 and 91 wait, any other enters or leaves the home.
void entityStrategyPinataAnimalIdDastardosReturnHomeTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptHitBySpade) != 0) {
    if (strategy->_dastardosReturnHome.isWhacked == 0) {
      strategy->_dastardosReturnHome.isWhacked = 1;
      scenecontrol::entitySceneControlPinataDastardosHitBySpade(&strategy->_strategy);
    }
  } else {
    strategy->_dastardosReturnHome.isWhacked = 0;
  }
  switch (strategy->subState) {
    case kSubStateWalkHome:
      if (HasSickAnimals(workspace)) {
        scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      } else {
        support::supportPinataHelperDastardosPathTick(workspace, strategy);
      }
      return;
    case kSubStateGoHome: {
      ClearDestinationIndex(workspace);
      actor::actorMindInst_s* mind = ActorMind(actor);
      *scenecontrol::entitySceneControlPinataDastardosGetDestination(DastardosController(workspace)) = ml::mlVec{kNowhere, kNowhere, kNowhere};
      actor::actorMindGoalListClear(mind);
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    }
    case kSubStateIdle:
    case kSubStateIdleToo:
      return;
    default:
      entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
      return;
  }
}
DETIP_NATIVE(sub_8244A2D8, entityStrategyPinataAnimalIdDastardosReturnHomeTick);

}  // namespace detip::native::entity
