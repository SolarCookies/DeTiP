// entity_strategy_pinata_animal_id_protectbaby, native: the strategy where a parent protects its baby in distress,
// fighting whoever harasses it and breaking whatever traps it (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_protectbaby.cpp).

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/astar/astar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/scene/scene_pinata.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

// The sub states.
constexpr int32_t kStateStart = 3;
constexpr int32_t kStateSmash = 8;
constexpr int32_t kStateConfront = 9;
constexpr int32_t kStateCheer = 24;
constexpr int32_t kStateChase = 37;
constexpr int32_t kStateSwap = 38;
constexpr int32_t kStateTaunt = 39;
constexpr int32_t kStateDisappointed = 40;
constexpr int32_t kStateNearTrapped = 51;
constexpr int32_t kStateAtTrapped = 52;
constexpr int32_t kStateFindObstruction = 60;
constexpr int32_t kStateChaseAgain = 87;

// The baby's distress (supportPinataMsg_Send_GetDistressedMask): harassed, trapped, caught.
constexpr uint32_t kDistressHarassed = 1;
constexpr uint32_t kDistressTrapped = 2;
constexpr uint32_t kDistressCaught = 4;

constexpr uint32_t kRelationParent = 3;  // the relation a baby's entry gives its parent
constexpr int32_t kTagUnbreakable = 757;
constexpr int32_t kSmashReleased = 4;
constexpr int32_t kMostSmashAttempts = 5;

constexpr int32_t kStrategyIdFight = 1125;
constexpr uint32_t kStrategyIdFighter = 1141;
constexpr int32_t kFactoryUnitFight = 1;   // the factory unit kind of a fight
constexpr int32_t kFightLastSwapMode = 6;  // past this mode the fight has started
constexpr uint32_t kRegionPerimeter = 3;

constexpr uint32_t kMsgBabySafe = 511;       // to the baby
constexpr uint32_t kMsgWillFight = 538;      // to the opponent: +4 itself, +8 answered nonzero when it fights back
constexpr uint32_t kMsgExclusionZone = 539;  // +4 the answer: the avatar's exclusion zone

// The baby search: any pinata class among the classes at 0x820DA098; the obstruction search: tag 1 with the search
// flags at 0x820E6E04.
constexpr scene::scenePinataSearchFlags_s kBabySearchFlags = {0x800, 4, 0};
constexpr scene::scenePinataSearchFlags_s kObstructionSearchFlags = {0, 4, 0};

constexpr float kScaredSeconds = 10.0f;      // 0x8210A9F4
constexpr float kDisappointMin = 2.0f;       // 0x820E6F80
constexpr float kDisappointMax = 8.0f;       // 0x82152408
constexpr float kNearTrappedScale = 2.5f;    // 0x820E75DC: body radii from the trapped baby
constexpr float kStandApartScale = 1.5f;     // 0x820F5AA8
constexpr float kAttackSearchRadius = 25.0f;   // 0x8212D030
constexpr float kTrappedSearchRadius = 100.0f;  // 0x8215C72C
constexpr float kExclusionWidth = 10.0f;     // 0x8210A9F4
constexpr float kExclusionClearWidth = -10.0f;  // 0x82BF7BFC
constexpr uint32_t kExclusionLift = 30;
constexpr uint32_t kExclusionRestore = 31;

// objMsg_e 538: whether the opponent fights back.
struct MsgWillFight_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> opponent;  // +0x04
  int32_t fightsBack;                  // +0x08
};

// objMsg_e 539: the avatar's exclusion zone.
struct MsgExclusionZone_s {
  obj::objMsg_s header;
  Ptr<astar::aStarNodeList_s> zone;  // +0x04
};

// The context of the obstruction search: the baby and the parent that breaks the obstruction.
struct ObstructionContext_s {
  Ptr<avatar::avatarInst_s> baby;
  Ptr<avatar::avatarInst_s> actor;
};

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  entityStrategyPinataAnimalIdProtectBaby_meSetSubState(strategy, static_cast<uint32_t>(state));
}

// Leaving a smash: the opponent asked for (the answer is dropped), the smash marked released and its assets freed.
void ReleaseSmash(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  support::supportPinataMsg_Send_GetOpponent(actor);
  strategy->_smash.mode = kSmashReleased;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
}

