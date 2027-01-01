// entity mind pinata animal inst, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_inst.cpp): the animal mind instance: its construction and destruction, the surfaces it will
// cross, and its save.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_gates.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_astaroverlay.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_sfx.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_stuck.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

// The blocks the lists grow by.
constexpr int32_t kStuckContactsGrowBy = 4;
constexpr int32_t kGatesGrowBy = 8;
constexpr int32_t kPathIgnoreGrowBy = 4;

// The trapped test's count down when it restarts.
constexpr int32_t kTrapCountDownStart = 3;

// The avatar kinds (their pinata tag class, unnamed in the beta) that may stay out of the garden: a plain animal (0)
// and one without a map (2).
constexpr uint32_t kKindAnimal = 0;
constexpr uint32_t kKindNoMap = 2;

// pinataactorBody flag 80 (+0x460): the pinata wants to live in the garden.
constexpr uint32_t kFlagWantResident = 80;

// The surface types (SurfaceTypeMask_e bits) and the tags the costs take.
constexpr uint32_t kSurfaceTypes = 27;
constexpr int32_t kTagNull = 1;
constexpr int32_t kTagClassNone = 46;
constexpr uint32_t kTagSurfaceBoundary = 672;  // supportPinataTag_Surface_boundary
constexpr uint32_t kSurfaceMaskBoundary = 0x200000;
constexpr uint32_t kSurfaceMaskExterior = 0x400000;

// A movement stats word per surface tag of a class, from the movement's word 91 (its surface preferences, +364).
constexpr uint32_t kSurfacePreferencesWord = 91;
constexpr int32_t kPreferenceReluctant = 2;
constexpr float kReluctantCost = 10.0f;  // 0x8210A9F4

// The node types of the save.
constexpr uint32_t kNodePathIgnore = 0xFFFF9472u;  // entityMindPinataAnimalPathIgnore_s
constexpr uint32_t kNodeStuck = 0xFFFF9474u;       // entityMindPinataAnimalStuckInst_s
constexpr uint32_t kNodeGate = 0xFFFF9471u;        // entityMindPinataAnimalGateInst_s
constexpr uint32_t kNodeAStarNodeList = 13008;     // aStarNodeList_s

// The actor's movement stats (pinataobjGetStats on its team data, inlined), null without stats.
const stats::statsActorMovement_s* MovementStats(avatar::avatarInst_s* actor) {
  const stats::statsActorAnimal_s* const stats = JuiceStats(JuiceOf(actor));
  return stats != nullptr ? &stats->actorCommon.movement : nullptr;
}

// The A* search of the actor's path object, null without one.
astar::aStarInst_s* ActorAStar(avatar::avatarInst_s* actor) {
  scene::scenePathObject_s* const pathObject = actor->_pathObject.pathObject;
  if (pathObject == nullptr) {
    return nullptr;
  }
  return pathObject->aStarInstance;
}

// Native only: whether an animal is where it crosses every ground. The game's trap areas are visited by the species that like
// their ground alone (51 of the 119 keep off sand, 67 off snow), but a mod's trap area may be visited by any species.
bool CrossesEveryGround(const avatar::avatarInst_s* actor) {
  return actor->scene != nullptr && app::IsModTrapArea(app::appSceneGetThreadId(actor->scene));
}

// An A* node list the mind points to, which a read makes again (SerialiseOwnedStructure): a read stream (or its stub)
// finds the list's node and, when there is one, makes the list cleared, reads it in and points `field` at it; any
// other stream writes the list `field` points to, if there is one.
void SerialiseNodeList(serialise::serialiseStream_s* stream, Ptr<astar::aStarNodeList_s>* field, const char* name) {
  using namespace serialise;
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, kNodeAStarNodeList, name, 1);
    if (node == nullptr) {
      return;
    }
    astar::aStarNodeList_s* const list = static_cast<astar::aStarNodeList_s*>(gl::glMemAllocCleared(sizeof(astar::aStarNodeList_s)));
    serialiseStreamReadBeginStructureX2(stream, node, list, name, kNodeAStarNodeList);
    *field = list;
    astar::aStarNodeList_Serialise(stream, list);
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  astar::aStarNodeList_s* const list = *field;
  if (list == nullptr) {
    return;
  }
  serialiseStreamWriteBeginStructureX(stream, list, name, kNodeAStarNodeList, 1);
  astar::aStarNodeList_Serialise(stream, list);
  serialiseStreamRW_EndStructureX2(stream);
}

