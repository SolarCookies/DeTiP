// entity_avatar_pinata_bifplant_inst, native: a plant instance: its net pack tables, where it may be planted, growing
// old, being killed, the debug catalysts, its construction, destruction and save.

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

// _entityAvatarPinataBifPlantInstSetMode's modes used here.
constexpr uint32_t kModeWaterFlowerBase = 1;
constexpr uint32_t kModeOld = 4;
constexpr uint32_t kModeOldVegetable = 9;
constexpr uint32_t kModeFlowering = 12;
constexpr uint32_t kModeDead = 13;

constexpr int32_t kOwnerWaterFlower = 15;
constexpr int32_t kSpecialAbilityPlaced = 16;  // a vegetable the player placed
constexpr int32_t kTagMixerSlot = 1099;         // a plant of this tag always gets a load balance slot
constexpr uint32_t kCatalystDebug = 16;         // the catalyst the debug adds
constexpr uint32_t kOccupancyFlags = 1031;      // what the pinata avatar's lastCallout word is set to
constexpr uint32_t kAttackAnim = 19;
constexpr uint32_t kRipenAnimSize = 50;
constexpr float kAnimStep = 0.01f;             // 0x820E62A4

// The model mask words a vegetable's player placed plant clears (glModel_s +32 and +104).
constexpr uint32_t kMaskWordHidden = 0;
constexpr uint32_t kMaskWordHidden2 = 18;

// A vegetable placed by the player (special ability 16) clears two words of its model, each behind its own null test.
void ClearPlacedVegetableModel(avatar::avatarInst_s* inst) {
  if (inst->_model.draw.get() != nullptr) {
    gl::glModelGetMaskWords(inst->_model.draw)[kMaskWordHidden] = 0u;
  }
  if (inst->_model.draw.get() != nullptr) {
    gl::glModelGetMaskWords(inst->_model.draw)[kMaskWordHidden2] = 0u;
  }
}

}  // namespace

