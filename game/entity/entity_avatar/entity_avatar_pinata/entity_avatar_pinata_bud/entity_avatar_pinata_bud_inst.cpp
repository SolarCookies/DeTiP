// entity_avatar_pinata_bud_inst, native: a bud instance: its save, construction, mode changes and end, its scale,
// pausing its growth, and the food source a fallen bud becomes (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_inst.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::bif {

// bifColourDisp_Serialise (sub_822B2200), not native yet (bif.h). (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp);

}  // namespace detip::native::bif

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr int32_t kDefIdBud = 25;

constexpr float kMinScale = std::bit_cast<float>(0x3DCCCCCDu);      // 0x8215C720: 0.1
constexpr float kLandSpeed = std::bit_cast<float>(0xC2960000u);     // 0x82161D38: -75 a second
constexpr float kRotTimeScale = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0: 0.8
constexpr float kRotTimeBase = std::bit_cast<float>(0x3E4CCCCDu);   // 0x820C92DC: 0.2

constexpr int32_t kFoodSourceKind = 6;
constexpr uint32_t kSurfaceMaskSolid = 4;
constexpr uint32_t kColourOrigin = 4;
constexpr uint32_t kColourTarget = 3;
constexpr int32_t kCalloutLanded = 70;
constexpr int32_t kCalloutRot = 127;
constexpr int32_t kMaturityGrowing = 2;
constexpr int32_t kMaturityGrown = 4;
constexpr int32_t kPartModeSprouted = 6;  // the bud part's mode a client sets when its bud sprouted
constexpr uint32_t kLandingSent = 1u;     // the juice's landing flags (+0x324): the host placed it
constexpr uint32_t kLandingStill = 2u;    // it stops sideways on landing
constexpr uint32_t kOffAbilities[] = {9, 94, 122, 3, 4, 10, 5};

// The juice's landing flags (+0x324; as the vegetable reads them).
uint32_t& LandingFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

// The bud a food source of the scene (kind 6).
scene::scenePinataFoodSource_s* InsertFoodSource(avatarInst_s* bud, app::appScene_s* scene) {
  return scene::scenePinataFoodSourceInsert(FoodSources(scene), bud, bud, nullptr, kFoodSourceKind, 1);
}

// The avatar's hit mask and surface mask set to 4, unless the hit mask is set.
void SetDeflect(avatarInst_s* bud) {
  if (bud->_hit.hitMask == 0) {
    bud->_hit.hitMask = kSurfaceMaskSolid;
    bud->_deflect.surfaceMask = kSurfaceMaskSolid;
  }
}

// The growth paused once more while the plant it grows on is not happy.
void PauseUnlessParentHappy(avatarInst_s* bud) {
  if (support::supportPinataMsg_Send_IsHappy(BudOf(bud)->attachedToAvatar) != 0) {
    return;
  }
  anim::animMixer_s* mixer = bud->_anim.mixer;
  if (mixer != nullptr) {
    MixerPauseStep(mixer, 1);
  }
}

// Leaving mode 3: the food source back on its partition cube (unless this box is a client) and moved to the bud, and
// the deflection set.
void LeaveFalling(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  scene::scenePinataFoodSource_s* source = part->foodSource;
  if (source != nullptr) {
    if (!IsClient()) {
      SourceBackInCube(source);
    }
    ml::mlVec pos;
    avatar::avatarPosGet(bud, &pos);
    scene::scenePinataFoodSource_s* now = part->foodSource;
    scene::scenePinataFoodSourceUpdate(now, &pos, now->manager->scene);
  }
  SetDeflect(bud);
}

// Mode 1: the bud upright and still, its timer from its stats; a dropped bud tells the nearest animal and its juice
// takes the garden's played seconds (0 without a garden). (Without stats the original reads the time from guest
// address 896; a native bud has its stats.)
void EnterResting(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(bud, &rot);
  if (!(rot.p == 0.0f) || !(rot.r == 0.0f)) {
    const ml::mlRot_s zero{};
    avatar::avatarRotSetPYR(bud, &zero);
  }
  avatar_support::PinataAvatarOf(bud)->velocity = ml::mlVec{};
  part->timer = BudStats(bud)->restTime;
  if (part->shouldNotifyAnimalsOnRest != 0) {
    support::supportPinataAvatarSendAvatarDroppedToNearestAnimal(bud);
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(bud);
    app::appScene_s* scene = bud->scene;
    if (juice != nullptr && scene != nullptr) {
      garden::gardenMain_s* garden = scene->game->garden;
      juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
    }
    part->shouldNotifyAnimalsOnRest = 0;
  }
  SetDeflect(bud);
}