// How far a baby's parent hears it. Retail quirk: a baby without stats reads its range through guest address 0;
// natively that is taken as 0.
float HearingRange(avatar::avatarInst_s* baby) {
  stats::statsCommon_s* stats = AvatarStats(baby);
  return stats != nullptr ? *stats::statsActorAnimalGetParentHearingRange(stats) : 0.0f;
}

using pinataactor::StandSpace;

// The first perimeter region (type 3) of the scene of the actor's garden, or null.
const scene::sceneRegion_s* PerimeterRegion(avatar::avatarInst_s* actor) {
  scene::sceneRegionWorkspace_s* regions = app::appSceneGetRegions(garden::gardenMainGetScene(PinataActorOf(actor)->juice.garden));
  for (uint32_t i = 0; i < scene::sceneRegionWorkspaceGetCount(regions); ++i) {
    scene::sceneRegion_s* region = scene::sceneRegionWorkspaceGetRegion(regions, i);
    if (scene::sceneRegionGetRegionId(region) == kRegionPerimeter) {
      return region;
    }
  }
  return nullptr;
}

// The scene's A* workspace (+0xD4). actor_body_pending.h declares appSceneGetAStar with its own forward declared
// sceneAStar_s, which is this workspace.
scene::sceneAStarWorkspace_s* SceneAStar(app::appScene_s* scene) {
  return reinterpret_cast<scene::sceneAStarWorkspace_s*>(app::appSceneGetAStar(scene));
}

// The A* instance of the actor's path object (actor +908, its +32): its graph and the surfaces its searches cross.
astar::aStarInst_s* PathSearch(avatar::avatarInst_s* actor) {
  return scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject);
}

// The free node of nodes closest to pos, its position written to out: the nodes sorted by distance, both lists freed.
// 1.
uint32_t TakeClosestNode(avatar::avatarInst_s* actor, astar::aStarNodeList_s* nodes, const ml::mlVec* pos, ml::mlVec* out) {
  const astar::aStarData_s* data = PathSearch(actor)->data;
  astar::aStarNodeList_s* sorted = nullptr;
  support::supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(&sorted, nodes, pos, 0.0f);
  const uint32_t node = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(sorted->nodeList.base))) >> astar::kNodeListUnitNodeShift;
  *out = *reinterpret_cast<const ml::mlVec*>(static_cast<const uint8_t*>(data->nodes) + node * data->nodeStride);
  ds::dsList2Destruct(&nodes->nodeList);
  gl::glMemFree(nodes);
  ds::dsList2Destruct(&sorted->nodeList);
  gl::glMemFree(sorted);
  return 1;
}

// The avatar's exclusion zone asked for (message 539).
astar::aStarNodeList_s* ExclusionZone(avatar::avatarInst_s* avatar) {
  MsgExclusionZone_s msg{};
  obj::objMsgInit(&msg.header, kMsgExclusionZone);
  msg.zone = nullptr;
  SendToAvatar(avatar, &msg.header);
  return msg.zone;
}

}  // namespace

// entityStrategyPinataAnimalIdProtectBabyCanDo(strategy): 1 when the actor has babies, else 0.
float entityStrategyPinataAnimalIdProtectBabyCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t babies = support::supportPinataMsg_Send_GetBabyCount(Actor(strategy));
  return babies != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82485A70, entityStrategyPinataAnimalIdProtectBabyCanDo);

// entityStrategyPinataAnimalIdProtectBabyInit(strategy): the baby's distress asked for (and dropped), the start
// state, then the smash state reset.
void entityStrategyPinataAnimalIdProtectBabyInit(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataMsg_Send_GetDistressedMask(strategy->_protectBaby.baby);
  SetSubState(strategy, kStateStart);
  strategy->_smash.mode = 0;
  strategy->_smash.target = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_smash.loadUnit.unit);
}
DETIP_NATIVE(sub_82485BC8, entityStrategyPinataAnimalIdProtectBabyInit);

// entityStrategyPinataAnimalIdProtectBabyRelease(strategy) (name proposed, 82485FE8 has none in IDA): the smash
// released.
void entityStrategyPinataAnimalIdProtectBabyRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ReleaseSmash(strategy, Actor(strategy));
}
DETIP_NATIVE(sub_82485FE8, entityStrategyPinataAnimalIdProtectBabyRelease);

