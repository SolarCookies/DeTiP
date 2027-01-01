// support_pinata_actor, native: queries and actions on a pinata actor that the entity code shares: the space it needs to
// stand, a safe place in a garden region, whether it can fight, warping it, and bursting or removing it.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_mind.h"
#include "game/astar/astar.h"
#include "game/avatar/avatar.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_attack_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/generator2/generator2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/variants/variant_traits.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kCloseScale = 1.25f;  // 0x821616CC
constexpr float kCloseMargin = 5.0f;  // 0x820E6E90

constexpr uint32_t kEventSpeciesDied = 383;
constexpr int32_t kCalloutExplode = 21;
constexpr int32_t kStrategyExplode = 1187;
constexpr uint32_t kStrategyFight = 1141;
constexpr uint32_t kMsgRegionChanged = 481;
constexpr uint32_t kJuiceFlagUnbroken = 0x10;
constexpr uint32_t kJuiceFlagExploded = 0x800000;
constexpr int32_t kSelectorWaitTimer = 1000;  // the selector's priority strategy timer an explosion sets

// The pinata states (avatarPinata_s.tagClass as the support code reads it): 0 normal, 2 hungry.
constexpr uint32_t kStateNormal = 0;
constexpr uint32_t kStateHungry = 2;

// The ruffians (tags 390 to 393 and 403) and the other tag that may always fight.
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagRuffianBoss = 403;
constexpr int32_t kTagAlwaysFights = 33;

constexpr int32_t kTagNull = 1;
constexpr uint8_t kSurfaceBlocked = 21;

// The surface tags by A* surface byte (0x820D37B8, 27 words): the tag of each ground kind, 1 (no tag) for most.
constexpr int32_t kSurfaceTags[] = {
    1, 1, 1, 0x29E, 0x299, 0x29C, 0x29B, 0x29F, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0x298, 0x29D, 0x29A, 0x2A0, 0x2A1, 0x2A2, 0x2A3, 0x2A4, 0x2A5,
};

bool IsRuffian(int32_t tag) {
  return tag >= kTagRuffianFirst && tag <= kTagRuffianLast;
}

// The juice's garden. Retail quirk: an actor without a juice reads its garden from address 0.
garden::gardenMain_s* JuiceGarden(avatar::avatarInst_s* actor) {
  return Juice(actor)->garden;
}

// The strategy set to the fight: through actorStrategyInstSetStrategyId when its actor is in a scene, else directly.
void SetStrategy(entity::entityStrategyPinataAnimalInst_s* strategy, uint32_t id) {
  if (StrategyActor(strategy)->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(AsActorStrategy(strategy), id);
  } else {
    strategy->_strategy.initialStrategyId = id;
  }
}

// The juice flags changed to `flags` when they differ; the hosting box tells the others (when checkScene is set, only
// while the juice's avatar is in a scene).
void SetJuiceFlags(avatar::avatarInst_s* actor, uint32_t flags, bool checkScene) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  if (flags == juice->props) {
    return;
  }
  juice->props = flags;
  if (!IsHosting()) {
    return;
  }
  avatar::avatarInst_s* avatar = juice->avatar;
  if (checkScene && avatar->scene == nullptr) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendProperty(avatar, flags);
}

void DestroyList(astar::aStarNodeList_s* list) {
  if (list != nullptr) {
    NodeListFree(list);
  }
}

// A directed command cleared, word by word as the original does.
void ClearDirectedCommand(entity::entityStrategyPinataAnimalDirectedCommand_s& command) {
  command.isSet = 0;
  command.target = nullptr;
  command.wp = {};
  command.reason = 0;
  command.expireTimer = 0.0f;
  command.pendingCount = 0;
}

}  // namespace

// supportPinataActorGetStandSpaceForFreeSpace(actor): the room the actor needs to stand: its size plus the length of
// its hit sphere's offset.
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor) {
  return pinataactor::StandSpace(&PinataBody(actor)->pinataBody.actorBody);
}
DETIP_NATIVE(sub_825582E8, supportPinataActorGetStandSpaceForFreeSpace);

