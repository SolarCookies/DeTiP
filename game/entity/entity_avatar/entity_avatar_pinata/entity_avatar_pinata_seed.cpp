// entity_avatar_pinata_seed, native: the seeds of the garden: their construction and end, the bundles of the plant they
// grow into, whether they can seed where they lie, their launch and planting, being eaten, their food source, being
// unsquashed and dropped, their size, big brother's answer, their save, their mode changes and planting checks (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed.cpp).

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_fpu.h"

namespace detip::native::bif {

// bifColourDisp_Serialise (sub_822B2200), not native yet (bif.h). (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp);

}  // namespace detip::native::bif

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr int32_t kDefIdSeed = 40;
constexpr uint32_t kSeedEatenAddress = 0x8235F050;  // entityAvatarPinataSeedEaten, a save's function address

constexpr float kHealAmount = 0.25f;                            // 0x8212F904
constexpr float kRestTimeScale = 0.75f;                         // 0x8212BF74, with the garden short of room
constexpr float kRotTimeScale = 0.25f;                          // 0x8212F904
constexpr float kDieScale = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kPavingClearance = 7.0f;                        // 0x82161188, a plant of class 6
constexpr float kEdgeMargin = 8.0f;                             // 0x82152408

constexpr int32_t kFoodSourceKind = 1;
constexpr uint32_t kSurfaceMaskSolid = 4;
constexpr uint32_t kSurfaceQuery = 25;
constexpr uint32_t kColourOrigin = 4;
constexpr uint32_t kColourTarget = 3;
constexpr uint32_t kColourRotten = 5;
constexpr uint32_t kSpaceSeeds = 28;  // SpaceCheck2's kind for seeds
constexpr uint32_t kMsgProduced = 474;
constexpr int32_t kCalloutLand = 70;
constexpr int32_t kCalloutRot = 127;
constexpr uint32_t kAbilityEat = 22;
constexpr uint32_t kAbilityPickUp = 13;
constexpr int32_t kStatsHealing = 4;     // a seed's weed special ability: it heals what eats it
constexpr uint32_t kDietSeedsHeal = 0x4;
constexpr uint32_t kHealthCause = 2;
constexpr int32_t kTagClassPaving = 6;   // a plant that needs room from paving
constexpr int32_t kTagClassPlant = 5;
constexpr int32_t kTagClassOther = 36;
constexpr int32_t kClassValueFirst = 467;  // the juice tags whose seeds are worth minus their basic value
constexpr int32_t kClassValueLast = 474;
constexpr uint32_t kEventBigBrother = 383;
constexpr uint32_t kCharacterPlantsFull = 31;
constexpr uint32_t kCharacterOtherFull = 32;
constexpr uint32_t kLandingSent = 1u;   // the juice's landing flags (+0x324): the host placed it
constexpr uint32_t kLandingStill = 2u;

// The juice's landing flags (+0x324; as the vegetable reads them).
uint32_t& LandingFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

// The seed's health and the juice health it gives.
void SetHealth(avatarInst_s* seed, int32_t health) {
  SeedOf(seed)->health = health;
  JuiceOf(seed)->health = SeedJuiceSize(health);
}

// The juice value multiplier of the seed's health: `good` when good, the stats' old age scale when rotten, 0.1 when
// dead. (Without stats the original reads the multiplier from guest address 936; a native seed has its stats.)
float HealthMultiplier(const avatarInst_s* seed, float good) {
  switch (SeedOf(seed)->health) {
    case kSeedHealthRotten:
      return SeedStats(seed)->oldAgeScale;
    case kSeedHealthDead:
      return kDieScale;
    default:
      return good;
  }
}

// The radius of an avatar's model extent at its model scale and height scale, 0 without one. (The original multiplies
// the two in either order, which gives the same product.)
float ModelRadius(const avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return 0.0f;
  }
  const float* radius = db::dbModelGetExtentBoundingSphereRadius(model);
  if (radius == nullptr) {
    return 0.0f;
  }
  return std::fabs(*radius * avatar->_model.scale.z * avatar->scale.z);
}

// The seed's timer from a time, scaled when the garden is short of room for seeds.
void StartTimer(avatarInst_s* seed, float time, float shortOfRoomScale) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  part->timer = time;
  if (garden::SpaceCheck2(kSpaceSeeds) != 0) {
    part->timer *= shortOfRoomScale;
  }
}

void ClearVelocity(avatarInst_s* seed) {
  avatar_support::PinataAvatarOf(seed)->velocity = ml::mlVec{};
}

// The colour displacement's target set to `reason` unless it is already (bifColourDispSetTargetReason, inlined).
void SetColourTarget(bif::bifColourDisp_s* disp, uint32_t reason) {
  const uint32_t current = disp->targetReason;
  if (current == reason) {
    return;
  }
  disp->originReason = current;
  disp->targetReason = reason;
  disp->blendTimer = disp->spec.reasons[reason].blendTime;
}