// meFindBabyInDistress(parent, candidate): the baby search's filter: whether the candidate's relations name the
// searching parent (as either avatar of an entry) with the parent relation (3), and the candidate is in distress.
// Stage 1 names the two the other way round.
static int32_t meFindBabyInDistress(void* parent, avatar::avatarInst_s* candidate) {
  const ds::dsList_s* relations = JuiceOf(candidate)->juiceRelations.units;
  const uint8_t* end = relations->top;
  for (const uint8_t* block = relations->base; block < end; block += relations->blockSize) {
    const auto* entry = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(block);
    if (static_cast<void*>(static_cast<avatar::avatarInst_s*>(entry->relative)) == parent || static_cast<void*>(static_cast<avatar::avatarInst_s*>(entry->owner)) == parent) {
      if (entry->type != kRelationParent) {
        return 0;
      }
      return support::supportPinataMsg_Send_GetDistressedMask(candidate) != 0 ? 1 : 0;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82486028, meFindBabyInDistress);

// meIsObstructionBreakableByActor(context, avatar): for an obstruction other than the baby and the parent of the
// context and not tag 757, the break attempts the parent needs (nonzero keeps it).
static int32_t meIsObstructionBreakableByActor(void* context, avatar::avatarInst_s* avatar) {
  const auto* search = static_cast<const ObstructionContext_s*>(context);
  if (static_cast<avatar::avatarInst_s*>(search->baby) == avatar || static_cast<avatar::avatarInst_s*>(search->actor) == avatar) {
    return 0;
  }
  if (support::supportPinataAvatarIsObstruction(avatar) == 0) {
    return 0;
  }
  if (avatar->_pinata.tag == kTagUnbreakable) {
    return 0;
  }
  // The original's r3 is still the zero it loaded for the result.
  return static_cast<int32_t>(support::supportPinataFightGetBreakAtemptsForObject(nullptr, search->actor, avatar));
}
DETIP_NATIVE(sub_82486878, meIsObstructionBreakableByActor);

// entityStrategyPinataAnimalIdProtectBabyIntendToDo(strategy): 1 when the animal finds a baby of its own in distress.
// A baby that is harassed or caught must also be within its hearing range, else 0.
float entityStrategyPinataAnimalIdProtectBabyIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t anyClass = 0;
  float distance = 0.0f;
  // The original passes the distance's address in its unused r10 as well.
  avatar::avatarInst_s* baby = scene::meFindClose(actor->scene, actor, nullptr, 1, scene::meMatchPinataClass, &anyClass, &kBabySearchFlags, 0, 0.0f, &distance, 1, meFindBabyInDistress, actor, nullptr);
  strategy->_protectBaby.baby = baby;
  if (baby == nullptr) {
    return 0.0f;
  }
  const uint32_t distress = support::supportPinataMsg_Send_GetDistressedMask(baby);
  if ((distress & kDistressHarassed) != 0 || (distress & kDistressCaught) != 0) {
    const float distanceSqr = avatar::avatarPosGetDistanceToAvatarSqr(actor, strategy->_protectBaby.baby);
    const float reach = HearingRange(strategy->_protectBaby.baby);
    if (distanceSqr > reach * reach) {
      return 0.0f;
    }
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82485AC0, entityStrategyPinataAnimalIdProtectBabyIntendToDo);

// entityStrategyPinataAnimalIdProtectBabyTick(strategy): with no baby left the animal picks something else. Otherwise
// by sub state: at the start it reacts to the baby's distress (trapped: find what traps it, caught: chase the catcher,
// harassed: chase the harasser once within half its hearing range); the chases end close enough to the opponent (the
// fight settings' range) in the swap or the taunt; the smash goes on until it is done (cheer) or has failed more than
// five times (walk up to the baby); the walks end disappointed, and the disappointment starts again once its goals run
// out.
void entityStrategyPinataAnimalIdProtectBabyTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* baby = strategy->_protectBaby.baby;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (baby == nullptr) {
    DoSomething(strategy);
    return;
  }
  uint32_t result = 0;
  switch (strategy->subState) {
    case kStateStart: {
      const uint32_t distress = support::supportPinataMsg_Send_GetDistressedMask(baby);
      if ((distress & kDistressTrapped) != 0) {
        SetSubState(strategy, kStateFindObstruction);
      }
      if ((distress & kDistressCaught) != 0) {
        SetSubState(strategy, kStateChaseAgain);
        return;
      }
      if ((distress & kDistressHarassed) == 0) {
        return;
      }
      const float distanceSqr = avatar::avatarPosGetDistanceToAvatarSqr(actor, baby);
      const float range = HearingRange(baby) * 0.5f;
      if (distanceSqr > range * range) {
        return;
      }
      SetSubState(strategy, kStateChase);
      return;
    }
    case kStateSmash:
      if (entityStrategyPinataAnimalSmashTick(strategy, &result) != 0) {
        if (result == 0) {
          DoSomething(strategy);
          return;
        }
        SetSubState(strategy, kStateCheer);
      }
      if (strategy->_smash.attempts > kMostSmashAttempts) {
        SetSubState(strategy, kStateAtTrapped);
      }
      return;
    case kStateCheer:
      DoSomething(strategy);
      return;
    case kStateChase:
    case kStateChaseAgain: {
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0 && result == 0) {
        DoSomething(strategy);
        return;
      }
      avatar::avatarInst_s* owner = Actor(strategy);
      const float distance = avatar::avatarPosGetDistanceToAvatar(owner, strategy->_protectBaby.baby);
      // The fight settings' swapRange: how close the parent has to be to its baby's opponent to take its place.
      const support::supportPinataFightGlobal_s* fightGlobal = scene::scenePinataGetFightGlobal(app::appSceneGetPinata(owner->scene));
      if (distance > fightGlobal->swapRange) {
        return;
      }
      const int32_t now = strategy->subState;
      if (now == kStateChase) {
        SetSubState(strategy, kStateSwap);
      } else if (now == kStateChaseAgain) {
        SetSubState(strategy, kStateTaunt);
      }
      return;
    }
    case kStateTaunt:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateConfront);
      }
      return;
    case kStateDisappointed:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateDisappointed);
      }
      return;
    case kStateNearTrapped:
    case kStateAtTrapped:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        SetSubState(strategy, kStateDisappointed);
      }
      return;
    case kStateFindObstruction:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result != 0) {
        SetSubState(strategy, kStateSmash);
        return;
      }
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82485C18, entityStrategyPinataAnimalIdProtectBabyTick);