// _entityAvatarPinataBifPlantInstConstruct(inst, params, fromStream): the juice's handlers set; a new plant (not built
// from a stream) gets its starting fields, its value, its anim mixer, its bif parts and, by its stats' flags, its
// vegetable's ripen anim name, its water flower placement and its deflection; every plant its attack anim, a load
// balance slot of the scene's counter when its stats or tag want one, a water meter unless it is a vegetable, its colour
// display, lifespan and load units, and its anim built at once. Returns 1.
uint32_t _entityAvatarPinataBifPlantInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const StatsPlant* stats = Stats(inst);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  model::modelInst_s* model = inst->_model.draw;
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceHere(juice, entityAvatarPinataBifPlant_meTryWaterFlowerBase);
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, _entityAvatarPinataBifPlantInstSetXZ);
    pinatajuice::pinatajuiceInstSetAdjustOccupancy(juice, entityAvatarPinataBifPlant_meAffectAStar);
    juice->onInsert = entityAvatarPinataBifPlant_meAffectAStarInScene;
  }
  if (fromStream == 0) {
    plant->waitForWaterTimer = 0.0f;
    plant->projectileHitDelayTimer = 0.0f;
    plant->mode = 0;
    plant->timer = 0.0f;
    plant->wantedMode = 1;
    plant->hasTickedMoreThanOnce = 0;
    plant->isBeingWatered = 0;
    plant->wasWarningAboutWater = 0;
    plant->isPermanentlyHappy = 0;
    plant->preferredSurfaces = 0;
    plant->numCatalystsAdded = 0;
    plant->maturity = 2;
    plant->createFlowerHeads = 1;
    plant->receivedBoostFertiliser = 0;
    plant->isHappy = 1;
    plant->treatSurfaceAsExcluded = 0;
    plant->shouldStartTimer = 1;
    plant->stuntedAlertTimer = 0.0f;
    plant->diggableSurfaceRadius = 0.0f;
    plant->specialAbility = stats->weed.specialAbility;
    plant->poisonedBy = nullptr;
    plant->attackTarget = nullptr;
    plant->stuntedAlertHandle = 0xFFFFFFFFu;
    plant->diggableSurfaceWp.z = 0.0f;
    plant->diggableSurfaceWp.y = 0.0f;
    plant->catalystsWaitingToBeAddedList.prevPtr = nullptr;
    plant->diggableSurfaceWp.x = 0.0f;
    plant->catalystsWaitingToBeAddedList.nextPtr = nullptr;
    inst->_pinata.isMature = 0;
    pinataavatar::pinataavatarInstSetMature(inst, 0u);
    pinatajuice::pinatajuiceSetBasicValue(juice, stats->bifcommon.avatarCommon.common.pricing.price);
    const double modifier = entityAvatarPinataBifPlant_meCalculatePlantValueModifier(inst);
    pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(inst), 0u, modifier);
    support::supportPinataAvatarLogPlayerEvent(inst, 2u);
    plant->jointMode = 2;
    plant->lookAt = nullptr;
    uint8_t aid[avatar::kAidSize];
    stats::statsAvatarBifPlantGetSpecAid(stats, aid);
    const uint32_t streams = (support::supportPinataBifSpecGetNumAnims(aid) & 0xFFFFu) + 1;
    if (inst->_anim.mixer.get() != nullptr) {
      anim::animMixerFree(inst->_anim.mixer);
      inst->_anim.mixer = nullptr;
    }
    avatar::avatarAnimAllocMixer(inst, streams);
    plant->curGrowthStage = 0;
    plant->numGrowthStages = stats->bifcommon.numGrowthStages;
    anim::animMixer_s* mixer = inst->_anim.mixer;
    auto* counter = static_cast<bif::bifSpecAnimCounter_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecAnimCounter_s))));
    counter->nextStream = 1;
    counter->mixer = mixer;
    plant->animCounter = counter;
    entityAvatarPinataBifPlantBifPartManagerCreateBifComponents(inst, nullptr);
    if ((stats->plantMask & kBifPlantStatsWeed) != 0) {
      std::snprintf(plant->vegRipenAnim, kRipenAnimSize, "%s", ReactAnimName(kAnimMature));
    }
    if ((stats->plantMask & kBifPlantStatsWaterFlower) != 0) {
      _entityAvatarPinataBifPlantWaterFlowerRePosForBaseJoint(inst);
    }
    if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
      inst->_deflect.surfaceMask = 0;
    } else if (plant->specialAbility == kSpecialAbilityPlaced) {
      ClearPlacedVegetableModel(inst);
    }
    plant->isPastGrowthSpurt = 0;
    if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
      juice->display.showMeter = 1;
    }
    plant->catalystMask = support::meGetCatalystItemCount(AsCommonStats(stats));
  }

  plant->attackAnim = kAttackAnim;
  if (stats->lookAtSun != 0 || avatar_support::PinataAvatarOf(inst)->juice.tag == kTagMixerSlot) {
    uint8_t* counter = params->scene->game->flags;
    const uint8_t slot = counter[7];
    const uint8_t next = static_cast<uint8_t>(slot + 1);
    counter[7] = next;
    if (next > 127) {
      counter[7] = 1;
    }
    anim::animMixer_s* mixer = inst->_anim.mixer;
    mixer->checkLoadBalance = 1;
    mixer->checkLoadBalanceKey = slot;
    mixer->checkLoadBalanceOwner = inst;
  }
  if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
    bif::bifWatermeterCreate(&plant->watermeter, stats->waterMeter, inst);
    // Retail quirk: the juice is written through without the null test the handlers above had.
    juice->display.unknown_08 = 2;
    pinatajuice::pinatajuiceInstSetBifMeterValue(juice);
    const bif::bifWatermeter_s* meter = support::supportPinataMsg_Send_GetWaterMeter(inst);
    juice->display.meterMin = ml::fpu::ConvertToInt32TowardZero(meter->spec.minLevel);
    juice->display.meterMax = ml::fpu::ConvertToInt32TowardZero(meter->spec.levels[6]);
  }
  juice->display.shown = 1;
  bif::bifColourDispInit(&plant->colourDisp, inst, stats->colourDisp);
  bif::bifLifespan_s* lifespan = &plant->lifespan;
  lifespan->growthTime = 0.0f;
  lifespan->owner = inst;
  lifespan->spec = &stats->lifespan;
  lifespan->bestPossibleGrowthTime = stats->lifespan.bestPossibleGrowthTime;
  lifespan->standardGrowthTime = stats->lifespan.standardGrowthTime;
  lifespan->timeUntilOldAge = stats->lifespan.oldAgeTime;
  lifespan->timeUntilDieing = stats->lifespan.dieTime;
  lifespan->timeUntilDead = stats->lifespan.deadTime;
  lifespan->mode = 0;
  lifespan->excludedSurfaceTime = stats->lifespan.excludedSurfaceTime;
  lifespan->prevMode = 0;
  lifespan->deadTimerDuration = stats->lifespan.deadTime;
  plant->volume = 0;
  for (pinataavatar::pinataavatarLoadUnit_u& unit : plant->loadUnits) {
    asset::assetDbPackageManagerInitLoadUnit(&unit.unit);
  }
  pinataavatar::pinataavatarInst_s* pinata = avatar_support::PinataAvatarOf(inst);
  pinata->visible = 0;
  pinata->lastCallout = kOccupancyFlags;
  avatar::meUpdateAnim(inst, kAnimStep);
  avatar::avatarAnimBuildAnimation(inst);
  avatar::avatarMtxBuild(inst);
  avatar::avatarExtentUpdateProximitySphereScale(inst);
  gl::glModelSetDoubleBufferedPoseDirty(model);
  return 1;
}
DETIP_NATIVE(sub_82308F18, _entityAvatarPinataBifPlantInstConstruct);