// Mode 2: the "grow" anim at the bud's cycle scale, paused while the plant it grows on is unhappy; growing.
void EnterGrowing(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  PlayAnim(bud, "grow");
  const float time = avatar::avatarAnimGetStreamCycleTime(bud, 0) * part->animCycleDurationScale;
  anim::animMixer_s* mixer = bud->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0, time);
  }
  if (part->attachedToAvatar.get() != nullptr) {
    PauseUnlessParentHappy(bud);
  }
  part->maturity = kMaturityGrowing;
}

// Mode 4: once its fall has slowed below 75 a second of the step the bud lands (repositioned on the surface, its next
// wanted mode taken, the host sending the forced landing unless the juice did, the juice's landing bits cleared), else
// it falls again (mode 3, stopped sideways when the juice says so). Either way it runs its landed callout.
void EnterLanding(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(bud);
  ml::mlVec& velocity = avatar_support::PinataAvatarOf(bud)->velocity;
  const float speed = std::fabs(velocity.y);
  const float slow = std::fabs(bud->_timer.secs * kLandSpeed);
  if (speed < slow) {
    support::supportPinataAvatarPosRePosOnDiggSurfByVolume(bud, nullptr, nullptr);
    _entityAvatarPinataBudInstSetMode(bud, static_cast<uint32_t>(part->nextWantedMode));
    if (IsHosting() && (LandingFlags(juice) & kLandingSent) == 0) {
      support::supportPinataAvatarNetSyncSendForcePositionAndLand(bud, &bud->position, 1);
    }
    LandingFlags(juice) = LandingFlags(juice) & ~(kLandingSent | kLandingStill);
  } else {
    _entityAvatarPinataBudInstSetMode(bud, kBudModeFalling);
    if ((LandingFlags(juice) & kLandingStill) != 0) {
      velocity.x = 0.0f;
      velocity.z = 0.0f;
    }
  }
  avatar::avatarCalloutExec(&bud->_callout, kCalloutLanded, nullptr, nullptr, bud, bud);
  SetDeflect(bud);
}

}  // namespace