// meFindAttackPosition(actor, target, from, out): a free node near the point past the target, seen from `from`, at the
// actor's stand apart distance times 1.5 (the target itself when the two stand on the same spot), within 25 of it.
// 1 with the node's position in out, else 0.
static uint32_t meFindAttackPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, avatar::avatarInst_s* from, ml::mlVec* out) {
  const float apart = support::supportPinataFightGetStandApartDistance(actor);
  app::appScene_s* scene = actor->scene;
  ml::mlVec fromPos;
  ml::mlVec targetPos;
  avatar::avatarPosGet(from, &fromPos);
  avatar::avatarPosGet(target, &targetPos);
  ml::mlVec delta = targetPos - fromPos;
  if (!(Length(delta) == 0.0f)) {
    delta *= ml::mlFastInvSqrt(LengthSq(delta)) * apart * kStandApartScale;
  }
  const ml::mlVec point = targetPos + delta;
  const float space = StandSpace(ActorBody(actor));
  const scene::sceneRegion_s* region = PerimeterRegion(actor);
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabUnoccupiedNodes(SceneAStar(scene), nullptr, &targetPos, &point, 0.0f, kAttackSearchRadius, region, nullptr, 0, 0, space, &PathSearch(actor)->surfaces);
  if (nodes == nullptr || nodes->nodeList.listSize == 0) {
    return 0;
  }
  return TakeClosestNode(actor, nodes, &point, out);
}
DETIP_NATIVE(sub_824868F8, meFindAttackPosition);

// meFindClosePositionToTrapped(actor, trapped, out, radius): a free node within radius to 100 of the trapped avatar,
// the trapped avatar's exclusion zone lifted for the search (by 10, then lowered by 10 again). 1 with the node's
// position in out, else 0. The original runs the unoccupied node grab of sceneAStarListGrabUnoccupiedNodes inline,
// from and around the trapped avatar.
static uint32_t meFindClosePositionToTrapped(avatar::avatarInst_s* actor, avatar::avatarInst_s* trapped, ml::mlVec* out, float radius) {
  app::appScene_s* scene = actor->scene;
  ml::mlVec trappedPos;
  avatar::avatarPosGet(trapped, &trappedPos);
  // The original's r7 is a leftover the callee does not read.
  support::supportPinataAStarDoExclusionZoneLine(scene, ExclusionZone(trapped), 0, kExclusionLift, 0, kExclusionWidth);
  const float space = StandSpace(ActorBody(actor));
  const scene::sceneRegion_s* region = PerimeterRegion(actor);
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabUnoccupiedNodes(SceneAStar(scene), nullptr, &trappedPos, &trappedPos, radius, kTrappedSearchRadius, region, nullptr, 1, 0, space, &PathSearch(actor)->surfaces);
  support::supportPinataAStarDoExclusionZoneLine(scene, ExclusionZone(trapped), 0, kExclusionRestore, 0, kExclusionClearWidth);
  if (nodes == nullptr || nodes->nodeList.listSize == 0) {
    return 0;
  }
  return TakeClosestNode(actor, nodes, &trappedPos, out);
}
DETIP_NATIVE(sub_82486B88, meFindClosePositionToTrapped);