// _entityAvatarPinataBifPlantInstDestruct(inst): everything the plant allocated freed: its growth stage groups, its
// bif parts and their factory, its anim counter and its waiting catalysts (as many as were counted first); its food
// source removed, its eaten avatar (when it is not already being deleted) taken out of the scene, the eat buffer freed;
// out of the anim manager, and its load units' bundles freed. A vegetable placed by the player clears its model's
// words.
void _entityAvatarPinataBifPlantInstDestruct(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const StatsPlant* stats = Stats(inst);
  int32_t count = 0;
  for (entityAvatarPinataBifPlantCatalyst_s* node = FirstCatalyst(plant); node != nullptr; node = NextCatalyst(node)) {
    ++count;
  }
  plant->mode = 0;
  if (plant->partGrowthStages.get() != nullptr) {
    gl::glMemFree(plant->partGrowthStages);
    plant->partGrowthStages = nullptr;
  }
  if (plant->collaboration.get() != nullptr) {
    bif::bifFactoryDestroyPart(plant->factory, plant->collaboration);
    plant->collaboration = nullptr;
  }
  if (plant->factory.get() != nullptr) {
    gl::glMemFree(plant->factory);
    plant->factory = nullptr;
  }
  if ((stats->plantMask & kBifPlantStatsVegetable) != 0 && plant->specialAbility == kSpecialAbilityPlaced) {
    ClearPlacedVegetableModel(inst);
  }
  if (plant->animCounter.get() != nullptr) {
    gl::glMemFree(plant->animCounter);
    plant->animCounter = nullptr;
  }
  if (count != 0) {
    entityAvatarPinataBifPlantCatalyst_s* node = FirstCatalyst(plant);
    for (int32_t i = 0; node != nullptr && i < count; ++i) {
      entityAvatarPinataBifPlantCatalyst_s* next = NextCatalyst(node);
      Unlink(&node->node);
      gl::glMemFree(node);
      node = next;
    }
  }
  if (plant->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(plant->foodSource);
    plant->foodSource = nullptr;
  }
  avatar::avatarInst_s* eaten = plant->eatData.explodeAvatar;
  if (eaten != nullptr) {
    if (eaten->deleteListNode.prevPtr == nullptr) {
      scene::meRecursiveRemove(eaten->tickTreeNode.childPtr, eaten);
      scene::meRemoveInst(eaten);
    }
    plant->eatData.explodeAvatar = nullptr;
  }
  if (plant->eatData.foodBits.bits.get() != nullptr) {
    gl::glMemFree(plant->eatData.foodBits.bits);
    plant->eatData.foodBits.bits = nullptr;
  }
  if (inst->animManagerList != -1) {
    avatar::avatarAnimManagerUnRegister(inst);
  }
  for (pinataavatar::pinataavatarLoadUnit_u& unit : plant->loadUnits) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit.unit);
  }
}
DETIP_NATIVE(sub_82309370, _entityAvatarPinataBifPlantInstDestruct);

