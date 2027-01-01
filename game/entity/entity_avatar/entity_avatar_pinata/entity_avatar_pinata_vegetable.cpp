// entity_avatar_pinata_vegetable, native: the vegetables growing in the garden: their construction (colour display,
// lifespan, squash effect), their end, their mode changes, being killed by the spade, being unsquashed, their abilities
// and save (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable.cpp).

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::bif {

// bifLifespan_Serialise (sub_822B2BF8) and bifColourDisp_Serialise (sub_822B2200), not native yet (bif.h). (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t bifLifespan_Serialise(serialise::serialiseStream_s* stream, bifLifespan_s* lifespan);
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp);

}  // namespace detip::native::bif

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr int32_t kDefIdVegetable = 53;

constexpr float kSizeScales[] = {std::bit_cast<float>(0x3F99999Au), 1.5f, 2.0f};  // 0x821611E8, 0x820F5AA8, 0x820E6F80
constexpr int32_t kFoodSourceKind = 4;
constexpr int32_t kCalloutDropped = 70;
constexpr int32_t kCalloutRotten = 127;
constexpr uint32_t kSurfaceMaskSolid = 4;
constexpr uint32_t kColourOrigin = 5;  // the colour display's first reasons
constexpr uint32_t kColourTarget = 3;
constexpr uint32_t kColourRotten = 5;
constexpr int32_t kLifespanRipening = 2;
constexpr int32_t kLifespanRotting = 3;
constexpr int32_t kLifespanExcluded = 5;

// The colour displacement's target set to `reason` unless it is already (bifColourDispSetTargetReason, inlined): the
// old target becomes the origin and the blend timer takes the reason's blend time.
void SetColourTarget(bif::bifColourDisp_s* disp, uint32_t reason) {
  const uint32_t current = disp->targetReason;
  if (current == reason) {
    return;
  }
  disp->originReason = current;
  disp->targetReason = reason;
  disp->blendTimer = disp->spec.reasons[reason].blendTime;
}

// A structure the vegetable points at, registered, through its serialiser. A read stream whose begin fails drops the
// pointer; the stream does not fail.
template <typename T>
void SerialisePointedMember(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, field->get(), name, nodeType, 1) != 0) {
    serialise(stream, field->get());
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    *field = nullptr;
  }
}

}  // namespace

// _entityAvatarPinataVegetableInstConstruct(vegetable, params, loading): a new vegetable (not loading) starts mature and
// unripe, at full health, wanting to rest, with values 100 and 50, landing on "land"; every vegetable gets the juice's
// calls, its colour display, its lifespan (from its stats' times), its squash effect and its harvest wobble's asset.
// Returns 1. (Without stats the original reads them from guest address 0; a native vegetable has its stats.)
uint32_t _entityAvatarPinataVegetableInstConstruct(avatarInst_s* veg, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  const entityAvatarPinataVegetableParams_s* own = VegetableParamsOf(params);
  const stats::statsAvatarVegetable_s* stats = VegetableStats(veg);
  if (loading == 0) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
    part->timer = 0.0f;
    part->mode = 0;
    part->prevMode = 0;
    part->wantedMode = 0;
    part->nextWantedMode = 0;
    part->health = 1.0f;
    part->maturity = kVegetableMaturityMature;
    part->matureValueScale = 100;
    part->oldValueScale = 50;
    juice->health = 1.0f;
    part->createdFromPlant = 0;
    part->shouldStartTimer = 1;
    part->size = 0;
    libcmt::sprintf_s(part->landAnim, kVegetableAnimNameSize, "land");
    pinataavatar::pinataavatarSetYOffset(veg);
    veg->_pinata.isMature = 0;
    pinataavatar::pinataavatarInstSetMature(veg, 0);
    entityAvatarPinataVegetableSetJuiceValue(veg);
  }
  part->settleFrames = -1;
  pinatajuice::pinatajuiceInst_s* owner = JuiceOf(veg);
  if (owner != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceHere(owner, vegetable::ReturnOne);
    pinatajuice::pinatajuiceInstSetHardImpactHandler(owner, support::supportPinataImpactHandleImpact);
    pinatajuice::pinatajuiceInstSetOnSetXZ(owner, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  part->colourDisp = bif::bifColourDispCreate(veg, stats->colourDisp, kColourOrigin, kColourTarget);
  auto* lifespan = static_cast<bif::bifLifespan_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifLifespan_s))));
  lifespan->growthTime = 0.0f;
  lifespan->owner = veg;
  lifespan->spec = &stats->lifespan;
  lifespan->bestPossibleGrowthTime = stats->lifespan.bestPossibleGrowthTime;
  lifespan->standardGrowthTime = stats->lifespan.standardGrowthTime;
  lifespan->timeUntilOldAge = stats->lifespan.oldAgeTime;
  lifespan->timeUntilDieing = stats->lifespan.dieTime;
  lifespan->timeUntilDead = stats->lifespan.deadTime;
  lifespan->excludedSurfaceTime = stats->lifespan.excludedSurfaceTime;
  lifespan->mode = 0;
  lifespan->prevMode = 0;
  lifespan->deadTimerDuration = stats->lifespan.deadTime;
  lifespan->cheatFlags = 0;
  part->lifespan = lifespan;
  support::supportPinataAvatarSquashInitSquashEffect(veg, &part->squashEffect, own->squashAsset);
  libcmt::strncpy_s(part->harvestData.wobbleAsset, kVegetableAssetTextSize, own->wobbleAsset, kVegetableAssetTextSize - 1);
  part->netCorrection = 0;
  return 1;
}
DETIP_NATIVE(sub_8237A1A8, _entityAvatarPinataVegetableInstConstruct);

