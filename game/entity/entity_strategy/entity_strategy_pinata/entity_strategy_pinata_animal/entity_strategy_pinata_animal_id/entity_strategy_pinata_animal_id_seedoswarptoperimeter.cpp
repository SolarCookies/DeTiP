// entity_strategy_pinata_animal_id_seedoswarptoperimeter, native: Seedos warps to the edge of the garden to walk in
// from there (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedoswarptoperimeter.cpp).

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kTagSeedos = 387;
constexpr uint32_t kBodyBusyC = 1098;  // body flag bytes
constexpr uint32_t kBodyBusyB = 1111;
constexpr uint32_t kBodyBusyA = 1127;
constexpr uint32_t kBodyAwake = 1139;

constexpr uint32_t kStateGoHome = 43;
constexpr uint32_t kStateWarp = 66;
constexpr uint32_t kStateLaugh = 93;

constexpr uint32_t kMsgQueryWarp = 582;  // answered at +4: cleared while warping

constexpr uint32_t kStatEntryPointUsable = 29;  // supportPinataMsg_Send_QueryAutoPlayerStat: the entry point is open
constexpr uint32_t kSpawnEntryPoint = 2;
constexpr uint32_t kEntryPoints = 256;

constexpr float kWarpFade = std::bit_cast<float>(0x3E4CCCCDu);  // 820C92DC: 0.2

// Message 582: whether the avatar may be talked to now (+4).
struct MsgQueryWarp_s {
  obj::objMsg_s header;
  uint32_t answer;
};

// The warp's puff played at pos (Seedos's warp effect, the last of his phrase names), and the hop timer started again.
void PlayWarpPuff(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  app::appScene_s* scene = actor->scene;
  uint8_t aid[8];
  asset::statsCommonGetStatsAidFromTag(SeedosOf(app::appSceneGetGarden(scene))->phrases.otherPhrase, aid);
  support::supportFxNextGenQuickPos(scene, aid, pos);
  strategy->_seedosWarpToPerimeter.timeTilNextNode = strategy->_seedosWarpToPerimeter.interval;
}

// The player whose auto stats say which entry points are open: the tutorial's player in a tutorial, else the local one.
player::playerInst_s* EntryPointPlayer() {
  if (player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr) {
    return player::playerInstGetTutorialPlayer();
  }
  return player::playerInstGetLocalPlayer();
}

}  // namespace

// entityStrategyPinataAnimalIdSeedosWarpToPerimeterCanDo(strategy): 1 for an awake Seedos with none of three body
// states set, else 0.
float entityStrategyPinataAnimalIdSeedosWarpToPerimeterCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const bool can = actor->_pinata.tag == kTagSeedos && BodyFlag(body, kBodyAwake) != 0 && BodyFlag(body, kBodyBusyA) == 0 && BodyFlag(body, kBodyBusyB) == 0 && BodyFlag(body, kBodyBusyC) == 0;
  return can ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82494770, entityStrategyPinataAnimalIdSeedosWarpToPerimeterCanDo);

// entityStrategyPinataAnimalIdSeedosWarpToPerimeterInit(strategy): a hop interval of 0.2, then the warp.
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_seedosWarpToPerimeter.interval = kWarpFade;
  entityStrategyPinataAnimalIdSeedosWarpToPerimeter_meSetSubState(strategy, kStateWarp);
}
DETIP_NATIVE(sub_824947D0, entityStrategyPinataAnimalIdSeedosWarpToPerimeterInit);

// entityStrategyPinataAnimalIdSeedosWarpToPerimeterRelease(strategy): the mind's trap test count raised (up to 1) and
// the node list freed.
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterRelease(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInst_s* mind = AnimalMind(strategy);
  const int32_t count = mind->_trapped.enabledRefCount;
  if (count <= 0) {
    mind->_trapped.enabledRefCount = count + 1;
  }
  astar::aStarNodeList_s* nodes = strategy->_seedosWarpToPerimeter.warpNodeList;
  if (nodes != nullptr) {
    ds::dsList2Destruct(&nodes->nodeList);
    gl::glMemFree(nodes);
    strategy->_seedosWarpToPerimeter.warpNodeList = nullptr;
  }
}
DETIP_NATIVE(sub_824947E8, entityStrategyPinataAnimalIdSeedosWarpToPerimeterRelease);

// entityStrategyPinataAnimalIdSeedosWarpToPerimeterMessage(strategy, msg): query 582 answered with 0.
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterMessage([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id == kMsgQueryWarp) {
    reinterpret_cast<MsgQueryWarp_s*>(msg)->answer = 0;
  }
}
DETIP_NATIVE(sub_82494A60, entityStrategyPinataAnimalIdSeedosWarpToPerimeterMessage);