// What leaving a mode undoes: a falling seed's food source goes back into its cube (on the host) and moves to where the
// seed is; one for sale or packing goes back too; a squashed seed is unsquashed, a decoy made available. Most modes
// left restart the seed's timers in the next; the cursor's and the sale's stop them.
void LeaveMode(avatarInst_s* seed, int32_t mode) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  switch (mode) {
    case kSeedModeFall: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source == nullptr) {
        return;
      }
      if (!IsClient()) {
        SourceBackInCube(source);
      }
      ml::mlVec pos;
      avatar::avatarPosGet(seed, &pos);
      scene::scenePinataFoodSource_s* updated = part->foodSource;
      scene::scenePinataFoodSourceUpdate(updated, &pos, updated->manager->scene);
      return;
    }
    case kSeedModeSelectedByCursor:
      part->shouldStartTimer = 0;
      return;
    case kSeedModeMarkedForSale:
    case kSeedModeMarkedForPacking:
      SourceBackInCube(part->foodSource);
      part->shouldStartTimer = 0;
      return;
    case kSeedModeDecoy:
      support::supportPinataAvatarSetupAvailability(seed, 1);
      break;
    case kSeedModeSquashed: {
      const int32_t state = part->squashEffect.mode;
      if (state == support::kSquashModeIntoCore || state == support::kSquashModeLoopCore || state == support::kSquashModeOutOfCore) {
        support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, seed);
      }
      break;
    }
    case kSeedModeAttemptLaunch:
    case kSeedModeRest:
    case kSeedModeOnExcludedSurface:
    case kSeedModeSelfSeed:
    case kSeedModeSeed:
    case kSeedModeRot:
    case kSeedModeDie:
      break;
    default:
      return;
  }
  part->shouldStartTimer = 1;
}

}  // namespace

// _entityAvatarPinataSeedInstDestruct(seed): its plant's bundles freed, its produce point told, its colour display and
// food source let go, its eat state released, its ignore list freed and its owner's patch up task cancelled.
void _entityAvatarPinataSeedInstDestruct(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
  if (part->producePoints.get() != nullptr) {
    support::supportPinataAvatarProducePointOneRemoved(part->producePoints, seed);
    part->producePoints = nullptr;
  }
  if (part->colourDisp.get() != nullptr) {
    gl::glMemFree(part->colourDisp);
  }
  if (part->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(part->foodSource);
    part->foodSource = nullptr;
  }
  support::supportPinataAvatarEatRelease(&part->eatData);
  ds::dsList2Destruct(&part->avatarIgnoreList);
  Ptr<game::gameIdPatchupTask_s>* task = &part->squashEffect.patchupTask;
  if (task->get() != nullptr) {
    game::gameIdPatchupCancelTask(*task);
    *task = nullptr;
  }
}
DETIP_NATIVE(sub_8235E3F0, _entityAvatarPinataSeedInstDestruct);

// _entityAvatarPinataSeedLoadBundlesForPlant(seed, forceSync): the bundles of the plant of its stats' tag loaded into
// its load unit.
void _entityAvatarPinataSeedLoadBundlesForPlant(avatarInst_s* seed, uint32_t forceSync) {
  char name[stats::kAidTextSize];
  alignas(8) uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(SeedStats(seed)->produceDb, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadUnit_s* unit = &SeedOf(seed)->loadUnit.unit;
  asset::assetDbPackageManagerInitLoadUnit(unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, forceSync, 0);
}
DETIP_NATIVE(sub_8235E498, _entityAvatarPinataSeedLoadBundlesForPlant);

// _entityAvatarPinataSeedCanSeed(seed): whether the diggable surface where the seed lies is one its stats seed on.
uint32_t _entityAvatarPinataSeedCanSeed(avatarInst_s* seed) {
  ml::mlVec pos;
  avatar::avatarPosGet(seed, &pos);
  const uint32_t type = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(seed->scene, &pos, kSurfaceQuery) & 0xFFu;
  const uint32_t shift = type & 63u;  // slw: a shift of 32 or more gives 0
  const uint32_t bit = shift < 32 ? 1u << shift : 0u;
  return (bit & SeedStats(seed)->preferredSurfaces) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8235EE28, _entityAvatarPinataSeedCanSeed);

// entityAvatarPinataSeedSetInitialActionLaunch(seed, launch, tries, velocity): a seed launched at a target: its launch
// data, its launch tries, wanting to attempt the launch and then rest, moving at the velocity.
void entityAvatarPinataSeedSetInitialActionLaunch(avatarInst_s* seed, const support::supportPinataAvatarSeedLaunchData_s* launch, uint32_t kind, const ml::mlVec* velocity) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  if (&part->seedLaunchData != launch) {
    part->seedLaunchData = *launch;
  }
  part->maxNumTrgPosToLookFor = static_cast<int32_t>(kind);
  part->wantedMode = kSeedModeAttemptLaunch;
  part->nextWantedMode = kSeedModeRest;
  avatar_support::PinataAvatarOf(seed)->velocity = *velocity;
}
DETIP_NATIVE(sub_8235EEB0, entityAvatarPinataSeedSetInitialActionLaunch);

