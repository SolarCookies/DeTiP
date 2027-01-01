// generator2_slot, native: the visitor slots: a slot's creation from its settings, its start (a preferred or an
// increased visitor, picked at random), whether a species may come now, the spawn of a wild visitor, and the slot's
// serialisers.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/actor/actor_support.h"
#include "game/app/app_trap_areas.h"
#include "game/cam/cam.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/garden/garden.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "game/scene/scene_pinata_target.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/worlds/world_visitors.h"
#include "game/obj/obj.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"
#include "ml/ml_isect.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

constexpr float kMinutesToDays = std::bit_cast<float>(0x3A360B61u);  // 1 / 1440, 0x821617DC

constexpr uint32_t kMsgSpeciesBlocked = 659;     // the ui's answer whether a species may not come now (12 bytes)
constexpr uint32_t kRequirementsSighting = 25;   // a species with an award of its own sighting

// spawn_wildpinata's visitor kinds.
constexpr uint32_t kKindPlain = 0;
constexpr uint32_t kKindWalkOn = 1;
constexpr uint32_t kKindPeek = 2;
constexpr uint32_t kKindDropIn = 4;

// Native only: as far as a visitor reaches around its place, a large one with room to spare.
constexpr float kVisitorRadius = 40.0f;

// The strategies and body state a visitor starts in, the hub use it marks, and the garden region it is tested against.
constexpr uint32_t kStrategyWander = 1052;
constexpr uint32_t kStrategyWalkOn = 1146;
constexpr uint32_t kStrategyPeek = 1234;
constexpr uint32_t kStrategyDropInSub = 1192;
constexpr uint32_t kStrategyDropIn = 1235;
constexpr uint32_t kStateVisitor = 59;
constexpr uint32_t kHubWalkOn = 1;
constexpr uint32_t kHubPeek = 2;
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kLastArrival = 3;

// A visitor's animal strategy (the actor's +2408).
entity::entityStrategyPinataAnimalInst_s* AnimalStrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

// The strategy a visitor starts with (its strategy's +108).
void SetInitialStrategy(avatar::avatarInst_s* avatar, uint32_t strategy) {
  AnimalStrategyOf(avatar)->_strategy.initialStrategyId = strategy;
}

// The strategy and the body state a visitor starts in (its body's +964).
void SetVisitorStrategy(avatar::avatarInst_s* avatar, uint32_t strategy) {
  SetInitialStrategy(avatar, strategy);
  actor::ActorOf(avatar)->body->_state.initialStateId = kStateVisitor;
}

// A random place in the garden's square, on the ground.
ml::mlVec RandomPlace(garden::gardenMain_s* gardenMain) {
  const float half = static_cast<float>(garden::gardenMainGetHalfSize(gardenMain));
  const float low = -half;
  const float firstUnit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const float secondUnit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  ml::mlVec pos{};
  pos.z = low + (half - low) * firstUnit;
  pos.x = low + (half - low) * secondUnit;
  return pos;
}

// Native only: whether a visitor who came to a place now would come out of nothing before the player's eyes.
bool PlaceIsSeen(const ml::mlVec& pos) {
  uint8_t cullPlane = 0;
  return ml::mlSphereInFrustum(&cam::camMainGetWorkspace()->clipFrustum, &pos, kVisitorRadius, &cullPlane);
}

}  // namespace

// generator2SlotCreate(settings): a new slot from its settings: the preferred and increased shares made fractions of
// the three, the minimum awake time from minutes to days, the six chances, and the six standard player levels with
// their chances.
generator2Slot_s* generator2SlotCreate(const generator2SlotSettings_s* settings) {
  auto* slot = static_cast<generator2Slot_s*>(gl::glMemAlloc(sizeof(generator2Slot_s)));
  const float preferred = settings->preferredShare;
  const float total = (settings->standardShare + settings->increasedShare) + preferred;
  const float scale = 1.0f / total;
  const float preferredShare = scale * preferred;
  slot->preferredLimit = preferredShare;
  slot->increasedLimit = preferredShare + settings->increasedShare * scale;
  slot->minAwakeTimeLeft = static_cast<float>(settings->minAwakeMinutes) * kMinutesToDays;
  for (uint32_t index = 0; index < kPreferredChances; ++index) {
    slot->preferredAppearChances[index] = settings->chances[index];
  }
  slot->increasedAppearChance = settings->chances[kPreferredChances];
  for (uint32_t index = 0; index < kStandardLevels; ++index) {
    slot->standardPlayerLevels[index] = settings->standard[index].playerLevel;
    std::memcpy(&slot->standardAppearChances[index], &settings->standard[index].chances, sizeof(generator2SlotPlayerLevelChances_s));
  }
  return slot;
}
DETIP_NATIVE(sub_824EED18, generator2SlotCreate);