// meSwapMeWithBaby(strategy, baby): in the fight the scene's factory made (its first unit of kind 1), when it has not
// gone past mode 6 and the baby is one of its fighters, the animal takes the baby's place: the fight restarts with the
// animal instead, the animal becomes a fighter (strategy 1141) controlled by the fight, and joins its audience. With no
// fight, or the baby not in it, the animal walks up to the baby (51).
static void meSwapMeWithBaby(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* baby) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataFactoryInst_s* factory = scene::scenePinataGetFactory(app::appSceneGetPinata(baby->scene));
  if (factory == nullptr) {
    return;
  }
  scenecontrol::entitySceneControlPinataFight2Inst_s* fight = nullptr;
  const ds::dsList2_s& units = factory->sceneControlList;
  const uint8_t* end = units.top;
  for (const uint8_t* block = units.base; block < end; block += units.blockSize) {
    const auto* unit = reinterpret_cast<const scenecontrol::entitySceneControlPinataFactoryUnit_s*>(block);
    if (unit->id == kFactoryUnitFight) {
      fight = reinterpret_cast<scenecontrol::entitySceneControlPinataFight2Inst_s*>(static_cast<obj::objInst_s*>(unit->control));
      break;
    }
  }
  if (fight == nullptr) {
    SetSubState(strategy, kStateNearTrapped);
    return;
  }
  if (static_cast<int32_t>(fight->mode) > kFightLastSwapMode) {
    return;
  }
  avatar::avatarInst_s* fighters[2];
  uint32_t swapped = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* fighter = fight->fighter[i].actor;
    if (baby == fighter) {
      swapped = 1;
      fighters[i] = actor;
    } else {
      fighters[i] = fighter;
    }
  }
  if (swapped == 0) {
    SetSubState(strategy, kStateNearTrapped);
    return;
  }
  scenecontrol::entityScenecontrolPinataFight2LogicResetFight(fight, fighters[0], fighters[1], 0);
  actor::actorStrategyInst_s* own = actor::ActorOf(actor)->strategy;
  if (static_cast<avatar::avatarInst_s*>(own->actor)->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(own, kStrategyIdFighter);
  } else {
    own->initialStrategyId = kStrategyIdFighter;
  }
  // The fight is the animal's controller (the controller field holds the scene controller as an avatar).
  entityStrategyPinataAnimalControllerSet(ActorStrategy(actor), reinterpret_cast<avatar::avatarInst_s*>(fight));
  scenecontrol::entitySceneControlPinataFightAudienceInst_s* audience = fight->audienceController;
  if (audience == nullptr) {
    return;
  }
  scenecontrol::meRegisterAudienceMember(audience, actor);
  scenecontrol::meAcceptInvite(audience, actor);
}
DETIP_NATIVE(sub_82486E30, meSwapMeWithBaby);