// The same with support_pinata_sweet_pending.h's record for the launch, the 36 bytes of supportPinataAvatarSeedLaunchData_s under
// other field names (native only, until the booty's declaration takes the support record).
void entityAvatarPinataSeedSetInitialActionLaunch(avatarInst_s* seed, const entityAvatarPinataSeedLaunch_s* launch, uint32_t kind, const ml::mlVec* velocity) {
  static_assert(sizeof(entityAvatarPinataSeedLaunch_s) == sizeof(support::supportPinataAvatarSeedLaunchData_s));
  support::supportPinataAvatarSeedLaunchData_s data;
  std::memcpy(&data, launch, sizeof(data));
  entityAvatarPinataSeedSetInitialActionLaunch(seed, &data, kind, velocity);
}

// entityAvatarPinataSeedSetInitialActionPlant(seed, velocity): a seed to plant: wanting to fall, then to seed when big
// brother allows its plant, else to rest; moving at the velocity when given.
void entityAvatarPinataSeedSetInitialActionPlant(avatarInst_s* seed, const ml::mlVec* velocity) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  const int32_t tag = SeedStats(seed)->produceDb;
  part->wantedMode = kSeedModeFall;
  const int32_t allowed = entityAvatarPinataSeedBigBrotherSaysYes(seed, tag, 0);
  part->nextWantedMode = allowed != 0 ? kSeedModeSeed : kSeedModeRest;
  if (velocity != nullptr) {
    avatar_support::PinataAvatarOf(seed)->velocity = *velocity;
  }
}
DETIP_NATIVE(sub_8235EF28, entityAvatarPinataSeedSetInitialActionPlant);

// entityAvatarPinataSeedSetActionPlant(seed): planted now: to seed when it lands if big brother allows its plant, else
// to rest (the host telling the session it was planted); then it falls.
void entityAvatarPinataSeedSetActionPlant(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  const int32_t tag = SeedStats(seed)->produceDb;
  if (entityAvatarPinataSeedBigBrotherSaysYes(seed, tag, 0) != 0) {
    part->nextWantedMode = kSeedModeSeed;
  } else {
    part->nextWantedMode = kSeedModeRest;
    if (IsHosting()) {
      entityAvatarPinataSeedNetSyncSendPlant(seed);
    }
  }
  _entityAvatarPinataSeedSetMode(seed, kSeedModeFall);
}
DETIP_NATIVE(sub_8235EFC0, entityAvatarPinataSeedSetActionPlant);

// entityAvatarPinataSeedEaten(seed, eater): a healing seed (stats +944 is 4) heals an eater whose diet is healed by
// seeds by a quarter, unless the eater is an animal (classes 0 and 2) whose resident flag is clear. (The original reads
// the diet through guest address 2052 for an eater without stats; the native skips it. It returns its last call's
// leftover r3, which the eat callback does not read.)
void entityAvatarPinataSeedEaten(avatarInst_s* seed, avatarInst_s* eater) {
  if (SeedStats(seed)->weed.specialAbility != kStatsHealing) {
    return;
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(eater->_teamData.get());
  const stats::statsCommon_s* eaterStats = nullptr;
  if (juice != nullptr && juice->statsUnit.get() != nullptr) {
    eaterStats = juice->statsUnit->common;
  }
  if (eaterStats == nullptr || (stats::statsActorAnimalGetDiet(eaterStats) & kDietSeedsHeal) == 0) {
    return;
  }
  const int32_t kind = static_cast<int32_t>(eater->_pinata.tagClass);
  if (kind == 0 || kind == 2) {
    const uint8_t* resident = avatar::avatarInstGetResidentFlag(eater);
    if (resident != nullptr && *resident == 0) {
      return;
    }
  }
  support::supportPinataMsg_Send_SetHealth(eater, kHealAmount, kHealthCause, 0);
}
DETIP_NATIVE(sub_8235F050, entityAvatarPinataSeedEaten);

// entityAvatarPinataSeedCreateFoodSource(seed, scene): the seed made a food source of the scene's garden (kind 1),
// unless it already is one.
void entityAvatarPinataSeedCreateFoodSource(avatarInst_s* seed, app::appScene_s* scene) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  if (part->foodSource.get() != nullptr) {
    return;
  }
  part->foodSource = scene::scenePinataFoodSourceInsert(FoodSources(scene), seed, seed, nullptr, kFoodSourceKind, 1);
}
DETIP_NATIVE(sub_8235F0F0, entityAvatarPinataSeedCreateFoodSource);