// _entityAvatarPinataBudInstConstruct(bud, params, loading): its juice repositions on the diggable surface by volume. A
// bud not loaded from a save starts in mode 0 (maturity 2) off any parent and food source, its initial scale its height
// scale, mature, its timer from its stats and the stats' model. Every bud then gets its colour display, its squash
// effect, its harvest wobble's asset and seven abilities turned off. Returns 1. (Without stats the original reads the
// timer and the model's name from guest address 0 plus their offsets; a native bud has its stats.)
uint32_t _entityAvatarPinataBudInstConstruct(avatarInst_s* bud, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  const entityAvatarPinataBudParams_s* own = BudParamsOf(params);
  const stats::statsAvatarBud_s* stats = BudStats(bud);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(bud);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  if (loading == 0) {
    part->mode = kBudModeNone;
    part->prevMode = kBudModeNone;
    part->wantedMode = kBudModeNone;
    part->maturity = kMaturityGrowing;
    part->attachedToAvatar = nullptr;
    part->locUnit = nullptr;
    part->owner = nullptr;
    part->foodSource = nullptr;
    part->initialScale = bud->scale.z;
    part->willFallIfAttackedTimer = 0.0f;
    bud->_pinata.isMature = 1;
    pinataavatar::pinataavatarInstSetMature(bud, 1);
    part->timer = stats->sproutDelayDuration;
    alignas(8) uint8_t aid[obj::kAidSize];
    asset::statsCommonGetStatsAidFromTag(stats->avatarCommon.common.assetFilters.defaultModel, aid);
    avatar::avatarModelSetDbModel(bud, aid);
    pinataavatar::pinataavatarSetYOffset(bud);
    part->tempMode = 0;
    part->pausedCount = 0;
  }
  part->colourDisp = bif::bifColourDispCreate(bud, stats->colourDisp, kColourOrigin, kColourTarget);
  support::supportPinataAvatarSquashInitSquashEffect(bud, &part->squashEffect, own->squashAsset);
  libcmt::strncpy_s(part->harvestData.wobbleAsset, kBudAssetTextSize, own->wobbleAsset, kBudAssetTextSize - 1);
  for (const uint32_t ability : kOffAbilities) {
    support::supportPinataMsg_Send_AbilityModify(bud, ability, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_8231CC78, _entityAvatarPinataBudInstConstruct);

// _entityAvatarPinataBudInstSetMode(bud, mode): the bud into a new mode, the mode it leaves kept (tempMode). Leaving 3
// puts its food source back; leaving 12 undoes the squash. The modes: 1 resting upright with its stats' timer, 2
// growing, 3 falling off its parent, 4 landing, 5 grown (a food source of its scene, on its own box), 6 and 7 the food
// source off (7 sprouting), 8 sprouted (the part told, the bud removed; a client marks the part), 9 off its parent with
// a random timer of 0.2 to 1, 10 rotting with its stats' timer, 11 removed, 12 squashed, 13 eaten.
void _entityAvatarPinataBudInstSetMode(avatarInst_s* avatar, uint32_t mode) {
  entityAvatarPinataBudInst_s* part = BudOf(avatar);
  const int32_t prev = part->mode;
  if (static_cast<int32_t>(mode) == prev) {
    return;
  }
  part->tempMode = prev;
  if (prev == kBudModeFalling) {
    LeaveFalling(avatar);
  } else if (prev == kBudModeSquashed) {
    const int32_t state = part->squashEffect.mode;
    if (state == support::kSquashModeIntoCore || state == support::kSquashModeLoopCore || state == support::kSquashModeOutOfCore) {
      support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, avatar);
    }
  }
  part->mode = static_cast<int32_t>(mode);
  switch (static_cast<int32_t>(mode)) {
    case kBudModeResting:
      EnterResting(avatar);
      break;
    case kBudModeGrowing:
      EnterGrowing(avatar);
      break;
    case kBudModeFalling: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr && SourceInCube(source)) {
        SourceOffCube(source);
      }
      avatar->_hit.hitMask = kSurfaceMaskSolid;
      avatar->_deflect.surfaceMask = kSurfaceMaskSolid;
      part->owner = nullptr;
      part->attachedToAvatar = nullptr;
      break;
    }
    case kBudModeLanding:
      EnterLanding(avatar);
      break;
    case kBudModeGrown:
      if (IsLocal(avatar)) {
        entityAvatarPinataBudCreateFoodSource(avatar, avatar->scene);
      }
      part->maturity = kMaturityGrown;
      break;
    case kBudModeOffFloor:
      if (part->foodSource.get() != nullptr) {
        SourceOffCube(part->foodSource);
      }
      break;
    case kBudModeSprouting:
      // Retail quirk: the food source is taken off without a test that the bud has one.
      if (!IsClient()) {
        SourceOffCube(part->foodSource);
      }
      PlayAnim(avatar, "sprout");
      PauseUnlessParentHappy(avatar);
      break;
    case kBudModeSprouted:
      if (IsClient()) {
        part->owner->mode = kPartModeSprouted;
        break;
      }
      support::supportPinataMsg_Send_BifPartBudFinishedSprouting(BudPart(part->owner), 0, 0);
      scene::sceneAvatarRemoveInstX(avatar);
      break;
    case kBudModeWobbling: {
      uint32_t* seed = ml::mlRndGetGlobalPtr();
      const uint32_t next = *seed * 1664525u + 1013904223u;
      *seed = next;
      part->owner = nullptr;
      part->attachedToAvatar = nullptr;
      const float unit = std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
      part->timer = unit * kRotTimeScale + kRotTimeBase;
      break;
    }
    case kBudModeRotting:
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutRot, nullptr, nullptr, avatar, avatar);
      part->timer = BudStats(avatar)->restTime;
      SetDeflect(avatar);
      break;
    case kBudModeRemoved:
      scene::sceneAvatarRemoveInstX(avatar);
      break;
    case kBudModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(avatar, &part->squashEffect) != 0) {
        part->mode = part->prevMode;
        support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, support::kSquashModeStart);
        avatar->_deflect.surfaceMask = kSurfaceMaskSolid;
      }
      break;
    case kBudModeEaten:
      part->eatData.variable = nullptr;
      part->eatData.timer = 0.0f;
      part->eatData.health = 1.0f;
      support::supportPinataAvatarEat_meSetMode(avatar, &part->eatData, part->foodSource, 1);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8231CFB0, _entityAvatarPinataBudInstSetMode);