// generator2SlotStartSlot(gardenMain, generator, slot, activeList): a visitor for the slot: a preferred one first
// when a random number falls under the slot's preferred share, else an increased one first, the other kind second.
// 1 when either brought one.
uint32_t generator2SlotStartSlot(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Slot_s* slot, generator2ActiveList_s* activeList) {
  const float random = RandomUnit();
  uint32_t kind = random < slot->preferredLimit ? 0u : 1u;
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (kind == 0) {
      if (generator2SlotPreferredGenerate(gardenMain, generator, slot, activeList, 0u) != 0) {
        return 1;
      }
      kind = 1;
    } else {
      if (generator2SlotIncreasedGenerate(gardenMain, generator, slot, activeList) != 0) {
        return 1;
      }
      kind = 0;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824EEE30, generator2SlotStartSlot);

// generator2SlotCanSpeciesComeNow(gardenMain, generator, tag, minAwakeTimeLeft) (name proposed): whether one more of
// the species may come. Not when the garden has as many as it allows (one of a pest, two of others), when the ui says
// it may not (outside the tutorial), outside its calendar's visit times, while the garden bars it, or, for a species
// with its own sighting award, while it is blocked or, with some of it already in the garden, unless its class is
// unlocked. Natively a species not in play counts none present; the original reads its counts at guest address 64.
uint32_t generator2SlotCanSpeciesComeNow(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, int32_t tag, float minAwakeTimeLeft) {
  const generator2ActiveList_s* activeList = generator->activeList;
  const int32_t classified = support::supportPinataTagClassify(tag);
  const generator2ActivationData_s* entry = nullptr;
  if (classified == kClassAnimal) {
    const generator2ActivationData_s* candidate = SpeciesEntry(activeList, tag);
    if (candidate->isUsable != 0) {
      entry = candidate;
    }
  }
  const int32_t present = entry != nullptr ? static_cast<int32_t>(static_cast<uint32_t>(entry->numNonResident) + static_cast<uint32_t>(entry->numResident)) : 0;
  uint32_t isPest = 0;
  if (classified == kClassAnimal) {
    // The guest's strstr, a plain substring search.
    isPest = tags::IsSour(tag) ? 1u : 0u;
  }
  const int32_t allowed = (isPest == 0 ? 1 : 0) + 1;
  if (!(present < allowed)) {
    return 0;
  }
  generator2QueryMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgSpeciesBlocked);
  msg.subject = static_cast<uint32_t>(tag);
  msg.answer = 0;
  ui::uiSystemMessageHandler(&msg);
  if (msg.answer != 0 && !IsTrapAreaScene(generator->sceneId)) {
    return 0;
  }
  if (generator2ActiveListCanVisitAt(gardenMain, generator->activeList, tag, minAwakeTimeLeft) == 0) {
    return 0;
  }
  if (gardenMain->bouncerBoard.board != nullptr && garden::gardenMainGetSpeciesBarred(gardenMain, tag) != 0) {
    return 0;
  }
  if (requirements::requirementsExist(tag, kRequirementsSighting) == 0) {
    return 1;
  }
  const generator2ActivationData_s* species = Species(generator->activeList, tag);
  if (species != nullptr && species->isBlocked != 0) {
    return 0;
  }
  int32_t numNonResident = 0;
  generator2GeneratorGetSpeciesNumAnimals(generator, tag, 0u, &numNonResident);
  if (numNonResident <= 0) {
    return 1;
  }
  return support::supportPinataPermissions_meIsTagClassUnlocked(tag) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_824EEF30, generator2SlotCanSpeciesComeNow);