// entityAvatarPinataBifPlantInstInitDataTable(): the plant's pack instances over their entries (the instances live
// with the net sync, entity_avatar_pinata_bifplant_netsync.cpp).
void entityAvatarPinataBifPlantInstInitDataTable() {
  entityAvatarPinataBifPlantNetSyncInitPacks();
}
DETIP_NATIVE(sub_82308DF8, entityAvatarPinataBifPlantInstInitDataTable);

// _entityAvatarPinataBifPlantInstTrySetOldAge(inst): a plant without flowers or vegetables grows old at once; one
// with them once every flower head has grown (a vegetable to its own old mode), else it keeps flowering.
void _entityAvatarPinataBifPlantInstTrySetOldAge(avatar::avatarInst_s* inst) {
  uint32_t grown = 0;
  uint32_t total = 0;
  const StatsPlant* stats = Stats(inst);
  const uint32_t flags = stats->plantMask;
  if ((flags & kBifPlantStatsFlowers) == 0 && (flags & kBifPlantStatsVegetable) == 0) {
    _entityAvatarPinataBifPlantInstSetMode(inst, kModeOld);
    return;
  }
  support::supportPinataMsg_Send_GetNumFlowerHeads(avatar_support::AsAvatar(&BifPlantOf(inst)->collaboration->inst), &total, &grown);
  if (static_cast<int32_t>(grown) != static_cast<int32_t>(total)) {
    _entityAvatarPinataBifPlantInstSetMode(inst, kModeFlowering);
    return;
  }
  _entityAvatarPinataBifPlantInstSetMode(inst, (stats->plantMask & kBifPlantStatsVegetable) != 0 ? kModeOldVegetable : kModeOld);
}
DETIP_NATIVE(sub_823095A8, _entityAvatarPinataBifPlantInstTrySetOldAge);

// _entityAvatarPinataBifPlantInstSetXZ(inst, pos, pyr): the plant moved (the player places it): the place ability
// follows where the cursor may put it, and the plant abilities where it may be planted.
void _entityAvatarPinataBifPlantInstSetXZ(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* pyr) {
  if (pos == nullptr) {
    return;
  }
  app::appScene_s* scene = inst->scene;
  pinataavatar::pinataavatarSetXZ(inst, pos, pyr);
  const uint32_t notPlayers = BifPlantOf(inst)->specialAbility != kSpecialAbilityPlaced ? 1u : 0u;
  const uint32_t canPlace = support::supportPinataCursorCanBePlaced(inst, scene, notPlayers);
  uint32_t canPlant = 0;
  if (canPlace != 0) {
    canPlant = entityAvatarPinataBifPlantInstGetCanBePlanted(inst);
  }
  support::supportPinataMsg_Send_AbilityModify(inst, 12u, canPlace);
  support::supportPinataMsg_Send_AbilityModify(inst, 22u, canPlant);
  support::supportPinataMsg_Send_AbilityModify(inst, 13u, canPlant);
  support::supportPinataMsg_Send_AbilityModify(inst, 8u, canPlant);
}
DETIP_NATIVE(sub_82309678, _entityAvatarPinataBifPlantInstSetXZ);

// entityAvatarPinataBifPlantInstGetCanBePlanted(inst): whether the plant grows on the diggable surface it stands on.
uint32_t entityAvatarPinataBifPlantInstGetCanBePlanted(avatar::avatarInst_s* inst) {
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const uint32_t type = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(inst->scene, &pos, 0u) & 0xFFu;
  // slw: a shift by 32 or more (of the low six bits) gives 0.
  const uint32_t shift = type & 63u;
  const uint32_t bit = shift < 32 ? 1u << shift : 0u;
  return (bit & BifPlantOf(inst)->preferredSurfaces) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82309720, entityAvatarPinataBifPlantInstGetCanBePlanted);

// entityAvatarPinataBifPlantInstSetPreferredSurfaces(inst): the surfaces the plant grows on, from the stats of its
// surface tag.
void entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  plant->preferredSurfaces = 0;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(Stats(inst)->bifcommon.seedTag);
  const stats::statsAvatarSeed_s* seedStats = stats::StatsAs<stats::statsAvatarSeed_s>(unit != nullptr ? unit->common.get() : nullptr);
  plant->preferredSurfaces = seedStats->preferredSurfaces;
  // The unit's use dropped again (statsCommon's close, inlined).
  --unit->refCount;
}
DETIP_NATIVE(sub_82309780, entityAvatarPinataBifPlantInstSetPreferredSurfaces);