// _entityAvatarPinataSeedUnSquash(seed): back in its mode before, its squash effect set going, colliding again and its
// egg abilities on. (The original passes no avatar to the squash's set mode.)
void _entityAvatarPinataSeedUnSquash(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  part->mode = part->prevMode;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, support::kSquashModeStart);
  seed->_deflect.surfaceMask = kSurfaceMaskSolid;
  support::meSetEggAbilities(seed, 1, 1);
}
DETIP_NATIVE(sub_8235F488, _entityAvatarPinataSeedUnSquash);

// entityAvatarPinataSeedSendDropped(seed) (name proposed): a seed that was dropped in a scene tells the nearest animal,
// its juice taking the garden's played seconds (0 without a garden), once.
void entityAvatarPinataSeedSendDropped(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  if (part->shouldNotifyAnimalsOnRest == 0 || seed->scene.get() == nullptr) {
    return;
  }
  support::supportPinataAvatarSendAvatarDroppedToNearestAnimal(seed);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(seed);
  app::appScene_s* scene = seed->scene;
  if (juice != nullptr && scene != nullptr) {
    garden::gardenMain_s* garden = scene->game->garden;
    juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
  }
  part->shouldNotifyAnimalsOnRest = 0;
}
DETIP_NATIVE(sub_8235F708, entityAvatarPinataSeedSendDropped);

// entityAvatarPinataSeed_meRandomiseSize(seed, scale) (name proposed: the plants and trees call it as they drop a seed):
// its initial scale times the scale and a random factor from 0.75 to 1.25.
void entityAvatarPinataSeed_meRandomiseSize(avatarInst_s* seed, float time) {
  constexpr float kRandomHalf = 0.5f;   // 0x820CC70C
  constexpr float kRandomBase = 0.75f;  // 0x8212BF74
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  const float factor = ((random - 1.0f) * kRandomHalf + kRandomBase) * time;
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  part->initialScale *= factor;
}
DETIP_NATIVE(sub_8235F148, entityAvatarPinataSeed_meRandomiseSize);

// entityAvatarPinataSeedBigBrotherSaysYes(seed, tag, checkTag) (sub_8235F4E0; IDA: rex_entityAvatarPinataSeedBigBrotherSaysYes):
// whether the garden's budget has room for the seed's tag (and, asked, for `tag` of its class). A seed planted on buying
// is let off once without a word; otherwise a full budget of plants (classes 5 and 6) or of class 36 has the character
// say so (31 or 32), on this box when the user is local, else sent to the user's box. Returns the answer.
int32_t entityAvatarPinataSeedBigBrotherSaysYes(avatarInst_s* seed, int32_t plantTag, uint32_t a) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  int32_t limit = 0;
  int32_t available = garden::gardenBudgetGetIsTagAvailableEx(seed->_pinata.tag, &limit);
  if (available != 0) {
    if (a != 0) {
      const int32_t tagClass = support::supportPinataTagClassify(plantTag);
      available = garden::gardenBudgetGetIsTagAvailable(plantTag, tagClass);
    }
    if (available != 0) {
      return available;
    }
  }
  if (part->plantOnBuy != 0) {
    part->plantOnBuy = 0;
    return available;
  }
  const uint32_t user = JuiceOf(seed)->lastDirectedBy;
  const int32_t limitClass = support::supportPinataTagClassify(limit);
  uint32_t character = 0;
  if (limitClass == kTagClassPlant || limitClass == kTagClassPaving) {
    character = kCharacterPlantsFull;
  } else if (limitClass == kTagClassOther) {
    character = kCharacterOtherFull;
  } else {
    return available;
  }
  if (live::liveSessionInstIsUserLocal(0u, user) != 0) {
    game::gameEventSendCharacterFromTable(kEventBigBrother, character, seed, nullptr, nullptr, 1);
  } else {
    game_event::gameEventNetSyncSendCharacterEvent(user, kEventBigBrother, character, seed, nullptr, nullptr);
  }
  return available;
}
DETIP_NATIVE(sub_8235F4E0, entityAvatarPinataSeedBigBrotherSaysYes);