// entityStrategyPinataAnimalIdSeedosWarpToPerimeterTick(strategy): his talk to the player is stopped, and a talk still under
// way is stopped. Warping, he hops from node to node of his path with a puff at each; past the last one he lands on
// the target and stands, then laughs. After the laugh, and when done, he goes home.
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  support::supportPinataMsg_Send_TalkToPlayerStop(actor, nullptr);
  // The juice's second interaction entry's key is -1 while nobody talks to him (the original also tests the entries'
  // address, never null).
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(actor->_teamData));
  const bool talking = juice != nullptr && static_cast<int8_t>(juice->interactionCtrl.entries[1].key) == -1;
  if (!talking) {
    support::supportPinataActorInteractionNetSyncForceStopTalking(actor);
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateLaugh:
      if (!GoalListEmpty(mind)) {
        return;
      }
      strategy->subState = static_cast<int32_t>(kStateGoHome);
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    case kStateGoHome:
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    case kStateWarp:
      break;
    default:
      return;
  }
  if (std::bit_cast<uint32_t>(strategy->_seedosWarpToPerimeter.timeTilNextNode) == 0) {
    return;
  }
  const float left = strategy->_seedosWarpToPerimeter.timeTilNextNode - actor->_timer.secs;
  const float timer = std::max(left, 0.0f);
  strategy->_seedosWarpToPerimeter.timeTilNextNode = timer;
  if (!(timer == 0.0f)) {
    return;
  }
  astar::aStarNodeList_s* nodes = strategy->_seedosWarpToPerimeter.warpNodeList;
  if (static_cast<uint8_t*>(nodes->nodeList.top) == static_cast<uint8_t*>(nodes->nodeList.base)) {
    support::supportPinataActorPosWarp(actor, &strategy->_seedosWarpToPerimeter.destinationInPerimeter);
    AddTransitionGoal(mind, kTransitionStand);
    entityStrategyPinataAnimalIdSeedosWarpToPerimeter_meSetSubState(strategy, kStateLaugh);
    return;
  }
  auto* first = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(nodes->nodeList.base));
  const astar::aStarData_s* astar = app::appSceneGetAStarData(scene);
  const uint32_t node = static_cast<uint32_t>(*first) >> astar::kNodeListUnitNodeShift;
  const auto* nodeData = reinterpret_cast<const astar::aStarNodeData_s*>(static_cast<uint8_t*>(astar->nodes) + node * astar->nodeStride);
  const ml::mlVec pos = nodeData->position;
  PlayWarpPuff(strategy, actor, &pos);
  ds::dsList2RemoveBlockQuick(&strategy->_seedosWarpToPerimeter.warpNodeList->nodeList, first);
  astar::aStarNodeListSortedRelativeTo(strategy->_seedosWarpToPerimeter.warpNodeList, &pos, 1);
}
DETIP_NATIVE(sub_82494860, entityStrategyPinataAnimalIdSeedosWarpToPerimeterTick);

// entityStrategyPinataAnimalIdSeedosWarpToPerimeter_meSetSubState(strategy, state): done goes home; the laugh turns
// to the camera and laughs. The warp picks an unused entry point of Seedos's (one the player may use), finds the end
// of the path from his home nearest to it, lays the node line there from where he stands, puffs, and hides.
void entityStrategyPinataAnimalIdSeedosWarpToPerimeter_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateGoHome) {
    support::supportPinataHelperTryToGoHome(strategy);
    return;
  }
  if (state == kStateLaugh) {
    ml::mlVec camera;
    cam::camMainGetPos(&camera);
    actor::actorMindGoalListClear(mind);
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
    AddTransitionGoal(mind, kTransitionLaugh);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
    return;
  }
  if (state != kStateWarp) {
    return;
  }
  const ml::mlVec from = AvatarPos(actor);
  garden::gardenMain_s* garden = app::appSceneGetGarden(scene);
  uint8_t entryAid[8];
  garden::meFindEntryPointAsset(entryAid, kTagSeedos);
  const auto* data = static_cast<const garden::gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(entryAid));
  // Retail quirk: without the entry point asset the spawn point's handle is whatever the original's frame held;
  // natively it is null.
  Ptr<ds::dsHandleUnit_s> spawn = nullptr;
  if (data != nullptr) {
    // The entry hubs Seedos may use: those open from the start, any in just for fun, and the ones the player's auto
    // stat 29 allows.
    uint8_t allowed[kEntryPoints];
    std::memset(allowed, 0, sizeof(allowed));
    for (const garden::gardenEntryPointEntry_s& entry : data->entries) {
      bool usable = entry.stat == garden::kEntryPointOpen || player::playerInstGetJustForFunFlag() != 0;
      if (!usable) {
        usable = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatEntryPointUsable, entry.stat, EntryPointPlayer()) != 0;
      }
      if (usable && entry.markerId < kEntryPoints) {
        allowed[entry.markerId] = 1;
      }
    }
    asset::assetManCloseUnitX(asset::meFindUnitByData(data));
    ml::mlVec spawnPos;
    int32_t hub = 0;
    gardenWayPointsGetUnusedSpawnPoint(garden, allowed, &spawnPos, &hub, kSpawnEntryPoint, kTagSeedos, &spawn);
  }
  avatar::avatarInst_s* home = app::appSceneGetFirstBackground(scene);
  Ptr<ds::dsHandleUnit_s> previous = spawn;
  Ptr<ds::dsHandleUnit_s> path = pinatabg::PinataBgOf(home)->targetGroup;
  Ptr<ds::dsHandleUnit_s> found = nullptr;
  ml::mlVec end{};
  ds::dsHandleUnit_s* target = *support::supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(&found, home, &path, &previous, actor, 1);
  if (target != nullptr) {
    end = static_cast<scene::scenePinataTarget_s*>(static_cast<void*>(target->object))->pos;
  }
  strategy->_seedosWarpToPerimeter.destinationInPerimeter = end;
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabNodesLine(app::appSceneGetAStarWorkspace(scene), &from, &end);
  strategy->_seedosWarpToPerimeter.warpNodeList = nodes;
  astar::aStarNodeListSortedRelativeTo(nodes, &from, 1);
  PlayWarpPuff(strategy, actor, &from);
  AddTransitionGoal(mind, kTransitionHidden);
}
DETIP_NATIVE(sub_82494A78, entityStrategyPinataAnimalIdSeedosWarpToPerimeter_meSetSubState);

}  // namespace detip::native::entity