// A node list the mind made let go: its blocks, then the list.
void FreeNodeList(Ptr<astar::aStarNodeList_s>* field) {
  astar::aStarNodeList_s* const list = *field;
  if (list != nullptr) {
    ds::dsList2Destruct(&list->nodeList);
    gl::glMemFree(list);
    *field = nullptr;
  }
}

}  // namespace

// _entityMindPinataAnimalInstConstruct(mind, params, fromStream): a new animal mind takes its alert distances, its
// eyesight from the stats, its sounds, influence map settings, trapped, stuck and gate state from the parameters
// (their constructs inlined, the sounds' called); every animal mind of this box keeps its ignored paths
// (entityMindPinataAnimalPathIgnoreConstruct, inlined). An animal without stats sees 0 far, what the original reads
// from low guest memory. Always succeeds.
int32_t _entityMindPinataAnimalInstConstruct(entityMindPinataAnimalInst_s* mind, const entityMindPinataAnimalParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    avatar::avatarInst_s* const actor = AnimalActor(mind);
    mind->alertDistanceMin = params->alertDistanceMin;
    mind->memoryHome = nullptr;
    mind->alertDistanceMax = params->alertDistanceMax;
    const stats::statsActorAnimal_s* const stats = JuiceStats(JuiceOf(actor));
    const float eyesight = stats != nullptr ? stats::statsActorGetEyesightRange(&stats->actorCommon) : 0.0f;
    mind->previousSurface = 0;
    mind->_eyesight.range = eyesight;
    mind->_eyesight.rangeSqr = eyesight * eyesight;
    entityMindPinataAnimalSfxConstruct(mind, params);
    // entityMindPinataAnimalIMapConstruct
    mind->_imap.aStarNodesPerCellSide = params->aStarNodesPerCellSide;
    mind->_imap.propagationCutoffValue = params->propagationCutoffValue;
    mind->_imap.falloffFood = params->falloffFood;
    mind->_imap.mapHandle = 0xFFFFFFFFu;
    mind->_imap.falloffFriendFoe = params->falloffFriendFoe;
    // entityMindPinataAnimalTrappedConstruct
    mind->_trapped.enabledRefCount = 1;
    mind->_trapped.trapNodes = nullptr;
    mind->_trapped.loadBalanceKey = 0;
    mind->_trapped.trapCountDown = kTrapCountDownStart;
    mind->_trapped.isOvercrowded = 0;
    // entityMindPinataAnimalStuckConstruct
    ds::dsList2ConstructX(&mind->_stuck.persistentContacts, sizeof(entityMindPinataAnimalStuckContact_s), kStuckContactsGrowBy, 0);
    mind->_stuck.mode = 0;
    mind->_stuck.waitingForAvatar = nullptr;
    mind->_stuck.failTimer = 0.0f;
    mind->_stuck.persistentContacts.top = mind->_stuck.persistentContacts.base;
    mind->_stuck.persistentContacts.listSize = 0;
    // entityMindPinataAnimalGatesConstruct
    ds::dsList2ConstructX(&mind->_gates.gateList, sizeof(entityMindPinataAnimalGateInst_s), kGatesGrowBy, 0);
  }
  if (IsLocal(AnimalActor(mind))) {
    ds::dsList2ConstructX(&mind->_pathIgnore.list, sizeof(entityMindPinataAnimalPathIgnoreEntry_s), kPathIgnoreGrowBy, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_82396250, _entityMindPinataAnimalInstConstruct);

// _entityMindPinataAnimalInstDestruct(mind): what the animal mind holds let go (the trapped, sound, influence map, path
// ignore, stuck and gate destructs, inlined): the trapped node lists freed, the sound bank's asset closed, the map
// destroyed with its A* overlay and the overlay's weights, and the lists of ignored paths (on this box), stuck contacts
// and gates.
void _entityMindPinataAnimalInstDestruct(entityMindPinataAnimalInst_s* mind) {
  FreeNodeList(&mind->_trapped.trapNodes);
  FreeNodeList(&mind->_trapped.overcrowdNodes);
  const entityMindPinataAnimalSfxDatabase_s* const sounds = mind->_sfx.data;
  if (sounds != nullptr) {
    asset::assetManCloseData(sounds);
    mind->_sfx.data = nullptr;
  }
  const uint32_t map = mind->_imap.mapHandle;
  if (static_cast<int32_t>(map) != -1) {
    imap::imapSystemDestroyIMap(map);
    mind->_imap.mapHandle = 0xFFFFFFFFu;
  }
  entityMindPinataAnimalIMapAStarOverlay_s* const overlay = &mind->_imap.aStarOverlay;
  entityMindPinataAnimalIMapAStarOverlay_meCleanMapAndDependents(overlay);
  imap::imapCombineInfluenceWeight_s* const weights = overlay->influenceWeightArray;
  if (weights != nullptr) {
    gl::glMemFree(weights);
    overlay->influenceWeightArray = nullptr;
  }
  if (IsLocal(AnimalActor(mind))) {
    ds::dsList2Destruct(&mind->_pathIgnore.list);
  }
  ds::dsList2Destruct(&mind->_stuck.persistentContacts);
  ds::dsList2Destruct(&mind->_gates.gateList);
}
DETIP_NATIVE(sub_82396398, _entityMindPinataAnimalInstDestruct);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, willCross): whether the animal crosses the surfaces it
// is reluctant on; the A* surface costs are set again from it, from whether it crosses the boundary surface, and from
// whether it may leave the garden (an animal of kind 0 or 2 that does not want to be resident; any other may not).
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t willCross) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  mind->willCrossReluctantSurfaces = willCross;
  // supportPinataMsg_Send_GetResident, inlined
  const uint32_t kind = actor->_pinata.tagClass;
  uint32_t resident = 1;
  if (kind == kKindAnimal || kind == kKindNoMap) {
    const actor::actorBodyInst_s* const body = ActorPart(actor)->body;
    if (body != nullptr) {
      resident = PinataBodyFlag(EntityPinataBodyOf(body), kFlagWantResident);
    }
  }
  const uint32_t boundary = entityMindPinataAnimalInstGetWillCrossBoundarySurface(mind);
  entityMindPinataAnimal_meAdjustSurfaceCosts(mind, willCross, boundary, resident == 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_82396488, entityMindPinataAnimalInstSetWillCrossReluctantSurfaces);