// _entityAvatarPinataBudInstDestruct(bud): the bud's food source, colour display, eat state and its owner's patch up
// task let go.
void _entityAvatarPinataBudInstDestruct(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  if (part->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(part->foodSource);
    part->foodSource = nullptr;
  }
  if (part->colourDisp.get() != nullptr) {
    gl::glMemFree(part->colourDisp);
    part->colourDisp = nullptr;
  }
  support::supportPinataAvatarEatRelease(&part->eatData);
  Ptr<game::gameIdPatchupTask_s>* task = &part->squashEffect.patchupTask;
  if (task->get() != nullptr) {
    game::gameIdPatchupCancelTask(*task);
    *task = nullptr;
  }
}
DETIP_NATIVE(sub_8231CE40, _entityAvatarPinataBudInstDestruct);

// entityAvatarPinataBudInstSetBudScale(bud, factor): the bud's initial scale times the factor kept, and (0.1 at least)
// made the avatar's scale when it differs (its matrix marked stale and its scale dirty); the matrix is rebuilt.
void entityAvatarPinataBudInstSetBudScale(avatarInst_s* avatar, float scale) {
  entityAvatarPinataBudInst_s* part = BudOf(avatar);
  float value = scale * part->initialScale;
  part->initialScale = value;
  value = std::max(kMinScale, value);
  if (!(avatar->scale.x == value && avatar->scale.y == value && avatar->scale.z == value)) {
    const uint32_t flags = avatar->objectInstance._netsync.actualDirtyFlags;
    avatar->scale = {value, value, value};
    avatar->_mtx.isValid = 0;
    avatar->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_8231CEC0, entityAvatarPinataBudInstSetBudScale);

// entityAvatarPinataBudPauseGrowth(bud, paused): the bud's growth anim paused once more (counted) or once less (not
// counted).
void entityAvatarPinataBudPauseGrowth(avatarInst_s* avatar, uint32_t paused) {
  anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (paused != 0) {
    BudOf(avatar)->pausedCount = BudOf(avatar)->pausedCount + 1;
    if (mixer != nullptr) {
      MixerPauseStep(mixer, 1);
    }
    return;
  }
  if (mixer != nullptr) {
    MixerPauseStep(mixer, 0xFF);
  }
}
DETIP_NATIVE(sub_8231CF28, entityAvatarPinataBudPauseGrowth);

// entityAvatarPinataBudCreateFoodSource(bud, scene): the bud becomes one of the scene's food sources, unless it is.
void entityAvatarPinataBudCreateFoodSource(avatarInst_s* bud, app::appScene_s* scene) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  if (part->foodSource.get() != nullptr) {
    return;
  }
  part->foodSource = InsertFoodSource(bud, scene);
}
DETIP_NATIVE(sub_8231D680, entityAvatarPinataBudCreateFoodSource);

// entityAvatarPinataBudSetInitialActionRestOnFloorEx(bud, a, b, c, scene): the bud starts out falling to rest on the
// floor of the scene, grown, as a food source, telling the animals when it rests.
void entityAvatarPinataBudSetInitialActionRestOnFloorEx(avatarInst_s* inst, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, app::appScene_s* scene) {
  entityAvatarPinataBudInst_s* part = BudOf(inst);
  scene::scenePinataFoodSource_s* source = part->foodSource;
  part->nextWantedMode = kBudModeResting;
  part->wantedMode = kBudModeFalling;
  part->maturity = kMaturityGrown;
  if (source == nullptr) {
    part->foodSource = InsertFoodSource(inst, scene);
  }
  part->shouldNotifyAnimalsOnRest = 1;
}
DETIP_NATIVE(sub_8231D6D8, entityAvatarPinataBudSetInitialActionRestOnFloorEx);