// entityAvatarPinataVegetableInst_Serialise(stream, veg): colourDisp, lifespan, mode, prevMode, wantedMode,
// nextWantedMode, maturity, foodSource, timer, matureValueScale, oldValueScale, landAnim, createdFromPlant,
// squashEffect, eatData, harvestData, health, shouldStartTimer (a word the original saves as a float), size and
// shouldNotifyAnimalsOnRest.
int32_t entityAvatarPinataVegetableInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* veg) {
  using namespace serialise;
  constexpr uint32_t kNodeColourDisp = 0xFFFF80EAu;    // -32534 as the original passes it
  constexpr uint32_t kNodeLifespan = 0xFFFF80ECu;      // -32532
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;  // -19456
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;       // -19463
  constexpr uint32_t kNodeHarvest = 0xFFFFB3FCu;       // -19460
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  scene::scenePinataFoodSourceWorkspace_s* sources = FoodSources(veg->scene);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataVegetableInst_s>());
  SerialisePointedMember(stream, &part->colourDisp, "colourDisp", kNodeColourDisp, bif::bifColourDisp_Serialise);
  SerialisePointedMember(stream, &part->lifespan, "lifespan", kNodeLifespan, bif::bifLifespan_Serialise);
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &part->nextWantedMode, "nextWantedMode");
  RWIntLeaveSuccess(stream, &part->maturity, "maturity");
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  RWFloat(stream, &part->timer, "timer");
  RWInt(stream, &part->matureValueScale, "matureValueScale");
  RWInt(stream, &part->oldValueScale, "oldValueScale");
  RWString(stream, part->landAnim, kVegetableAnimNameSize, "landAnim");
  RWBool(stream, &part->createdFromPlant, "createdFromPlant");
  RWStructure(stream, &part->squashEffect, "squashEffect", kNodeSquashEffect, 1, support::supportPinataAvatarSquashScaleEffect_Serialise);
  RWStructure(stream, &part->eatData, "eatData", kNodeEatData, 1, support::supportPinataAvatarEatData_Serialise);
  RWStructure(stream, &part->harvestData, "harvestData", kNodeHarvest, 1, support::supportPinataAvatarHarvest_Serialise);
  RWFloat(stream, &part->health, "health");
  RWFloat(stream, reinterpret_cast<float*>(&part->shouldStartTimer), "shouldStartTimer");
  RWIntLeaveSuccess(stream, &part->size, "size");
  RWBool(stream, &part->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  return 1;
}
DETIP_NATIVE(sub_8237AE18, entityAvatarPinataVegetableInst_Serialise);