// entityMindPinataAnimalInstSetReluctantSurfaceCosts(mind, willCross): each of the 27 surface types the animal's
// movement stats mark reluctant (2) costs 10 when it will cross such surfaces, else 0. An animal without stats marks
// none, what the original reads from low guest memory. The preference is read at its tag's place in its class, which
// the original does not bound.
void entityMindPinataAnimalInstSetReluctantSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCross) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  astar::aStarInst_s* const aStar = ActorAStar(actor);
  if (aStar == nullptr) {
    return;
  }
  if (CrossesEveryGround(actor)) {
    willCross = 1;
  }
  const int32_t* const movement = reinterpret_cast<const int32_t*>(MovementStats(actor));
  float* const costs = aStar->surfaces.costs;
  for (uint32_t surface = 0; surface < kSurfaceTypes; ++surface) {
    const int32_t tag = support::supportPinataSurfaceGetTagFromType(surface);
    if (tag == kTagNull) {
      continue;
    }
    const int32_t tagClass = support::supportPinataTagClassify(tag);
    const int32_t first = tagClass == kTagClassNone ? 1 : support::supportPinataTagClassFirstTag(tagClass);
    const uint32_t index = static_cast<uint32_t>(tag - first + 0xFFFF) & 0xFFFFu;
    const int32_t preference = movement != nullptr ? movement[index + kSurfacePreferencesWord] : 0;
    if (preference != kPreferenceReluctant) {
      continue;
    }
    costs[surface] = willCross != 0 ? kReluctantCost : 0.0f;
  }
}
DETIP_NATIVE(sub_823964F8, entityMindPinataAnimalInstSetReluctantSurfaceCosts);