// spawn_wildpinata(gardenMain, sceneId, tag, kind): a wild visitor of `tag` created when the garden budget takes it
// (the retail binary inlines gardenBudgetGetIsTagAvailable for the animals' class). A drop in (kind 4) lands at random
// in the garden's square, facing nowhere; any other comes from an unused entry point (a species not yet seen there may
// need its own point; a base species with a sighting award whose class is locked asks for it) and faces as it does. The
// visitor is synced in a sub garden, is no resident, holds its entry point's hub and its strategy the point's target
// group, and starts in its strategy: a plain visitor outside the garden wanders in, one walking on walks on, a peek
// uses its walkthrough marker's hub when that is free and the story allows (else walks on), and a drop in inside the
// garden goes wild (in a sub garden) or drops in. Its strategy approaches the garden by the entry point's arrival.
// Returns the visitor, or null. Natively a missing scene counts the species as unseen; the original reads guest
// address 18944 onwards.
avatar::avatarInst_s* spawn_wildpinata(garden::gardenMain_s* gardenMain, int32_t sceneId, int32_t tag, uint32_t kind) {
  if (garden::gardenBudgetGetIsTagAvailable(tag, kClassAnimal) == 0) {
    return nullptr;
  }
  int32_t entry = -1;
  int32_t index = -1;
  app::appScene_s* scene = app::appSceneGetSceneById(sceneId);
  const generator2Generator_s* sceneGenerator = scene != nullptr ? scene::scenePinataGetGenerator(app::appSceneGetPinata(scene)) : nullptr;
  const uint32_t unseen = sceneGenerator == nullptr || generator2GeneratorGetSpeciesHasAppeared(sceneGenerator, tag) == 0 ? 1u : 0u;
  ml::mlVec pos{};
  ml::mlRot_s rot{};
  uint32_t fromEntry = 0;
  scene::scenePinataTargetHandle_s group{};
  float facing = 0.0f;
  // Native only: the land of a mod's trap area may have no ways in. Its visitors all drop in, the later ones out of sight.
  if (kind != kKindDropIn && app::IsModTrapArea(sceneId) && garden::gardenMainGetEntryPointCount(gardenMain) == 0) {
    pos = RandomPlace(gardenMain);
    if (PlaceIsSeen(pos)) {
      return nullptr;  // the next visit slot tries another place
    }
    kind = kKindDropIn;
  } else if (kind == kKindDropIn) {
    pos = RandomPlace(gardenMain);
  } else {
    uint32_t askUnlock = 0;
    if (support::supportPinataAnimalGetBaseTag(tag) == tag && requirements::requirementsExist(tag, kRequirementsSighting) != 0 && support::supportPinataPermissions_meIsTagClassUnlocked(tag) == 0) {
      askUnlock = 1;
    }
    fromEntry = garden::gardenEntryPointGetUnusedEntryPoint(gardenMain, tag, static_cast<int32_t>(kind), static_cast<int32_t>(unseen), &pos, &index, 1u, &group, static_cast<int32_t>(askUnlock));
    if (fromEntry == 0) {
      return nullptr;
    }
    entry = index;
    rot.p = 0.0f;
    rot.r = 0.0f;
    facing = garden::gardenEntryPointGetFacing(garden::gardenMainGetEntryPoint(gardenMain, entry));
  }
  rot.y = facing;
  avatar::avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &rot, tag, 0u, 5u, 1.0f, 1.0f);
  if (avatar == nullptr) {
    return nullptr;
  }
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategyOf(avatar);
  scene::scenePinataTargetGroup_s* groups = scene::scenePinataGetTargetGroups(app::appSceneGetPinata(scene));
  if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    obj::objInst_s* const inst = AsObjInst(avatar);
    inst->_netsync.properties |= obj::kNetSyncAlwaysSync;
    inst->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(inst);
  }
  support::supportPinataMsg_Send_SetResident(avatar, 0u, 1u);
  modding::worlds::VisitorArrived(avatar, sceneId);  // native only
  if (fromEntry != 0) {
    garden::gardenWayPointsSetHubInUse(gardenMain, entry, avatar::avatarInstGetUniqueId(avatar), kHubWalkOn);
    scene::scenePinataTargetGroupHandleCopy(groups, &group, &strategy->_approachGarden.handle);
  }
  switch (kind) {
    case kKindPlain:
      if (garden::gardenRegionContainsPosition(app::appSceneGetGardenRegions(garden::gardenMainGetScene(gardenMain)), &pos, kRegionGarden) == 0) {
        SetVisitorStrategy(avatar, kStrategyWander);
      }
      break;
    case kKindWalkOn:
      SetVisitorStrategy(avatar, kStrategyWalkOn);
      break;
    case kKindPeek: {
      bool peeked = false;
      int32_t marker = 0;
      if (garden::gardenEntryPointGetPeekWalkthroughMarkers(tag, 0u, 0u, &marker) != 0) {
        const int32_t count = garden::gardenMainGetEntryPointCount(gardenMain);
        int32_t hub = 0;
        for (; hub < count; ++hub) {
          if (static_cast<int32_t>(garden::gardenEntryPointGetMarker(garden::gardenMainGetEntryPoint(gardenMain, hub))) == marker) {
            break;
          }
        }
        if (hub < count && garden::gardenMainGetEntryPointInUse(gardenMain, hub) == 0 && support::supportPinataScriptStoryPreventsTag(tag, scene) == 0) {
          garden::gardenWayPointsSetHubInUse(gardenMain, hub, avatar::avatarInstGetUniqueId(avatar), kHubPeek);
          SetVisitorStrategy(avatar, kStrategyPeek);
          peeked = true;
        }
      }
      if (!peeked) {
        SetVisitorStrategy(avatar, kStrategyWalkOn);
      }
      break;
    }
    case kKindDropIn:
      if (garden::gardenRegionContainsPosition(app::appSceneGetGardenRegions(garden::gardenMainGetScene(gardenMain)), &pos, kRegionGarden) != 0) {
        if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
          support::supportPinataAnimalSetWildAbilities(avatar);
          SetInitialStrategy(avatar, kStrategyDropInSub);
        } else {
          SetInitialStrategy(avatar, kStrategyDropIn);
        }
      }
      break;
    default:
      break;
  }
  if (fromEntry == 0) {
    return avatar;
  }
  const uint32_t arrival = garden::gardenEntryPointGetArrival(garden::gardenMainGetEntryPoint(gardenMain, entry));
  if (arrival <= kLastArrival) {
    strategy->_approachGarden.approachMode = static_cast<int32_t>(arrival);
  }
  return avatar;
}
DETIP_NATIVE(sub_824EF0F0, spawn_wildpinata);