// _entityAvatarPinataVegetableInstDestruct(vegetable): its colour display, lifespan and food source freed, its eat state
// released and its owner's patch up task cancelled.
void _entityAvatarPinataVegetableInstDestruct(avatarInst_s* veg) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  if (part->colourDisp.get() != nullptr) {
    gl::glMemFree(part->colourDisp);
    part->colourDisp = nullptr;
  }
  if (part->lifespan.get() != nullptr) {
    gl::glMemFree(part->lifespan);
    part->lifespan = nullptr;
  }
  if (part->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(part->foodSource);
    part->foodSource = nullptr;
  }
  support::supportPinataAvatarEatRelease(&part->eatData);
  Ptr<game::gameIdPatchupTask_s>* task = &part->squashEffect.patchupTask;
  if (task->get() != nullptr) {
    game::gameIdPatchupCancelTask(*task);
    *task = nullptr;
  }
}
DETIP_NATIVE(sub_8237A398, _entityAvatarPinataVegetableInstDestruct);

// _entityAvatarPinataVegetableKilledBySpade(vegetable): the vegetable scaled to its size's scale (1, 1.2, 1.5 or 2 times
// its z scale) when it is not already (its matrix marked stale and its scale dirty), its matrix rebuilt, its squish mature anim started, and
// mode 5.
void _entityAvatarPinataVegetableKilledBySpade(avatarInst_s* veg) {
  const entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  float factor = 1.0f;
  const int32_t size = part->size;
  if (size >= 1 && size <= 3) {
    factor = kSizeScales[size - 1];
  }
  const float scaleZ = veg->scale.z;
  const float scale = scaleZ * factor;
  if (!(veg->scale.x == scale) || !(veg->scale.y == scale) || !(scaleZ == scale)) {
    const uint32_t flags = veg->objectInstance._netsync.actualDirtyFlags;
    veg->scale = {scale, scale, scale};
    veg->_mtx.isValid = 0;
    veg->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
  avatar::avatarMtxBuild(veg);
  PlayAnim(veg, "squishmature");
  _entityAvatarPinataVegetableSetMode(veg, kVegetableModeKilled);
}
DETIP_NATIVE(sub_8237AB78, _entityAvatarPinataVegetableKilledBySpade);

// _entityAvatarPinataVegetableUnSquash(vegetable): a squashed vegetable back in its previous mode, its squash set going,
// colliding again and its abilities on (eatable when mature). (The original passes no avatar to the squash's set mode.)
void _entityAvatarPinataVegetableUnSquash(avatarInst_s* veg) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  if (part->mode != kVegetableModeSquashed) {
    return;
  }
  part->mode = part->prevMode;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, 1);
  veg->_deflect.surfaceMask = kSurfaceMaskSolid;
  meSetVegAbilities(veg, 1, part->maturity == kVegetableMaturityMature ? 1u : 0u, 1);
}
DETIP_NATIVE(sub_8237AC80, _entityAvatarPinataVegetableUnSquash);

// rex_dbLoctextInitLoctextAsset (IDA name): answers 1, which the pinata juices use as their place here call.
uint32_t vegetable::ReturnOne([[maybe_unused]] avatarInst_s* avatar) {
  return 1;
}
DETIP_NATIVE(sub_8237ACF8, vegetable::ReturnOne);

// meSetVegAbilities(vegetable, on, eatable, extra): the vegetable's abilities 3, 4, 10, 9, 122, 5, 6, 45 and 47 set to
// `on`, 155, 157, 158 and 159 to `eatable`, and 2 when on or `extra`.
void meSetVegAbilities(avatarInst_s* veg, uint32_t on, uint32_t eatable, uint32_t extra) {
  for (const uint32_t ability : {3u, 4u, 10u, 9u, 122u, 5u, 6u, 45u, 47u}) {
    support::supportPinataMsg_Send_AbilityModify(veg, ability, on);
  }
  for (const uint32_t ability : {155u, 157u, 158u, 159u}) {
    support::supportPinataMsg_Send_AbilityModify(veg, ability, eatable);
  }
  support::supportPinataMsg_Send_AbilityModify(veg, 2, (on != 0 || extra != 0) ? 1u : 0u);
}
DETIP_NATIVE(sub_8237AD00, meSetVegAbilities);