// entityMindPinataAnimalInstGetWillCrossBoundarySurface(mind): whether the animal's A* search lets it cross the
// boundary surface (its cost there is not 0, supportPinataAStarIsSurfaceSolid inlined); 0 without a search.
uint32_t entityMindPinataAnimalInstGetWillCrossBoundarySurface(entityMindPinataAnimalInst_s* mind) {
  const astar::aStarInst_s* const aStar = ActorAStar(AnimalActor(mind));
  if (aStar == nullptr) {
    return 0;
  }
  const uint32_t type = support::supportPinataSurfaceGetTypeFromTag(kTagSurfaceBoundary) & 0xFFu;
  return aStar->surfaces.costs[type] == 0.0f ? 0u : 1u;
}
DETIP_NATIVE(sub_823965F8, entityMindPinataAnimalInstGetWillCrossBoundarySurface);

// entityMindPinataAnimal_meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior): the
// animal's A* surface costs for each of the 27 surface types from its movement stats, with the boundary surface
// allowed or avoided and the exterior avoided unless it may cross it; then the costly transitions applied. An animal
// without stats configures nothing but still applies the transitions.
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  uint32_t allowed = 0;
  uint32_t avoided = 0;
  if (willCrossBoundary != 0) {
    allowed = kSurfaceMaskBoundary;
  } else {
    avoided = kSurfaceMaskBoundary;
  }
  if (willCrossExterior == 0) {
    avoided |= kSurfaceMaskExterior;
  }
  astar::aStarInst_s* const aStar = ActorAStar(actor);
  if (aStar == nullptr) {
    return;
  }
  if (CrossesEveryGround(actor)) {
    willCrossReluctant = 1;
  }
  const stats::statsActorMovement_s* const movement = MovementStats(actor);
  if (movement != nullptr) {
    const uint32_t reluctant = willCrossReluctant == 0 ? 1u : 0u;
    for (uint32_t surface = 0; surface < kSurfaceTypes; ++surface) {
      support::supportPinataAStarConfigureSurfaceCostAll(aStar, aStar->surfaces.costs, movement, surface, support::supportPinataSurfaceGetTagFromType(surface), reluctant, avoided, allowed);
    }
  }
  support::supportPinataAStarApplySurfaceCostlyTransitions(aStar);
}
DETIP_NATIVE(sub_823966A0, entityMindPinataAnimal_meAdjustSurfaceCosts);