// entityAvatarPinataBifplantInstKill(inst): the plant dies; the kill is sent unless this box is a client of a running
// session (one that does not host it).
void entityAvatarPinataBifplantInstKill(avatar::avatarInst_s* inst) {
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session == nullptr || platform::online::liveSessionInstGetState(session) == 0 || platform::online::liveSessionInstGetIsHost(session) != 0) {
    entityAvatarPinataBifPlantNetSyncPackSendKill(inst);
  }
  _entityAvatarPinataBifPlantInstSetMode(inst, kModeDead);
}
DETIP_NATIVE(sub_823097F8, entityAvatarPinataBifplantInstKill);

// entityAvatarPinataBifPlant_meAffectAStarInScene(inst, on) (name proposed): pinataobjAffectAStar for a plant in a
// scene, when on.
void entityAvatarPinataBifPlant_meAffectAStarInScene(avatar::avatarInst_s* inst, uint32_t on) {
  if (inst->scene.get() == nullptr || on == 0) {
    return;
  }
  pinataobj::pinataobjAffectAStar(inst, on);
}
DETIP_NATIVE(sub_82309860, entityAvatarPinataBifPlant_meAffectAStarInScene);

// entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts(inst, count): count catalysts of the plant's bif spec
// added: one for the current growth stage is sent at once (and counted when it took), the others wait in the list.
void entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts(avatar::avatarInst_s* inst, int32_t count) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  auto* spec = static_cast<bif::bifSpecInst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecInst_s))));
  spec->parents.prevPtr = nullptr;
  spec->parents.nextPtr = nullptr;
  bif::bifSpecInstReset(spec);
  uint8_t aid[avatar::kAidSize];
  support::supportPinataMsg_Send_GetBifSpecAid(inst, aid);
  const auto* items = static_cast<const bif::dbBifSpecItem_s*>(asset::assetManOpen_821D1CD0(aid));
  for (int32_t left = count; left > 0; --left) {
    auto* catalyst = static_cast<entityAvatarPinataBifPlantCatalyst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantCatalyst_s))));
    catalyst->catalyst = kCatalystDebug;
    const int32_t stage = bif::bifSpecGetPartCatalystGrowthStage(spec, items, 0u);
    catalyst->growthStage = stage;
    if (stage == plant->curGrowthStage) {
      const uint32_t took = support::supportPinataMsg_Send_Catalyst(avatar_support::AsAvatar(&plant->collaboration->inst), catalyst->catalyst, 1u, inst->scene, -1);
      plant->numCatalystsAdded = (took != 0 ? 1 : 0) + plant->numCatalystsAdded;
      gl::glMemFree(catalyst);
      continue;
    }
    ds::dsLinkedListNode_s* last = &plant->catalystsWaitingToBeAddedList;
    if (plant->catalystsWaitingToBeAddedList.nextPtr != nullptr) {
      do {
        last = last->nextPtr;
      } while (last->nextPtr != nullptr);
    }
    last->nextPtr = &catalyst->node;
    catalyst->node.prevPtr = last;
    catalyst->node.nextPtr = nullptr;
  }
  gl::glMemFree(spec);
  asset::assetManCloseData(items);
}
DETIP_NATIVE(sub_82309880, entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts);

// entityAvatarPinataBifPlant_meTryWaterFlowerBase(inst) (name proposed): a water flower owned by kind 15 is moved to
// its base joint, turned as the scene needs and set to its base mode. Returns 1.
uint32_t entityAvatarPinataBifPlant_meTryWaterFlowerBase(avatar::avatarInst_s* inst) {
  if ((Stats(inst)->plantMask & kBifPlantStatsWaterFlower) != 0 && support::supportPinataMsg_Send_GetOwner(inst) == kOwnerWaterFlower) {
    _entityAvatarPinataBifPlantWaterFlowerRePosForBaseJoint(inst);
    meSetRequiredRotation(inst, inst->scene);
    _entityAvatarPinataBifPlantInstSetMode(inst, kModeWaterFlowerBase);
  }
  return 1;
}
DETIP_NATIVE(sub_82309B38, entityAvatarPinataBifPlant_meTryWaterFlowerBase);