// _entityAvatarPinataVegetableSetMode(vegetable, mode): the vegetable leaves its mode (back in its food source's
// partition cube when it was growing, carried or held; landed where the host put it when it was thrown, which also
// turns a plain mode 1 into 3 for a mature vegetable and 6 for the rest; unsquashed when it was squashed) and enters the
// new one: 1 growing (out of the cube, and on a client its anim played and paused), 2 thrown (its anim going, put on the
// ground, the drop callout), 3 resting (its lifespan running, the nearest animal told it dropped), 4, 11 and 12 out of
// the cube, 6 rotten (its colour and lifespan ending, the rot callout, rotten and worth nothing), 7 exploded (by its
// size), 8 squashed, 9 eaten, 13 its anim at full speed. Its abilities follow the mode.
void _entityAvatarPinataVegetableSetMode(avatarInst_s* veg, int32_t mode) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  pinataavatar::pinataavatarInst_s* pinata = avatar_support::PinataAvatarOf(veg);
  const int32_t old = part->mode;
  if (old == mode) {
    return;
  }
  bool scaledExplosion = true;
  switch (old) {
    case kVegetableModeOwned:
      support::supportPinataAvatarSetupAvailability(veg, 1);
      part->shouldStartTimer = 1;
      break;
    case kVegetableModeResting:
    case kVegetableModeRotten:
    case kVegetableModeExploded:
      part->shouldStartTimer = 1;
      break;
    case kVegetableModeSquashed: {
      const int32_t state = part->squashEffect.mode;
      if (state == 2 || state == 3 || state == 4) {
        support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, veg);
      }
      part->shouldStartTimer = 1;
      break;
    }
    case kVegetableModeGrowing: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source == nullptr) {
        break;
      }
      SourceBackInCube(source);
      ml::mlVec pos;
      avatar::avatarPosGet(veg, &pos);
      scene::scenePinataFoodSource_s* current = part->foodSource;
      scene::scenePinataFoodSourceUpdate(current, &pos, current->manager->scene);
      break;
    }
    case kVegetableModeCarried:
    case kVegetableModeHeld:
      SourceBackInCube(part->foodSource);
      part->shouldStartTimer = 0;
      break;
    case kVegetableModePickedUp:
      part->shouldStartTimer = 0;
      break;
    case kVegetableModeThrown: {
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
      model::modelInst_s* model = veg->_model.draw;
      uint32_t& landing = juice->speechevents.unknown_1C[1];  // the juice's landing flags (+0x324): bit 0 the host placed it
      if (!IsClient() && (landing & 1u) == 0) {
        support::supportPinataAvatarNetSyncSendForcePositionAndLand(veg, &veg->position, 1);
      } else if (part->netCorrection != 0) {
        // The host's position (its y is the original frame's word between, never written; 0 here).
        const float x = part->netCorrectionX;
        part->netCorrection = 0;
        ml::mlVec pos{};
        pos.x = x;
        pos.z = part->netCorrectionZ;
        support::supportPinataAvatarNetSyncCalcNewPos(veg, &pos, 0);
      }
      gl::glModelSetDoubleBufferedPoseDirty(model);
      landing &= ~3u;
      if (mode == kVegetableModeGrowing) {
        mode = part->maturity == kVegetableMaturityMature ? kVegetableModeResting : kVegetableModeRotten;
      }
      break;
    }
    case kVegetableModeKilled:
      scaledExplosion = false;
      break;
    default:
      break;
  }
  const int32_t previous = part->mode;
  part->mode = mode;
  uint32_t on = 1;
  uint32_t eatable = 1;
  uint32_t extra = 1;
  switch (mode) {
    case kVegetableModeGrowing: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (SourceInCube(source)) {
        SourceOffCube(source);
      }
      on = 0;
      eatable = 0;
      if (IsClient() && previous != kVegetableModePickedUp) {
        PlayAnim(veg, part->landAnim);
        anim::animMixer_s* mixer = veg->_anim.mixer;
        if (mixer != nullptr) {
          MixerPauseStep(mixer, 1);
        }
      }
      break;
    }
    case kVegetableModeThrown: {
      anim::animMixer_s* mixer = veg->_anim.mixer;
      anim::animCtrl_s* ctrl = mixer != nullptr ? mixer->streamUnits.get()[0].anCtrl.get() : nullptr;
      if (ctrl != nullptr && ctrl->paused != 0) {
        MixerPauseStep(mixer, 0xFF);
      } else {
        PlayAnim(veg, part->landAnim);
        avatar::avatarAnimPostAttachUpdate(veg);
      }
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(veg, nullptr, nullptr);
      avatar::avatarCalloutExec(&veg->_callout, kCalloutDropped, nullptr, nullptr, veg, veg);
      pinata->velocity = {};
      on = 0;
      eatable = 0;
      break;
    }
    case kVegetableModeResting:
      if (part->shouldStartTimer != 0) {
        bif::bifLifespanSetMode(part->lifespan, kLifespanRipening);
      }
      if (part->shouldNotifyAnimalsOnRest != 0) {
        support::supportPinataAvatarSendAvatarDroppedToNearestAnimal(veg);
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
        app::appScene_s* scene = veg->scene;
        if (juice != nullptr && scene != nullptr) {
          garden::gardenMain_s* garden = scene->game->garden;
          juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
        }
        part->shouldNotifyAnimalsOnRest = 0;
      }
      break;
    case kVegetableModeRotten: {
      if (part->shouldStartTimer != 0) {
        SetColourTarget(part->colourDisp, kColourRotten);
        bif::bifLifespan_s* lifespan = part->lifespan;
        const int32_t lifespanMode = lifespan->mode;
        if (lifespanMode != kLifespanRotting) {
          if (lifespanMode == kLifespanExcluded) {
            lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
          }
          lifespan->timeUntilOldAge = 0.0f;
          lifespan->mode = kLifespanRotting;
        }
        if (garden::CheckSpace() != 0) {
          // A full garden rots its vegetables four times as fast.
          bif::bifLifespan_s* rotting = part->lifespan;
          rotting->timeUntilDieing *= 0.25f;
        }
      }
      avatar::avatarEmitterReleaseAll(veg);
      avatar::avatarCalloutExec(&veg->_callout, kCalloutRotten, nullptr, nullptr, veg, veg);
      veg->_pinata.isMature = 1;
      part->maturity = kVegetableMaturityRotten;
      pinataavatar::pinataavatarInstSetMature(veg, 1);
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
      part->health = 0.0f;
      juice->health = 0.0f;
      entityAvatarPinataVegetableSetJuiceValue(veg);
      eatable = 0;
      break;
    }
    case kVegetableModeExploded: {
      float scale = 1.0f;
      if (scaledExplosion) {
        const int32_t size = part->size;
        if (size >= 1 && size <= 3) {
          scale = kSizeScales[size - 1];
        }
      }
      support::supportPinataBifExplodeBifAvatar(veg, scale);
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
      part->health = 0.0f;
      juice->health = 0.0f;
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    }
    case kVegetableModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(veg, &part->squashEffect) != 0) {
        _entityAvatarPinataVegetableUnSquash(veg);
        return;
      }
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    case kVegetableModeEaten: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      part->eatData.health = part->health;
      part->eatData.variable = nullptr;
      part->eatData.timer = 0.0f;
      support::supportPinataAvatarEat_meSetMode(veg, &part->eatData, source, 1);
      support::supportPinataAvatarSetupAvailability(veg, 0);
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    }
    case kVegetableModeKilled:
    case kVegetableModeHarvested:
      support::supportPinataAvatarSetupAvailability(veg, 0);
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    case kVegetableModeCarried:
      SourceOffCube(part->foodSource);
      eatable = 0;
      break;
    case kVegetableModePickedUp: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr) {
        SourceOffCube(source);
      }
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    }
    case kVegetableModeHeld:
      SourceOffCube(part->foodSource);
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    case kVegetableModeOwned: {
      PlayAnim(veg, part->landAnim);
      anim::animMixer_s* mixer = veg->_anim.mixer;
      if (mixer != nullptr) {
        avatar::animMixerSetStreamCycle(mixer, 0, 1.0f);
      }
      support::supportPinataAvatarSetupAvailability(veg, 0);
      on = 0;
      eatable = 0;
      extra = 0;
      break;
    }
    default:
      on = 0;
      eatable = 0;
      extra = 0;
      break;
  }
  meSetVegAbilities(veg, on, eatable, extra);
}
DETIP_NATIVE(sub_8237A430, _entityAvatarPinataVegetableSetMode);