// entityAvatarPinataSeedInst_Serialise(stream, seed): foodSource, colourDisp (a read stream whose begin fails drops
// it, without failing), mode, prevMode, wantedMode, nextWantedMode, producePoints, timer, peakPitch, peakRoll,
// peakHeight, initialScale, health, seedLaunchData, seedLaunchingYaw, targetWp, maxNumTrgPosToLookFor, canBeLaunched,
// wasPlantedInASeedHole, squashEffect, prevSurface, eatData, harvestData, avatarIgnoreList (a list of pointers),
// shouldStartTimer, shouldNotifyAnimalsOnRest, plantOnBuy and cheatFlags.
int32_t entityAvatarPinataSeedInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* seed) {
  using namespace serialise;
  constexpr uint32_t kNodeColourDisp = 0xFFFF80EAu;      // -32534 as the original passes it
  constexpr uint32_t kNodeSeedLaunchData = 0xFFFFB3FFu;  // -19457
  constexpr uint32_t kNodeVec = 1014;
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;    // -19456
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;         // -19463
  constexpr uint32_t kNodeHarvest = 0xFFFFB3FCu;         // -19460
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  scene::scenePinataFoodSourceWorkspace_s* sources = FoodSources(seed->scene);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataSeedInst_s>());
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  if (serialiseStreamRW_BeginStructureX(stream, part->colourDisp.get(), "colourDisp", kNodeColourDisp, 1) != 0) {
    bif::bifColourDisp_Serialise(stream, part->colourDisp);
    serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == kStreamRead) {
    part->colourDisp = nullptr;
  }
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &part->nextWantedMode, "nextWantedMode");
  RWPointer(stream, &part->producePoints, "producePoints");
  RWFloat(stream, &part->timer, "timer");
  RWFloat(stream, &part->peakPitch, "peakPitch");
  RWFloat(stream, &part->peakRoll, "peakRoll");
  RWFloat(stream, &part->peakHeight, "peakHeight");
  RWFloat(stream, &part->initialScale, "initialScale");
  RWIntLeaveSuccess(stream, &part->health, "health");
  RWStructure(stream, &part->seedLaunchData, "seedLaunchData", kNodeSeedLaunchData, 1, support::supportPinataAvatarSeedLaunchData_Serialise);
  RWFloat(stream, &part->seedLaunchingYaw, "seedLaunchingYaw");
  RWStructure(stream, &part->targetWp, "targetWp", kNodeVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &part->maxNumTrgPosToLookFor, "maxNumTrgPosToLookFor");
  RWBool(stream, &part->canBeLaunched, "canBeLaunched");
  RWBool(stream, &part->wasPlantedInASeedHole, "wasPlantedInASeedHole");
  RWStructure(stream, &part->squashEffect, "squashEffect", kNodeSquashEffect, 1, support::supportPinataAvatarSquashScaleEffect_Serialise);
  RWByteLeaveSuccess(stream, &part->prevSurface, "prevSurface");
  RWStructure(stream, &part->eatData, "eatData", kNodeEatData, 1, support::supportPinataAvatarEatData_Serialise);
  RWStructure(stream, &part->harvestData, "harvestData", kNodeHarvest, 1, support::supportPinataAvatarHarvest_Serialise);
  ds::dsList2_s* list = &part->avatarIgnoreList;
  for (uint8_t* unit = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), "avatarIgnoreList"); unit != nullptr; unit = ds::dsList2SerialiseLoopX(stream, list, unit)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatarInst_s>*>(unit), "listItem");
  }
  RWBool(stream, &part->shouldStartTimer, "shouldStartTimer");
  RWBool(stream, &part->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  RWBool(stream, &part->plantOnBuy, "plantOnBuy");
  RWInt(stream, &part->cheatFlags, "cheatFlags");
  return 1;
}
DETIP_NATIVE(sub_8235F790, entityAvatarPinataSeedInst_Serialise);