// entityAvatarPinataBifPlant_meAffectAStar(inst, affect): a plant in a scene marks (or unmarks) the diggable
// surface's plant blocks under it, unless this box is a client: over its blocking volume's sphere when its stats say
// so (the water flower bit), else over its model's radius times its scale. Then its occupancy (its juice's stats) is
// adjusted.
void entityAvatarPinataBifPlant_meAffectAStar(avatar::avatarInst_s* inst, uint32_t affect) {
  constexpr uint32_t kVolumeBlocking = 0x200000;
  if (inst->scene.get() == nullptr) {
    return;
  }
  if (!IsClient()) {
    const StatsPlant* stats = Stats(inst);
    diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(inst->scene->game->garden);
    ml::mlVec pos;
    double radius = 0.0f;
    if ((stats->plantMask & kBifPlantStatsWaterFlower) != 0) {
      const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(inst, kVolumeBlocking, 0u, 0xFFFFFFFFu, 1u);
      model::modelInst_s* model = inst->_model.draw;
      anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
      // The avatar's volume unit is its model's volume record.
      radius = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &inst->_mtx.basis, pose, &pos);
    } else {
      const db::dbModel_s* model = inst->_model.model;
      const float* bounds = model != nullptr ? db::dbModelGetBoundsRadius(model) : nullptr;
      if (bounds != nullptr) {
        const float scaled = inst->_model.scale.z * *bounds;
        radius = std::fabs(scaled * inst->scale.z);
      }
    }
    avatar::avatarPosGet(inst, &pos);
    diggablesurface::diggablesurfacePlantUpdateAtWp(surface, &pos, static_cast<float>(radius), affect);
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  const stats::statsManagerUnit_s* unit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  const StatsPlant* juiceStats = stats::StatsAs<StatsPlant>(unit != nullptr ? unit->common.get() : nullptr);
  pinataavatar::pinataAvatarAdjustOccupancy(inst, affect, juiceStats != nullptr ? juiceStats->bifcommon.avatarCommon.common.canConstrainAStarFreeSpace : 0u);
}
DETIP_NATIVE(sub_823099A8, entityAvatarPinataBifPlant_meAffectAStar);

namespace {

// entityAvatarPinataBifPlantInst_Serialise's node types.
constexpr uint32_t kNodeListNode = 1003;
constexpr uint32_t kNodeGroup = 19;
constexpr uint32_t kNodeVec = 1014;
constexpr uint32_t kNodeWatermeter = 0xFFFF80F0u;   // -32528 as the original passes it
constexpr uint32_t kNodeLifespan = 0xFFFF80ECu;     // -32532
constexpr uint32_t kNodeColourDisp = 0xFFFF80EAu;   // -32534
constexpr uint32_t kNodeVolume = 0xFFFF80EFu;       // -32529
constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;      // -19463
constexpr uint32_t kNodeLookAt = 11008;
constexpr uint32_t kNodeGrowthStage = 0xFFFF80F6u;  // -32522

// The bytes from one field of the plant to the end of another: what a group of them saves as a sub structure.
template <typename First, typename Last>
uint32_t Span(const First* first, const Last* last) {
  return static_cast<uint32_t>(reinterpret_cast<const uint8_t*>(last + 1) - reinterpret_cast<const uint8_t*>(first));
}

// A group of the plant's fields saved as a sub structure: begin, the body, end; a failed begin clears the group.
template <typename Body>
void SerialiseGroup(serialise::serialiseStream_s* stream, void* group, const char* name, uint32_t size, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, group, name, kNodeGroup, 0u) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, group, size);
}

// The joint manipulation's look at: a read stream (or its stub) that finds its node makes a blank one in the scene's
// look ats and reads it; any other stream writes the one the plant has, when it has one.
void SerialiseLookAt(serialise::serialiseStream_s* stream, Ptr<scene::sceneLookAt_s>* field, app::appScene_s* scene) {
  const uint32_t type = stream->streamType;
  scene::sceneLookAt_s* lookAt = nullptr;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeLookAt, "lookAt", 1u);
    if (node == nullptr) {
      return;
    }
    lookAt = scene::sceneLookAtInsertBlank(&scene->lookat);
    serialise::serialiseStreamReadBeginStructureX2(stream, node, lookAt, "lookAt", kNodeLookAt);
    *field = lookAt;
  } else {
    lookAt = field->get();
    if (lookAt == nullptr) {
      return;
    }
    serialise::serialiseStreamWriteBeginStructureX(stream, lookAt, "lookAt", kNodeLookAt, 1u);
  }
  scene::sceneLookAt_Serialise(stream, lookAt);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The plant's bif parts: a read stream (or its stub) makes the anim counter anew and, once pushed, builds the parts