// supportPinataActorExplodeAndReconstruct(actor): the actor bursts and will reform. Unless game events are off or this
// box is a client, its species is marked as having died and the event is sent. Its juice loses the unbroken flag and
// gains the exploded one (the hosting box sends both), the scene hears it was smashed, its happy meter events are
// cleared, the explode callout plays, the server box resets its directed commands and picks the explode strategy, and
// its accessories burst.
void supportPinataActorExplodeAndReconstruct(avatar::avatarInst_s* actor) {
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  if (game::gameEventsGetDisabled() == 0 && !IsClient()) {
    generator2::generator2Generator_s* generator = scene::scenePinataGetGenerator(app::appSceneGetPinata(actor->scene));
    generator2::generator2GeneratorSetSpeciesHasDied(generator, actor->_pinata.tag);
    game::gameEventSendCharacterFromTable(kEventSpeciesDied, 1, actor, nullptr, nullptr, 1);
  }
  SetJuiceFlags(actor, Juice(actor)->props & ~kJuiceFlagUnbroken, false);
  SetJuiceFlags(actor, Juice(actor)->props | kJuiceFlagExploded, true);
  supportPinataMsg_BroadcastToScene_AvatarSmashed(actor);
  ds::dsList2_s& events = body->_happyMeter.events;
  events.listSize = 0;
  events.top = events.base;
  entity::meRecalcHappyMeterValue(body->pinataBody.actorBody.actor, &body->_happyMeter);
  avatar::avatarCalloutExec(&actor->_callout, kCalloutExplode, nullptr, nullptr, actor, actor);
  if (!IsClient()) {
    ClearDirectedCommand(strategy->_directed.wanted);
    ClearDirectedCommand(strategy->_directed.current);
    strategy->_selector.priorityNextStrategy = kSelectorWaitTimer;
    entity::entityStrategyPinataSelectorTryToDo(strategy, kStrategyExplode, &strategy->_selector);
  }
  pinataactor::pinataactorAccessoryExplodeAll(actor);
}
DETIP_NATIVE(sub_82558368, supportPinataActorExplodeAndReconstruct);

// supportPinataActorGetNearestSafeInRegion(actor, out, region, unused, clearSpace): the free A* node of the garden
// region nearest the actor with room for it to stand (and, with clearSpace, not on blocked ground), adjusted and
// written to out. The actor stops blocking the A* while it looks. 1 when one was found.
uint32_t supportPinataActorGetNearestSafeInRegion(avatar::avatarInst_s* actor, ml::mlVec* out, int32_t region, uint32_t unused, uint32_t clearSpace) {
  static_cast<void>(unused);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  app::appScene_s* const scene = actor->scene;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(scene);
  const astar::aStarSurfaceTable_s* filter = &pathObject->aStarInstance->surfaces;
  const float radius = pinataactor::BodySize(&body->pinataBody.actorBody);
  const float standSpace = pinataactor::StandSpace(&body->pinataBody.actorBody);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  pinataobj::pinataobjAffectAStar(actor, 0);
  garden::gardenMain_s* garden = JuiceGarden(actor);
  scene::sceneRegionWorkspace_s* regions = app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
  ml::mlVec min;
  ml::mlVec max;
  scene::sceneRegionGetBoundingBoxXZ(regions, static_cast<uint32_t>(region), &min, &max);
  const scene::sceneRegion_s* regionEntry = nullptr;
  const auto* regionsEnd = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<uint8_t*>(regions->regionList.top));
  for (const auto* entry = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<uint8_t*>(regions->regionList.base)); entry < regionsEnd; ++entry) {
    if (static_cast<int32_t>(entry->regionId) == region) {
      regionEntry = entry;
      break;
    }
  }
  uint32_t found = 0;
  astar::aStarNodeList_s* cleared = nullptr;
  astar::aStarNodeList_s* pruned = nullptr;
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabUnoccupiedNodesXZBoxEx(astar, nullptr, nullptr, &min, &max, regionEntry, nullptr, 1, 0, standSpace, filter);
  if (nodes != nullptr) {
    astar::aStarData_s* data = astar->data;
    cleared = astar::aStarNodeListAlloc(data);
    meCollectClearNodes(cleared, nodes, astar, filter, radius);
    astar::aStarNodeList_s* candidates = cleared;
    if (clearSpace != 0) {
      pruned = astar::aStarNodeListAlloc(data);
      mePruneNodeListForClearSpace(pruned, cleared, garden);
      candidates = pruned;
    }
    if (!NodeListEmpty(candidates)) {
      astar::aStarNodeListQuickSortRelativeTo(candidates, &pos, 0.0f);
      const ml::mlVec* node = NodePosition(data, static_cast<uint32_t>(*NodeListBegin(candidates)) >> 1);
      *out = *node;
      supportPinataAStarNodeAdjustWp(out, out, 0, scene, standSpace);
      found = 1;
    }
  }
  pinataobj::pinataobjAffectAStar(actor, 1);
  DestroyList(nodes);
  DestroyList(cleared);
  DestroyList(pruned);
  return found;
}
DETIP_NATIVE(sub_82558510, supportPinataActorGetNearestSafeInRegion);