// _entityAvatarPinataSeedInstConstruct(seed, params, loading): a new seed (not loading) starts good (its juice sized and
// its value multiplier set for it), unlaunched and in no mode, its timers unscaled, with its stats' launch tries, an
// ignore list, mature and its height offset; seeds of juice tags 467 to 474 are worth minus their juice's basic value.
// Every seed then has no seed hole, its juice's place here and set XZ calls, its colour display, its squash effect and
// its harvest wobble's asset. Returns 1.
uint32_t _entityAvatarPinataSeedInstConstruct(avatarInst_s* seed, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  const entityAvatarPinataSeedParams_s* own = SeedParamsOf(params);
  const stats::statsAvatarSeed_s* stats = SeedStats(seed);
  if (loading == 0) {
    SetHealth(seed, kSeedHealthGood);
    part->canBeLaunched = 0;
    part->mode = kSeedModeNone;
    part->prevMode = kSeedModeNone;
    part->wantedMode = kSeedModeNone;
    part->nextWantedMode = kSeedModeNone;
    part->initialScale = 1.0f;
    part->maxNumTrgPosToLookFor = stats->maxNumTrgPosToLookFor;
    part->wasPlantedInASeedHole = 0;
    part->shouldStartTimer = 1;
    part->plantOnBuy = 0;
    pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(seed), 0, HealthMultiplier(seed, 1.0f));
    ds::dsList2ConstructX(&part->avatarIgnoreList, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 1, 1);
    seed->_pinata.isMature = 1;
    pinataavatar::pinataavatarInstSetMature(seed, 1);
    pinataavatar::pinataavatarSetYOffset(seed);
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(seed);
    if (juice->tag >= kClassValueFirst && juice->tag <= kClassValueLast) {
      const float worth = static_cast<float>(juice->basicValue) * -1.0f;
      pinatajuice::pinatajuiceSetBasicValue(juice, ml::fpu::ConvertToInt32TowardZero(worth));
    }
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(seed);
  part->seedHole = nullptr;
  if (juice != nullptr) {
    // The original tests both function addresses, which are never null.
    pinatajuice::pinatajuiceInstSetPlaceHere(juice, vegetable::ReturnOne);
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, support::supportPinataAvatarSweetRePosIfGiven);
  }
  part->colourDisp = bif::bifColourDispCreate(seed, SeedStats(seed)->colourDisp, kColourOrigin, kColourTarget);
  support::supportPinataAvatarSquashInitSquashEffect(seed, &part->squashEffect, own->squashAsset);
  libcmt::strncpy_s(part->harvestData.wobbleAsset, kSeedAssetTextSize, own->wobbleAsset, kSeedAssetTextSize - 1);
  return 1;
}
DETIP_NATIVE(sub_8235E1D8, _entityAvatarPinataSeedInstConstruct);