// entityMindPinataAnimalInst_Serialise(stream, mind): the animal mind (504 bytes on the guest): its path ignore (an
// empty structure), alert distances, sfx, pickup, eyesight, influence map settings, stuck state, the surfaces it will
// cross, its trapped state (the trap and overcrowd node lists, made again on a read), its memory of home, target and
// the gates it uses. Returns 1.
int32_t entityMindPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalInst_s* mind) {
  using namespace serialise;
  SetSize(stream, sizeof(entityMindPinataAnimalInst_s));
  SerialiseMember(stream, &mind->_pathIgnore, sizeof(mind->_pathIgnore), "_pathIgnore", kNodePathIgnore, 1, [&] { SetSize(stream, sizeof(mind->_pathIgnore)); });
  RWFloat(stream, &mind->alertDistanceMin, "alertDistanceMin");
  RWFloat(stream, &mind->alertDistanceMax, "alertDistanceMax");
  SerialiseSubStructure(stream, &mind->_sfx, sizeof(mind->_sfx), "_sfx", [&] {
    SetSize(stream, sizeof(mind->_sfx));
    RWPointer(stream, &mind->_sfx.data, "data");
    RWInt(stream, &mind->_sfx.numSounds, "numSounds");
    RWFloat(stream, &mind->_sfx.timer, "timer");
  });
  SerialiseSubStructure(stream, &mind->pickupOk, sizeof(mind->pickupOk), "_pickup", [&] {
    SetSize(stream, sizeof(mind->pickupOk));
    RWInt(stream, &mind->pickupOk, "ok");
  });
  SerialiseSubStructure(stream, &mind->_eyesight, sizeof(mind->_eyesight), "_eyesight", [&] {
    SetSize(stream, sizeof(mind->_eyesight));
    RWFloat(stream, &mind->_eyesight.range, "range");
    RWFloat(stream, &mind->_eyesight.rangeSqr, "rangeSqr");
  });
  SerialiseSubStructure(stream, &mind->_imap, sizeof(mind->_imap), "_imap", [&] {
    SetSize(stream, sizeof(mind->_imap));
    RWFloat(stream, &mind->_imap.aStarNodesPerCellSide, "aStarNodesPerCellSide");
    RWFloat(stream, &mind->_imap.propagationCutoffValue, "propagationCutoffValue");
    constexpr uint32_t kFalloffConstantsSize = 2 * sizeof(float);
    SerialiseSubStructure(stream, &mind->_imap.falloffFood, kFalloffConstantsSize, "falloffConstants", [&] {
      SetSize(stream, kFalloffConstantsSize);
      RWFloat(stream, &mind->_imap.falloffFood, "food");
      RWFloat(stream, &mind->_imap.falloffFriendFoe, "friendFoe");
    });
  });
  SerialiseMember(stream, &mind->_stuck, sizeof(mind->_stuck), "_stuck", kNodeStuck, 1, [&] { entityMindPinataAnimalStuckInst_Serialise(stream, &mind->_stuck); });
  RWBool(stream, &mind->willCrossReluctantSurfaces, "willCrossReluctantSurfaces");
  RWByte(stream, &mind->previousSurface, "previousSurface");
  SerialiseSubStructure(stream, &mind->_trapped, sizeof(mind->_trapped), "_trapped", [&] {
    SetSize(stream, sizeof(mind->_trapped));
    SerialiseNodeList(stream, &mind->_trapped.trapNodes, "trapNodes");
    SerialiseNodeList(stream, &mind->_trapped.overcrowdNodes, "overcrowdNodes");
    RWBool(stream, &mind->_trapped.isOvercrowded, "isOvercrowded");
    RWInt(stream, &mind->_trapped.enabledRefCount, "enabledRefCount");
    RWInt(stream, &mind->_trapped.trapCountDown, "trapCountDown");
  });
  RWPointer(stream, &mind->memoryHome, "memoryHome");
  RWPointer(stream, &mind->targetAvatar, "targetAvatar");
  SerialiseSubStructure(stream, &mind->_gates, sizeof(mind->_gates), "_gates", [&] {
    SetSize(stream, sizeof(mind->_gates));
    for (uint8_t* gate = ds::dsList2SerialiseInitX(stream, &mind->_gates.gateList, sizeof(entityMindPinataAnimalGateInst_s), "gateList"); gate != nullptr; gate = ds::dsList2SerialiseLoopX(stream, &mind->_gates.gateList, gate)) {
      auto* const unit = reinterpret_cast<entityMindPinataAnimalGateInst_s*>(gate);
      SerialiseMember(stream, unit, sizeof(*unit), "listItem", kNodeGate, 1, [&] { entityMindPinataAnimalGateInst_Serialise(stream, unit); });
    }
    RWBool(stream, &mind->_gates.mustPushOpenScript, "mustPushOpenScript");
    RWBool(stream, &mind->_gates.mustPushCloseScript, "mustPushCloseScript");
  });
  return 1;
}
DETIP_NATIVE(sub_823967A8, entityMindPinataAnimalInst_Serialise);

}  // namespace detip::native::entity