// from the stats with the stream as the factory's stream; any other stream, once pushed, writes the part object and
// its parts.
void SerialiseBifParts(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    anim::animMixer_s* mixer = inst->_anim.mixer;
    auto* counter = static_cast<bif::bifSpecAnimCounter_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecAnimCounter_s))));
    counter->nextStream = 1;
    counter->mixer = mixer;
    plant->animCounter = counter;
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    entityAvatarPinataBifPlantBifPartManagerCreateBifComponents(inst, stream);
  } else {
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    obj::objInst_s* part = plant->collaboration.get() != nullptr ? &plant->collaboration->inst : nullptr;
    serialise::serialiseStreamRW_ObjectX(stream, &part, "bifPart", nullptr);
    support::supportPinataBifSerialiseParts(plant->collaboration, stream);
  }
  stream->isSerialisingLoop = 0;
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// entityAvatarPinataBifPlantInst_Serialise(stream, inst): a plant: its list node, modes, timer, anim, happiness, water
// meter, watering, lifespan, colour display, volume, growth, waiting catalysts, maturity, seeds, flower heads,
// fertiliser, surface, food source, eat data, timers, stunted alert, its vegetable (ripen anim, joint, move), its weed
// (special ability, poisoner, attack target), its joint manipulation (mode, look at), cheats, surfaces, its bif parts
// and their growth stages. The soil effect's handle is reset to -1 on a read.
int32_t entityAvatarPinataBifPlantInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  using namespace serialise;
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  app::appScene_s* scene = inst->scene;
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataBifPlantInst_s>());
  RWStructure(stream, &plant->listNode, "listNode", kNodeListNode, 1u, ds::dsLinkedListNode_Serialise);
  RWIntLeaveSuccess(stream, &plant->mode, "mode");
  RWIntLeaveSuccess(stream, &plant->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &plant->animMode, "animMode");
  RWIntLeaveSuccess(stream, &plant->prevMode, "prevMode");
  RWFloat(stream, &plant->timer, "timer");
  RWIntLeaveSuccess(stream, &plant->animID, "animID");
  RWBool(stream, &plant->isHappy, "isHappy");
  RWBool(stream, &plant->isPermanentlyHappy, "isPermanentlyHappy");
  plant->soilFx = stream->streamType == kStreamRead ? -1 : plant->soilFx;
  RWStructure(stream, &plant->watermeter, "watermeter", kNodeWatermeter, 1u, bif::bifWatermeter_Serialise);
  RWBool(stream, &plant->isBeingWatered, "isBeingWatered");
  RWFloat(stream, &plant->waitForWaterTimer, "waitForWaterTimer");
  RWFloat(stream, &plant->projectileHitDelayTimer, "projectileHitDelayTimer");
  RWStructure(stream, &plant->lifespan, "lifespan", kNodeLifespan, 1u, bif::bifLifespan_Serialise);
  RWStructure(stream, &plant->colourDisp, "colourDisp", kNodeColourDisp, 1u, bif::bifColourDisp_Serialise);
  RWStructure(stream, &plant->volume, "volume", kNodeVolume, 1u, bif::bifVolume_Serialise);
  RWBool(stream, &plant->isPastGrowthSpurt, "isPastGrowthSpurt");
  RWBool(stream, &plant->hasTickedMoreThanOnce, "hasTickedMoreThanOnce");
  RWInt(stream, &plant->growingBifPartCount, "growingBifPartCount");
  RWInt(stream, &plant->numGrowthStages, "numGrowthStages");
  RWInt(stream, &plant->curGrowthStage, "curGrowthStage");
  RWBool(stream, &plant->wasWarningAboutWater, "wasWarningAboutWater");
  RWStructure(stream, &plant->catalystsWaitingToBeAddedList, "catalystsWaitingToBeAddedList", kNodeListNode, 1u, ds::dsLinkedListNode_Serialise);
  RWInt(stream, &plant->numCatalystsAdded, "numCatalystsAdded");
  RWIntLeaveSuccess(stream, &plant->maturity, "maturity");
  RWInt(stream, &plant->numSeedsProduced, "numSeedsProduced");
  RWBool(stream, &plant->createFlowerHeads, "createFlowerHeads");
  RWBool(stream, &plant->receivedBoostFertiliser, "receivedBoostFertiliser");
  RWBool(stream, &plant->treatSurfaceAsExcluded, "treatSurfaceAsExcluded");
  food_serialise::SerialiseFoodSource(stream, &plant->foodSource, &inst->scene->game->foodSource, "foodSource");
  RWStructure(stream, &plant->eatData, "eatData", kNodeEatData, 1u, support::supportPinataAvatarEatData_Serialise);
  RWBool(stream, &plant->shouldStartTimer, "shouldStartTimer");
  RWInt(stream, &plant->catalystMask, "catalystMask");
  RWFloat(stream, &plant->stuntedAlertTimer, "stuntedAlertTimer");
  serialiseStreamRW_XuiHandleX(stream, &plant->stuntedAlertHandle, "stuntedAlertHandle");
  const uint32_t vegetableSize = Span(&plant->vegRipenAnim, &plant->moveData);
  SerialiseGroup(stream, plant->vegRipenAnim, "vegetable", vegetableSize, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, vegetableSize);
    serialiseStreamRW_StringX(stream, plant->vegRipenAnim, "vegRipenAnim", static_cast<uint32_t>(sizeof(plant->vegRipenAnim)));
    RWShort(stream, &plant->jointRef, "jointRef");
    RWStructure(stream, &plant->curJtWp, "curJtWp", kNodeVec, 1u, ml::mlVec_Serialise);
    RWStructure(stream, &plant->moveData, "moveData", kNodeVec, 1u, ml::mlVec_Serialise);
  });
  const uint32_t weedSize = Span(&plant->specialAbility, &plant->unknown_113E);
  SerialiseGroup(stream, &plant->specialAbility, "weed", weedSize, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, weedSize);
    RWIntLeaveSuccess(stream, &plant->specialAbility, "specialAbility");
    RWPointer(stream, &plant->poisonedBy, "poisonedBy");
    RWPointer(stream, &plant->attackTarget, "attackTarget");
  });
  const uint32_t jointSize = Span(&plant->jointMode, &plant->lookAt);
  SerialiseGroup(stream, &plant->jointMode, "jointManipulation", jointSize, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, jointSize);
    RWIntLeaveSuccess(stream, &plant->jointMode, "mode");
    SerialiseLookAt(stream, &plant->lookAt, scene);
  });
  RWInt(stream, &plant->cheatFlags, "cheatFlags");
  RWInt(stream, &plant->preferredSurfaces, "preferredSurfaces");
  RWByteLeaveSuccess(stream, &plant->prevSurface, "prevSurface");
  RWStructure(stream, &plant->diggableSurfaceWp, "diggableSurfaceWp", kNodeVec, 1u, ml::mlVec_Serialise);
  RWFloat(stream, &plant->diggableSurfaceRadius, "diggableSurfaceRadius");
  SerialiseBifParts(stream, inst);
  if (plant->partGrowthStages.get() != nullptr) {
    stream->isSerialisingLoop = 1;
    for (int32_t i = 0; i < plant->numGrowthStages; ++i) {
      // The stage's address is read again for each step, as the original does.
      if (serialiseStreamRW_BeginStructureX(stream, &plant->partGrowthStages.get()[i], "partGrowthStages", kNodeGrowthStage, 1u) != 0) {
        support::supportPinataBifMsgRelayGrowthStage_Serialise(stream, &plant->partGrowthStages.get()[i]);
        if (serialiseStreamRW_EndStructureX2(stream) != 0) {
          continue;
        }
      }
      serialiseStreamRW_Failed(stream, &plant->partGrowthStages.get()[i], static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantGrowthStage_s)));
    }
    stream->isSerialisingLoop = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82309BC0, entityAvatarPinataBifPlantInst_Serialise);

}  // namespace detip::native::entity