// _entityAvatarPinataSeedSetMode(seed, mode): the seed moved to a new mode (nothing when it is in it already): what the
// old mode set up is undone, then the new one starts: its wanted mode (0), launching from its produce point (1),
// falling (2), landing in its next wanted mode (3), resting or seeding itself after its stats' time (4, 6, 7), seeding
// (8), rotting (9), dying (10), being squashed, eaten or harvested, or marked for sale or packing. Most modes end by
// setting which egg abilities the seed offers (its interactions, and whether it can be picked up). (The original
// returns its last call's leftover r3, which no caller reads.)
void _entityAvatarPinataSeedSetMode(avatarInst_s* seed, int32_t mode) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  const stats::statsAvatarSeed_s* stats = SeedStats(seed);
  uint32_t interactive = 1;
  uint32_t pickUp = 1;
  if (part->mode == mode) {
    return;
  }
  LeaveMode(seed, part->mode);
  part->mode = mode;
  switch (mode) {
    case kSeedModeNone:
      _entityAvatarPinataSeedSetMode(seed, part->wantedMode);
      break;
    case kSeedModeAttemptLaunch: {
      ml::mlVec& velocity = avatar_support::PinataAvatarOf(seed)->velocity;
      ml::mlVec dir = velocity;
      if (part->canBeLaunched == 0) {
        ml::mlVec pos;
        avatar::avatarPosGet(seed, &pos);
        part->canBeLaunched = support::supportPinataAvatarSeedCanLaunch(seed->scene, &pos, &part->seedLaunchingYaw, &part->seedLaunchData, static_cast<uint32_t>(part->maxNumTrgPosToLookFor), &part->targetWp, &dir);
      }
      if (part->canBeLaunched != 0) {
        velocity = dir;
        _entityAvatarPinataSeedSetMode(seed, kSeedModeFall);
        support::supportPinataAvatarProducePoint_s* point = part->producePoints;
        if (point != nullptr) {
          obj::objMsg_s produced{};
          obj::objMsgInit(&produced, kMsgProduced);
          obj::objInstSendMsg(avatar_support::AsObj(point->avatar.get()), &produced);
        }
      }
      interactive = 0;
      pickUp = 0;
      break;
    }
    case kSeedModeFall: {
      // The original reads the flags of a missing food source at guest address 16; the native skips it.
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr && SourceInCube(source)) {
        SourceOffCube(source);
      }
      interactive = 0;
      break;
    }
    case kSeedModeLand: {
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(seed);
      _entityAvatarPinataSeedSetMode(seed, part->nextWantedMode);
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(seed, nullptr, nullptr);
      if (IsHosting() && (LandingFlags(juice) & kLandingSent) == 0) {
        ml::mlVec pos;
        avatar::avatarPosGet(seed, &pos);
        support::supportPinataAvatarNetSyncSendForcePositionAndLand(seed, &pos, 1);
      }
      LandingFlags(juice) = LandingFlags(juice) & ~(kLandingSent | kLandingStill);
      avatar::avatarCalloutExec(&seed->_callout, kCalloutLand, nullptr, nullptr, seed, seed);
      return;
    }
    case kSeedModeRest: {
      ml::mlRot_s pyr;
      avatar::avatarRotGetPYR(seed, &pyr);
      if (!(pyr.p == 0.0f) || !(pyr.r == 0.0f)) {
        const ml::mlRot_s zero{};
        avatar::avatarRotSetPYR(seed, &zero);
        avatar::avatarMtxBuild(seed);
      }
      if (stats->selfSeed != 0) {
        _entityAvatarPinataSeedSetMode(seed, kSeedModeSelfSeed);
        ClearVelocity(seed);
        break;
      }
      if (part->shouldStartTimer != 0) {
        StartTimer(seed, stats::statsAvatarSeedGetStandTime(SeedStats(seed)) * part->initialScale, kRestTimeScale);
      }
      PlayAnim(seed, "stand");
      entityAvatarPinataSeedSendDropped(seed);
      ClearVelocity(seed);
      break;
    }
    case kSeedModeSelectedByCursor: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr) {
        SourceOffCube(source);
      }
      interactive = 0;
      pickUp = 0;
      break;
    }
    case kSeedModeOnExcludedSurface:
      if (part->shouldStartTimer != 0) {
        StartTimer(seed, stats::statsAvatarSeedGetStandTime(SeedStats(seed)), kRestTimeScale);
      }
      PlayAnim(seed, "stand");
      break;
    case kSeedModeSelfSeed:
      if (part->shouldStartTimer != 0) {
        part->timer = stats::statsAvatarSeedGetPlantTime(SeedStats(seed)) * part->initialScale;
      }
      PlayAnim(seed, "stand");
      entityAvatarPinataSeedSendDropped(seed);
      break;
    case kSeedModeSeed:
      PlayAnim(seed, "plant");
      if (!IsClient()) {
        avatarInst_s* hole = part->seedHole;
        if (hole != nullptr) {
          part->wasPlantedInASeedHole = 1;
          support::supportPinataMsg_Send_Die(hole, 0, -1.0f);
        }
      }
      interactive = 0;
      pickUp = 0;
      break;
    case kSeedModeRot: {
      SetHealth(seed, kSeedHealthRotten);
      pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(seed), 0, HealthMultiplier(seed, 1.0f));
      scene::scenePinataFoodSource_s* source = part->foodSource;
      source->flags |= scene::kFoodSourceBad;
      PlayAnim(seed, "standrot");
      if (part->shouldStartTimer != 0) {
        StartTimer(seed, 1.0f, kRotTimeScale);
        SetColourTarget(part->colourDisp, kColourRotten);
      }
      support::supportPinataMsg_Send_AbilityModify(seed, kAbilityEat, 0);
      support::supportPinataMsg_Send_AbilityModify(seed, kAbilityPickUp, 0);
      avatar::avatarCalloutExec(&seed->_callout, kCalloutRot, nullptr, nullptr, seed, seed);
      interactive = 0;
      pickUp = 0;
      break;
    }
    case kSeedModeDie:
      SetHealth(seed, kSeedHealthDead);
      support::supportPinataBifExplodeBifAvatar(seed, 1.0f);
      break;
    case kSeedModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(seed, &part->squashEffect) == 0) {
        interactive = 0;
        pickUp = 0;
        break;
      }
      _entityAvatarPinataSeedUnSquash(seed);
      break;
    case kSeedModeBeingEaten: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      part->eatData.timer = 0.0f;
      part->eatData.variable = entityAvatarPinataSeedEaten;
      part->eatData.health = SeedJuiceSize(part->health);
      support::supportPinataAvatarEat_meSetMode(seed, &part->eatData, source, 1);
      support::supportPinataAvatarSetupAvailability(seed, 0);
      interactive = 0;
      pickUp = 0;
      break;
    }
    case kSeedModeDecoy:
    case kSeedModeBeingHarvested:
      support::supportPinataAvatarSetupAvailability(seed, 0);
      interactive = 0;
      pickUp = 0;
      break;
    case kSeedModeMarkedForSale:
      SourceOffCube(part->foodSource);
      break;
    case kSeedModeMarkedForPacking:
      SourceOffCube(part->foodSource);
      interactive = 0;
      pickUp = 0;
      break;
    default:
      break;
  }
  support::meSetEggAbilities(seed, interactive, pickUp);
}
DETIP_NATIVE(sub_8235E520, _entityAvatarPinataSeedSetMode);