// The food source a net sync create makes for the vegetable in the scene's garden (kind 4; native only, inlined in the
// original).
void entityAvatarPinataVegetableInsertFoodSource(avatarInst_s* veg, app::appScene_s* scene) {
  VegetableOf(veg)->foodSource = scene::scenePinataFoodSourceInsert(FoodSources(scene), veg, veg, nullptr, kFoodSourceKind, 1);
}

// The vegetable's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataVegetableInstall() {
  obj::objDefSetClassFuncGet(kDefIdVegetable, entityAvatarPinataVegetableClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdVegetable), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataVegetableInst_Serialise>);
}

// The vegetable's fields game/bif writes inline (native only; bif_pending.h declares them).
ml::mlVec* entityAvatarPinataVegetableGetOffset(avatarInst_s* avatar) {
  return &avatar_support::PinataAvatarOf(avatar)->velocity;
}

uint32_t* entityAvatarPinataVegetableGetStartA(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&VegetableOf(avatar)->wantedMode);
}

uint32_t* entityAvatarPinataVegetableGetStartB(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&VegetableOf(avatar)->nextWantedMode);
}

uint32_t* entityAvatarPinataVegetableGetStartC(avatarInst_s* avatar) {
  return &VegetableOf(avatar)->shouldNotifyAnimalsOnRest;
}