// supportPinataActorIsCloseEnough(actor, pos): 1 when pos lies within the actor's reach (its scaled radius times 1.25,
// plus 5) of the actor.
uint32_t supportPinataActorIsCloseEnough(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  ml::mlVec here;
  avatar::avatarPosGet(actor, &here);
  const float scaled = actor->_model.scale.z * actor->_extent.animatedCylinder.boundingSphereRadius;
  const float radius = scaled * actor->scale.z;
  const float distance = DistanceSq(here, *pos);
  const float reach = radius * kCloseScale + kCloseMargin;
  return distance < reach * reach ? 1u : 0u;
}
DETIP_NATIVE(sub_825587B8, supportPinataActorIsCloseEnough);

// supportPinataActorIsCloserToTargetThanDestinationIs(actor, target, destination): 1 unless the actor is farther from
// the target than the destination is.
uint32_t supportPinataActorIsCloserToTargetThanDestinationIs(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, const ml::mlVec* destination) {
  const float actorDistance = avatar::avatarPosGetDistanceToAvatarSqr(actor, target);
  ml::mlVec there;
  avatar::avatarPosGet(target, &there);
  const float distance = DistanceSq(there, *destination);
  return !(actorDistance > distance) ? 1u : 0u;
}
DETIP_NATIVE(sub_82558850, supportPinataActorIsCloserToTargetThanDestinationIs);

// supportPinataActorIsAvailableToFight(actor): whether the actor can be drawn into a fight. It must be normal or
// hungry, not eating, carried or otherwise busy, and free for interaction; a trapped or caught actor only counts when
// it is a ruffian. Unless it is a pest, a ruffian or tag 33, an actor that may not fight is out; a normal actor still
// cooling down from a fight is out. Then the juice's fightable bit decides (read from address 540 without a juice, as
// the original does).
uint32_t supportPinataActorIsAvailableToFight(avatar::avatarInst_s* actor) {
  const uint32_t state = actor->_pinata.tagClass;
  pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  entity::entityBodyPinataInst_s* firstBody = PinataBody(actor);
  if (state != kStateNormal && state != kStateHungry) {
    return 0;
  }
  for (const uint32_t flag : {kFlagBusy70, kFlagEating, kFlagBusy11, kFlagOnPath, kFlagBusy62}) {
    if (Flag(firstBody, flag) != 0) {
      return 0;
    }
  }
  if (supportPinataMsg_Send_IsAvailableForInteraction(actor) == 0) {
    return 0;
  }
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  if (Flag(body, kFlagTrapped) == 0) {
    const int32_t tag = actor->_pinata.tag;
    if (!IsRuffian(tag)) {
      return 0;
    }
    if (Flag(body, kFlagTrapped) == 0 && Flag(body, kFlagCaught) == 0) {
      return 0;
    }
  }
  const uint32_t nowState = actor->_pinata.tagClass;
  if ((nowState == kStateNormal || nowState == kStateHungry) && body != nullptr && Flag(body, kFlagMeetReady) == 0) {
    const int32_t tag = actor->_pinata.tag;
    if (supportPinataTagIsPest(tag) == 0 && !IsRuffian(tag) && tag != kTagRuffianBoss && tag != kTagAlwaysFights) {
      return 0;
    }
  }
  // The animal body's word at +2936 (isWildcard in the entity layout) holds the actor back while it is set.
  if (state == kStateNormal && actor->_pinata.tagClass == kStateNormal && reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(PinataBody(actor))->isWildcard != 0) {
    return 0;
  }
  if (modding::variants::VariantImmune(actor, modding::variants::Immunity::kFights)) {  // native only: a mod's variant
    return 0;
  }
  return juice->runtime.hasFlagsTo & 1u;
}
DETIP_NATIVE(sub_825588D0, supportPinataActorIsAvailableToFight);