// entityAvatarPinataSeedCanBePlanted(seed, scene): whether a seed that is resting (modes 3 to 8, or a decoy) can be
// planted where it lies: no paving under it or under the corners of its radius (7 for a plant of class 6), inside the
// garden's bounds by a margin of 8, on a surface its stats seed on, and (outside a sub garden) with the A* map clear
// around it.
uint32_t entityAvatarPinataSeedCanBePlanted(avatarInst_s* seed, app::appScene_s* scene) {
  const int32_t mode = SeedOf(seed)->mode;
  if (mode < kSeedModeLand || (mode > kSeedModeSeed && mode != kSeedModeDecoy)) {
    return 0;
  }
  const int32_t plantClass = support::supportPinataTagClassify(SeedStats(seed)->produceDb);
  const float radius = plantClass == kTagClassPaving ? kPavingClearance : ModelRadius(seed);
  garden::gardenMain_s* garden = JuiceOf(seed)->garden;
  if (garden == nullptr) {
    garden = scene->game->garden;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(seed, &pos);
  if (garden::gardenPavingIsPavingPresentAtPos(garden, &pos) != nullptr) {
    return 0;
  }
  // The corner's y is never written in the original: the paving test reads x and z.
  ml::mlVec corner{};
  const float right = pos.x + radius;
  const float far = pos.z + radius;
  corner.x = right;
  corner.z = far;
  if (garden::gardenPavingIsPavingPresentAtPos(garden, &corner) != nullptr) {
    return 0;
  }
  const float left = pos.x - radius;
  corner.z = far;
  corner.x = left;
  if (garden::gardenPavingIsPavingPresentAtPos(garden, &corner) != nullptr) {
    return 0;
  }
  const float near = pos.z - radius;
  corner.x = right;
  corner.z = near;
  if (garden::gardenPavingIsPavingPresentAtPos(garden, &corner) != nullptr) {
    return 0;
  }
  corner.x = left;
  corner.z = near;
  if (garden::gardenPavingIsPavingPresentAtPos(garden, &corner) != nullptr) {
    return 0;
  }
  const float bound = static_cast<float>(garden::gardenMainGetHalfSize(garden));
  ml::mlVec at;
  avatar::avatarPosGet(seed, &at);
  const uint32_t surface = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(scene, &at, kSurfaceQuery) & 0xFFu;
  const uint32_t shift = surface & 0x3Fu;
  const uint32_t seedsHere = ((shift & 0x20u) != 0 ? 0u : 1u << shift) & SeedStats(seed)->preferredSurfaces;
  const bool outside = std::fabs(at.x) + kEdgeMargin > bound || std::fabs(at.z) + kEdgeMargin > bound;
  int32_t clear = 1;
  if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
    clear = scene::sceneAStarIsPositionRadiusNoneSolid(&scene->aStar, &at, ModelRadius(seed), nullptr);
  }
  return seedsHere != 0 && !outside && clear != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8235F1F0, entityAvatarPinataSeedCanBePlanted);

// Whether the seed has a food source and whether that is in its partition cube (native only: the net sync files read
// it without the scene's structures).
void entityAvatarPinataSeedGetFoodSourceState(const avatarInst_s* seed, uint32_t* has, uint32_t* enabled) {
  const scene::scenePinataFoodSource_s* source = SeedOf(seed)->foodSource;
  *has = source != nullptr ? 1u : 0u;
  *enabled = source != nullptr && SourceInCube(source) ? 1u : 0u;
}

// The seed's food source taken off its partition cube (native only, inlined in the net sync creates).
void entityAvatarPinataSeedDisableFoodSource(avatarInst_s* seed) {
  SourceOffCube(SeedOf(seed)->foodSource);
}

// The seed's class getter put on the native object factory, its _Serialise on its node type and its eaten callback on
// the save's function addresses (native only).
void entityAvatarPinataSeedInstall() {
  obj::objDefSetClassFuncGet(kDefIdSeed, entityAvatarPinataSeedClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdSeed), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataSeedInst_Serialise>);
  serialise::serialiseFunctionAddressInstall(kSeedEatenAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&entityAvatarPinataSeedEaten));
}

// The seed's fields other modules write inline (native only; their pending headers declare them).
int32_t* entityAvatarPinataSeedGetMode(avatarInst_s* seed) {
  return &SeedOf(seed)->wantedMode;
}

int32_t* entityAvatarPinataSeedGetGrowth(avatarInst_s* seed) {
  return &SeedOf(seed)->nextWantedMode;
}

uint32_t* entityAvatarPinataSeedGetFromShop(avatarInst_s* seed) {
  return &SeedOf(seed)->wasPlantedInASeedHole;
}

Ptr<avatarInst_s>* entityAvatarPinataSeedGetHole(avatarInst_s* seed) {
  return &SeedOf(seed)->seedHole;
}

// The seed hole (+5272).
Ptr<avatarInst_s>* entityAvatarPinataSeedGetSeedHole(avatarInst_s* seed) {
  return &SeedOf(seed)->seedHole;
}

// shouldNotifyAnimalsOnRest (+5276), which the plant's and the tree's seed drops clear.
uint32_t* entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(avatarInst_s* seed) {
  return &SeedOf(seed)->shouldNotifyAnimalsOnRest;
}

int32_t* entityAvatarPinataSeedWantedMode(avatarInst_s* seed) {
  return &SeedOf(seed)->wantedMode;
}

}  // namespace detip::native::entity