bif::bifLifespan_s* entityAvatarPinataVegetableGetLifespan(avatarInst_s* avatar) {  // +3780
  return VegetableOf(avatar)->lifespan;
}

char* entityAvatarPinataVegetableGetAnimName(avatarInst_s* avatar) {  // +3820
  return VegetableOf(avatar)->landAnim;
}

uint32_t* entityAvatarPinataVegetableGetWord3872(avatarInst_s* avatar) {
  return &VegetableOf(avatar)->createdFromPlant;
}

int32_t* entityAvatarPinataVegetableGetValueA(avatarInst_s* avatar) {  // +3812
  return reinterpret_cast<int32_t*>(&VegetableOf(avatar)->matureValueScale);
}

int32_t* entityAvatarPinataVegetableGetValueB(avatarInst_s* avatar) {  // +3816
  return reinterpret_cast<int32_t*>(&VegetableOf(avatar)->oldValueScale);
}

int32_t* entityAvatarPinataVegetableGetSize(avatarInst_s* avatar) {  // +4764
  return &VegetableOf(avatar)->size;
}

int32_t* entityAvatarPinataVegetableMode3792(avatarInst_s* vegetable) {
  return &VegetableOf(vegetable)->wantedMode;
}

const char* entityAvatarPinataVegetableAnimLabel(const avatarInst_s* vegetable) {
  return VegetableOf(const_cast<avatarInst_s*>(vegetable))->landAnim;
}

uint32_t* entityAvatarPinataVegetableNotifyOnRest(avatarInst_s* vegetable) {
  return &VegetableOf(vegetable)->shouldNotifyAnimalsOnRest;
}

}  // namespace detip::native::entity