// supportPinataActorTryToAttack(attacker, target, nextStrategy, scripted): when the target can fight, the scene's
// factory makes an attack controller of the two (with the strategy the attacker takes after it and whether it is
// scripted), both actors switch to the fight strategy and take it as their controller. Returns it, null for none.
obj::objInst_s* supportPinataActorTryToAttack(avatar::avatarInst_s* attacker, avatar::avatarInst_s* target, uint32_t nextStrategy, uint32_t scripted) {
  if (cheats::cheatsNoFights()) {  // native only: the cheat No Fights (game/cheats)
    return nullptr;
  }
  if (supportPinataActorIsAvailableToFight(target) == 0 || modding::variants::VariantImmune(attacker, modding::variants::Immunity::kFights)) {  // the attacker native only: a mod's variant
    return nullptr;
  }
  entity::scenecontrol::entitySceneControlPinataFactoryInst_s* factory = scene::scenePinataGetFactory(app::appSceneGetPinata(attacker->scene));
  if (factory == nullptr) {
    return nullptr;
  }
  obj::objParams_s* params = entity::scenecontrol::entitySceneControlPinataFactoryGetParams(factory, 0);
  auto* const attack = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataAttackParams_s*>(params);
  attack->attacker = attacker;
  attack->victim = target;
  attack->nextStrategy = nextStrategy;
  attack->scripted = scripted;
  obj::objInst_s* fight = entity::scenecontrol::entitySceneControlPinataFactoryAddNewObject(factory, params, 0);
  gl::glMemFree(params);
  if (fight != nullptr) {
    SetStrategy(AnimalStrategy(attacker), kStrategyFight);
    SetStrategy(AnimalStrategy(target), kStrategyFight);
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(attacker), AsAvatar(fight));
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(target), AsAvatar(fight));
  }
  return fight;
}
DETIP_NATIVE(sub_82558A20, supportPinataActorTryToAttack);

// supportPinataActorPosWarp(actor, pos): the actor moved to pos. When the garden region there is not the one it is
// meant for (3 trapped, 2 caught, else 1) it is told so (message 481: the region, the expected one).
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  actor::actorPosSet(actor, pos);
  const int32_t expected = BodyRegionKind(PinataBody(actor));
  const int32_t region = supportPinataAvatarGetGardenRegionAtPosition(actor);
  if (region != expected) {
    entity::entityMsgGardenRegion_s msg;
    obj::objMsgInit(&msg.msg, kMsgRegionChanged);
    msg.region = region;
    msg.previousRegion = static_cast<int32_t>(expected);
    SendMsg(actor, &msg.msg);
  }
  PinataBody(actor)->pinataBody.hit.sphere.validWp = 0;
}
DETIP_NATIVE(sub_82558B28, supportPinataActorPosWarp);