// entityStrategyPinataAnimalIdProtectBaby_meSetSubState(strategy, state): leaving 8 releases the smash. 8 smashes the
// obstruction trapping the baby (or picks something else); 9 fights the baby's opponent, the baby joining the fight's
// audience, or when it will not fight scares off the smaller of the two; 24 tells the baby it is safe and cheers; 37
// and 87 chase the opponent; 38 swaps places with the baby; 39 taunts the opponent when it fights back, else goes near
// the baby (51); 40 looks disappointed and waits two to eight seconds; 51 and 52 walk up to the trapped baby (2.5 radii
// away, or right up to it); 60 finds the obstruction around the baby and a spot to attack it from (52 when there is
// none).
void entityStrategyPinataAnimalIdProtectBaby_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* baby = strategy->_protectBaby.baby;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState == kStateSmash) {
    ReleaseSmash(strategy, actor);
  }
  strategy->subState = static_cast<int32_t>(state);
  switch (static_cast<int32_t>(state)) {
    case kStateSmash: {
      avatar::avatarInst_s* obstruction = strategy->_protectBaby.smashTarget;
      if (obstruction != nullptr) {
        strategy->_smash.target = obstruction;
        if (entityStrategyPinataAnimalSmashBegin(strategy) != 0) {
          return;
        }
      }
      DoSomething(strategy);
      return;
    }
    case kStateConfront: {
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(baby);
      obj::objInst_s* started = support::supportPinataAnimalTryToFight(actor, opponent, kStrategyIdFight);
      if (started != nullptr) {
        scenecontrol::entitySceneControlPinataFightAudienceInst_s* audience = reinterpret_cast<scenecontrol::entitySceneControlPinataFight2Inst_s*>(started)->audienceController;
        if (audience != nullptr) {
          scenecontrol::meRegisterAudienceMember(audience, baby);
          scenecontrol::meAcceptInvite(audience, baby);
        }
        return;
      }
      const uint32_t opponentSize = support::supportPinataMsg_Send_GetLogicalSize(opponent);
      ml::mlVec pos;
      if (static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor)) < static_cast<int32_t>(opponentSize)) {
        avatar::avatarPosGet(opponent, &pos);
        support::supportPinataMsg_Send_SetScared(actor, &pos, opponent, 1, kScaredSeconds);
      } else {
        avatar::avatarPosGet(actor, &pos);
        support::supportPinataMsg_Send_SetScared(opponent, &pos, actor, 1, kScaredSeconds);
      }
      return;
    }
    case kStateCheer: {
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgBabySafe);
      SendToAvatar(strategy->_protectBaby.baby, &msg);
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    }
    case kStateChase:
    case kStateChaseAgain: {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 1);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(baby);
      if (opponent == nullptr) {
        DoSomething(strategy);
        return;
      }
      entityStrategyPinataAnimalMoveToActorX(&context, opponent);
      return;
    }
    case kStateSwap:
      meSwapMeWithBaby(strategy, baby);
      return;
    case kStateTaunt: {
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(baby);
      MsgWillFight_s msg{};
      obj::objMsgInit(&msg.header, kMsgWillFight);
      msg.opponent = opponent;
      msg.fightsBack = 0;
      SendToAvatar(opponent, &msg.header);
      if (msg.fightsBack == 0) {
        SetSubState(strategy, kStateNearTrapped);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(support::supportPinataMsg_Send_GetOpponent(baby), &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddTransitionGoal(mind, kTransitionTaunt);
      return;
    }
    case kStateDisappointed:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      AddWaitGoal(mind, kDisappointMin, kDisappointMax);
      return;
    case kStateNearTrapped:
    case kStateAtTrapped: {
      float radius = 0.0f;
      if (static_cast<int32_t>(state) == kStateNearTrapped) {
        actor::actorBodyInst_s* body = ActorBody(actor);
        radius = body->actor->scale.z * body->radius * kNearTrappedScale;
      }
      // The original moves to the position whether or not the search found one; a failed search leaves its local
      // unset, here zero.
      ml::mlVec pos = {0.0f, 0.0f, 0.0f};
      meFindClosePositionToTrapped(actor, strategy->_protectBaby.baby, &pos, radius);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.urgency = 1.0f;
      meMoveToPosition(&context, &pos);
      return;
    }
    case kStateFindObstruction: {
      ObstructionContext_s context{};
      context.baby = baby;
      context.actor = Actor(strategy);
      float distance = 0.0f;
      // Retail quirk: the original passes its position local, not yet set, as the search's centre; natively the
      // search measures from the baby (no centre given).
      avatar::avatarInst_s* obstruction = scene::scenePinataSearchFindClosestPinataTagCustom(baby->scene, baby, nullptr, 1, 0, &distance, &kObstructionSearchFlags, meIsObstructionBreakableByActor, 0.0f, &context);
      strategy->_protectBaby.smashTarget = obstruction;
      ml::mlVec pos = {0.0f, 0.0f, 0.0f};
      if (obstruction == nullptr || meFindAttackPosition(actor, obstruction, baby, &pos) == 0) {
        SetSubState(strategy, kStateAtTrapped);
        return;
      }
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 1);
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.urgency = kStandApartScale;
      meMoveToPosition(&move, &pos);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824860D0, entityStrategyPinataAnimalIdProtectBaby_meSetSubState);

}  // namespace detip::native::entity