// generator2SlotPlayerLevelChances_Serialise(stream, chances): the 11 chances, as a loop. Returns 1.
int32_t generator2SlotPlayerLevelChances_Serialise(serialise::serialiseStream_s* stream, generator2SlotPlayerLevelChances_s* chances) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2SlotPlayerLevelChances_s));
  stream->isSerialisingLoop = 1;
  for (int32_t& chance : chances->chance) {
    RWInt(stream, &chance, "chance");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824EFCB8, generator2SlotPlayerLevelChances_Serialise);

// generator2Slot_Serialise(stream, slot): the three limits, the preferred chances in a loop, the increased chance, the
// standard player levels (their writes inlined in the original, the same node as serialiseStreamWriteIntX makes) and
// their chances as structures, both in a loop. Returns 1.
int32_t generator2Slot_Serialise(serialise::serialiseStream_s* stream, generator2Slot_s* slot) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2Slot_s));
  RWFloat(stream, &slot->preferredLimit, "preferredLimit");
  RWFloat(stream, &slot->increasedLimit, "increasedLimit");
  RWFloat(stream, &slot->minAwakeTimeLeft, "minAwakeTimeLeft");
  stream->isSerialisingLoop = 1;
  for (float& chance : slot->preferredAppearChances) {
    RWFloat(stream, &chance, "preferredAppearChances");
  }
  stream->isSerialisingLoop = 0;
  RWFloat(stream, &slot->increasedAppearChance, "increasedAppearChance");
  stream->isSerialisingLoop = 1;
  for (int32_t& level : slot->standardPlayerLevels) {
    RWInt(stream, &level, "standardPlayerLevels");
  }
  stream->isSerialisingLoop = 1;
  for (generator2SlotPlayerLevelChances_s& chances : slot->standardAppearChances) {
    RWStructure(stream, &chances, "standardAppearChances", kNodeSlotLevelChances, 1, generator2SlotPlayerLevelChances_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824EF960, generator2Slot_Serialise);

}  // namespace detip::native::generator2