// supportPinataActorPanicSelfDestruct(actor): the actor removed at once unless it is carried, panicking, trapped or
// caught. 1 when it was.
uint32_t supportPinataActorPanicSelfDestruct(avatar::avatarInst_s* actor) {
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  if (Flag(body, kFlagOnPath) != 0 || Flag(body, kFlagHovers) != 0 || Flag(body, kFlagTrapped) != 0 || Flag(body, kFlagCaught) != 0) {
    return 0;
  }
  supportPinataActorSelfDestruct(actor);
  return 1;
}
DETIP_NATIVE(sub_82558BC0, supportPinataActorPanicSelfDestruct);

// supportPinataActorSelfDestruct(actor): the actor bursts into parts (when its model has a part set) and, unless it is
// in the scene's delete list already, is taken out of the scene. (The original asks for the position first and never
// uses it, and tests the model twice.)
void supportPinataActorSelfDestruct(avatar::avatarInst_s* actor) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  // The model's scenegraph (its runtime's type 0 unit) and its extended joints: the parts it bursts into.
  const db::dbModel_s* model = actor->_model.model;
  const scenegraph::dbScenegraph_s* parts = model != nullptr ? static_cast<const scenegraph::dbScenegraph_s*>(model->runtime->scenegraph) : nullptr;
  if (parts != nullptr && parts->numExtendedJoints != 0) {
    auto* params = static_cast<entity::entityAvatarFxExplodePartsParams_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entity::entityAvatarFxExplodePartsParams_s))));
    entity::entityAvatarFxExplodePartsParamsInit(params, actor);
    entity::ExplodePartsSetBurst(params, actor->_model.scale.z);
    obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
    gl::glMemFree(params);
  }
  if (actor->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(actor->tickTreeNode.childPtr, actor);
    scene::meRemoveInst(actor);
  }
}
DETIP_NATIVE(sub_82558C30, supportPinataActorSelfDestruct);

// supportPinataActorIsOnSurfaceWithPreference(actor, preference): 1 when the surface below the actor (the overridden
// one when there is an override) is of a tag whose place in its class is the preference.
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t preference) {
  const actor::actorBodySurface_s& surfaces = PinataBody(actor)->pinataBody.actorBody._surface;
  const uint8_t surface = surfaces.override.counter != 0 ? surfaces.override.type : surfaces.type;
  if (surface == 0) {
    return 0;
  }
  const int32_t tag = kSurfaceTags[surface];
  if (tag == kTagNull) {
    return 0;
  }
  const stats::statsActorCommon_s* stats = AvatarStats(actor);
  const uint32_t offset = stats::supportPinataTagClassifyGetOffsetFromStartOfClass(reinterpret_cast<const uint32_t*>(&stats->movement), tag);
  return offset == preference ? 1u : 0u;
}
DETIP_NATIVE(rex_supportPinataActorIsOnSurfaceWithPreference_82558D28, supportPinataActorIsOnSurfaceWithPreference);

// mePruneNodeListForClearSpace(out, nodes, garden): the nodes of the list whose ground is not blocked appended to out.
void mePruneNodeListForClearSpace(astar::aStarNodeList_s* out, const astar::aStarNodeList_s* nodes, garden::gardenMain_s* garden) {
  const uint16_t* end = NodeListEnd(nodes);
  for (const uint16_t* entry = NodeListBegin(nodes); entry < end; ++entry) {
    scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(garden::gardenMainGetScene(garden));
    const uint32_t index = static_cast<uint32_t>(*entry) >> 1;
    const ml::mlVec pos = *NodePosition(astar->data, index);
    if (scene::sceneAStarGetSurfaceTypeAtPosition(astar, &pos) == kSurfaceBlocked) {
      continue;
    }
    NodeListPush(out, static_cast<uint16_t>((index << 1) | (*entry & 1u)));
  }
}
DETIP_NATIVE(sub_82558DE0, mePruneNodeListForClearSpace);

}  // namespace detip::native::support