// entityAvatarPinataBudInst_Serialise(stream, bud): mode, prevMode, wantedMode, nextWantedMode, maturity, locUnit,
// attachedToAvatar, owner, colourDisp (a read stream whose begin fails drops it, without failing), timer, peakPitch,
// peakRoll, peakHeight, foodSource, initialScale, squashEffect, fadeDuration, eatData, harvestData,
// willFallIfAttackedTimer, animCycleDurationScale, shouldNotifyAnimalsOnRest, pausedCount and tempMode.
int32_t entityAvatarPinataBudInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* bud) {
  using namespace serialise;
  constexpr uint32_t kNodeColourDisp = 0xFFFF80EAu;    // -32534 as the original passes it
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;  // -19456
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;       // -19463
  constexpr uint32_t kNodeHarvest = 0xFFFFB3FCu;       // -19460
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  scene::scenePinataFoodSourceWorkspace_s* sources = FoodSources(bud->scene);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataBudInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &part->nextWantedMode, "nextWantedMode");
  RWIntLeaveSuccess(stream, &part->maturity, "maturity");
  RWPointer(stream, &part->locUnit, "locUnit");
  RWPointer(stream, &part->attachedToAvatar, "attachedToAvatar");
  RWPointer(stream, &part->owner, "owner");
  if (serialiseStreamRW_BeginStructureX(stream, part->colourDisp.get(), "colourDisp", kNodeColourDisp, 1) != 0) {
    bif::bifColourDisp_Serialise(stream, part->colourDisp);
    serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == kStreamRead) {
    part->colourDisp = nullptr;
  }
  RWFloat(stream, &part->timer, "timer");
  RWFloat(stream, &part->peakPitch, "peakPitch");
  RWFloat(stream, &part->peakRoll, "peakRoll");
  RWFloat(stream, &part->peakHeight, "peakHeight");
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  RWFloat(stream, &part->initialScale, "initialScale");
  RWStructure(stream, &part->squashEffect, "squashEffect", kNodeSquashEffect, 1, support::supportPinataAvatarSquashScaleEffect_Serialise);
  RWFloat(stream, &part->fadeDuration, "fadeDuration");
  RWStructure(stream, &part->eatData, "eatData", kNodeEatData, 1, support::supportPinataAvatarEatData_Serialise);
  RWStructure(stream, &part->harvestData, "harvestData", kNodeHarvest, 1, support::supportPinataAvatarHarvest_Serialise);
  RWFloat(stream, &part->willFallIfAttackedTimer, "willFallIfAttackedTimer");
  RWFloat(stream, &part->animCycleDurationScale, "animCycleDurationScale");
  RWBool(stream, &part->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  RWInt(stream, &part->pausedCount, "pausedCount");
  RWIntLeaveSuccess(stream, &part->tempMode, "tempMode");
  return 1;
}
DETIP_NATIVE(sub_8231D758, entityAvatarPinataBudInst_Serialise);

// Whether the bud has a food source and whether that is in its partition cube (native only: the net sync files read it
// without the scene's structures).
void entityAvatarPinataBudGetFoodSourceState(const avatarInst_s* bud, uint32_t* has, uint32_t* enabled) {
  const scene::scenePinataFoodSource_s* source = BudOf(bud)->foodSource;
  *has = source != nullptr ? 1u : 0u;
  *enabled = source != nullptr && SourceInCube(source) ? 1u : 0u;
}

// The bud's food source taken off its partition cube (native only, inlined in the net sync creates).
void entityAvatarPinataBudDisableFoodSource(avatarInst_s* bud) {
  SourceOffCube(BudOf(bud)->foodSource);
}

// The bud's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataBudInstall() {
  obj::objDefSetClassFuncGet(kDefIdBud, entityAvatarPinataBudClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdBud), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataBudInst_Serialise>);
}

// The bud's fields game/bif writes inline (native only; bif_pending.h declares them).
int32_t* entityAvatarPinataBudGetMode(avatarInst_s* avatar) {
  return &BudOf(avatar)->wantedMode;
}

int32_t* entityAvatarPinataBudGetModeRequest(avatarInst_s* avatar) {
  return &BudOf(avatar)->nextWantedMode;
}

int32_t entityAvatarPinataBudGetCurrentMode(const avatarInst_s* avatar) {
  return BudOf(avatar)->maturity;
}

Ptr<avatar::avatarLocator_s>* entityAvatarPinataBudGetLocator(avatarInst_s* avatar) {
  return &BudOf(avatar)->locUnit;
}

Ptr<avatarInst_s>* entityAvatarPinataBudGetOwner(avatarInst_s* avatar) {
  return &BudOf(avatar)->attachedToAvatar;
}

Ptr<bif::bifPartGroupBudInst_s>* entityAvatarPinataBudGetBud(avatarInst_s* avatar) {
  return &BudOf(avatar)->owner;
}

float* entityAvatarPinataBudGetBudData(avatarInst_s* avatar) {
  return &BudOf(avatar)->animCycleDurationScale;
}

uint32_t* entityAvatarPinataBudGetPauseCount(avatarInst_s* avatar) {
  return &BudOf(avatar)->pausedCount;
}

}  // namespace detip::native::entity
