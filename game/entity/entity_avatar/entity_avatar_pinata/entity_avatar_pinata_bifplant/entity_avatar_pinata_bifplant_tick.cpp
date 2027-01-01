// entity_avatar_pinata_bifplant_tick, native: what a plant's tick does besides growing: its happiness from water (the
// water meter, the colour it shows, dying of drought or flood), the surface it stands on, and turning its joints to
// the brightest light by day; and the tick itself, mode by mode.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/weather/weather.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr int32_t kStageGrown = 2;
constexpr int32_t kKindWrongSurface = 11;

// _entityAvatarPinataBifPlantInstSetMode's modes used here.
constexpr uint32_t kModeGrowing = 4;
constexpr uint32_t kModeVegetable = 9;
constexpr uint32_t kModeWrongSurface = 11;

// The colour reasons the colour keeps when the plant is not grown; any other becomes 3.
constexpr uint32_t kColourYoung = 3;

constexpr uint32_t kSurfaceQuery = 25;
constexpr uint32_t kNeverDies = 0x80000000u;  // the cheat flag that keeps a plant watered

constexpr float kDayStart = 6.0f;       // 0x821319B0
constexpr float kDayEnd = 18.0f;        // 0x8212B3E0
constexpr float kLightReach = -200.0f;  // 0x821619E0

// The skeleton look at priority the joints take, and the effects they drive.
constexpr uint32_t kLookAtPriority = 3;
constexpr uint32_t kJointEffects = 15;

// The wait after a watering less the avatar's step, held at 0: fsel on its negation picks 0 once it is not above 0. A
// wait whose bits are 0 is left alone.
void TickWiltTimer(avatar::avatarInst_s* inst, entityAvatarPinataBifPlantInst_s* plant) {
  if (std::bit_cast<uint32_t>(plant->waitForWaterTimer) == 0) {
    return;
  }
  const float left = plant->waitForWaterTimer - inst->_timer.secs;
  plant->waitForWaterTimer = std::max(left, 0.0f);
}

// slw: a shift of 32 or more (bit 5 of the amount) gives 0.
uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) != 0 ? 0u : value << (amount & 0x1F);
}

}  // namespace

// entityAvatarPinataBifPlant_meTickHappinessFromWater(inst): a young plant shows its young colour; one that never dies
// stays happy; a grown one ticks its water meter (unless it is watered for good), is thirsty outside its comfortable
// levels, dies of drought or flood on the host, and past its growth spurt is happy while its water is. The wait after
// a watering runs down after.
void entityAvatarPinataBifPlant_meTickHappinessFromWater(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  bif::bifColourDisp_s* colour = &plant->colourDisp;
  bif::bifWatermeter_s* meter = &plant->watermeter;
  if (plant->maturity != kStageGrown) {
    const uint32_t mode = colour->targetReason;
    if (mode != 4 && mode != 5 && mode != kColourYoung) {
      colour->targetReason = kColourYoung;
    }
    bif::bifColourDispTickBasedOnWatermeter(colour, meter, static_cast<int32_t>(colour->targetReason));
    return;
  }
  if ((plant->cheatFlags & kNeverDies) != 0) {
    plant->isHappy = 1;
    TickWiltTimer(inst, plant);
    return;
  }
  if (plant->isPermanentlyHappy != 0) {
    plant->isHappy = 1;
    bif::bifColourDispTickBasedOnWatermeter(colour, meter, static_cast<int32_t>(colour->targetReason));
    TickWiltTimer(inst, plant);
    return;
  }
  bif::bifWatermeterTick(meter);
  const float level = meter->level;
  const bool thirsty = level < meter->spec.levels[2] || !(level < meter->spec.levels[3]);
  plant->wasWarningAboutWater = thirsty ? 1u : 0u;
  bif::bifColourDispTickBasedOnWatermeter(colour, meter, static_cast<int32_t>(colour->targetReason));
  const float after = meter->level;
  if (!(after > meter->spec.minLevel) || !(after < meter->spec.levels[6])) {
    if (!IsClient()) {
      entityAvatarPinataBifplantInstKill(inst);
    }
  }
  if (plant->isPastGrowthSpurt != 0) {
    const uint32_t watered = plant->isHappy;
    const float now = meter->level;
    const bool happy = now < meter->spec.levels[4] && now > meter->spec.levels[1];
    if (watered != 0) {
      plant->isHappy = happy ? 1u : 0u;
    } else if (happy) {
      plant->isHappy = 1;
    }
  }
  TickWiltTimer(inst, plant);
}
DETIP_NATIVE(sub_82310FC8, entityAvatarPinataBifPlant_meTickHappinessFromWater);

// entityAvatarPinataBifPlant_meCheckSurfaceTyp(inst, stats): the diggable surface under the plant. On a new surface a
// planted plant of a growing kind that may not grow there changes mode (11 for one not planted yet); a plant of the
// wrong surface kind back on a good surface takes its kind back with its lifespan's mode and excluded surface time.
// The surface is kept.
void entityAvatarPinataBifPlant_meCheckSurfaceTyp(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const uint32_t surface = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(inst->scene, &pos, kSurfaceQuery);
  const uint8_t type = static_cast<uint8_t>(surface);
  if (plant->prevSurface == type && plant->treatSurfaceAsExcluded == 0) {
    plant->prevSurface = type;
    return;
  }
  if ((ShiftLeftWord(1u, type) & plant->preferredSurfaces) != 0 && plant->treatSurfaceAsExcluded == 0) {
    if (plant->mode == kKindWrongSurface) {
      int32_t kind = plant->prevMode;
      if (kind == kKindWrongSurface) {
        kind = plant->wantedMode;
      }
      plant->mode = kind;
      bif::bifLifespan_s* lifespan = &plant->lifespan;
      lifespan->mode = lifespan->prevMode;
      lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
    }
    plant->prevSurface = type;
    return;
  }
  const int32_t kind = plant->mode;
  switch (kind) {
    case 1:
    case 2:
    case 3:
    case 6:
    case 8:
      plant->prevMode = kind;
      if (plant->treatSurfaceAsExcluded == 0) {
        _entityAvatarPinataBifPlantInstSetMode(inst, kModeWrongSurface);
      } else if ((stats->plantMask & kBifPlantStatsVegetable) != 0) {
        _entityAvatarPinataBifPlantInstSetMode(inst, kModeVegetable);
      } else {
        _entityAvatarPinataBifPlantInstSetMode(inst, kModeGrowing);
      }
      break;
    default:
      break;
  }
  plant->prevSurface = type;
}
DETIP_NATIVE(sub_823111A8, entityAvatarPinataBifPlant_meCheckSurfaceTyp);

// entityAvatarPinataBifPlant_meTickJointManipulation(inst): by day (6 to 18) the plant's joints look at the brightest
// light, 200 units from the plant towards it; the look at is made on the first tick.
void entityAvatarPinataBifPlant_meTickJointManipulation(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  app::appScene_s* scene = inst->scene;
  const pinata::pinataClockState_s* clock = garden::gardenMainGetClock(scene->game->garden);
  if (support::supportPinataTimeIsBetweenHours(clock, kDayStart, kDayEnd) == 0) {
    plant->jointMode = 0;
  } else if (plant->jointMode == 0) {
    plant->jointMode = 2;
  }
  if (plant->lookAt.get() == nullptr) {
    static const ml::mlVec kOrigin{};  // mlVecConstOrigin (0x820EB760)
    plant->lookAt = scene::sceneLookAtInsertOffset(&scene->lookat, nullptr, -1, &kOrigin);
  }
  const int32_t state = plant->jointMode;
  if (state < 2) {
    return;
  }
  if (state == 2) {
    weather::weatherObject_s* weather = &inst->scene->weather;
    ml::mlVec pos;
    ml::mlVec direction;
    avatar::avatarPosGet(inst, &pos);
    weather::weatherGetBrightestLightDirection(weather, &direction, weather->dailyTimeFrac);
    scene::sceneLookAt_s* lookAt = plant->lookAt;
    ml::mlVec offset;
    offset = pos + direction * kLightReach;
    lookAt->unit.offset.localOffset = offset;
    lookAt->unit.offset.jointId = -1;
    scene::sceneLookAtChangeOffset(lookAt, -1, &offset);
  }
  for (avatar::avatarSkeletonLookAt_s& joint : inst->_skeleton.head) {
    if (static_cast<int32_t>(joint.priority) > 3) {
      continue;
    }
    joint.priority = kLookAtPriority;
    joint.doHitTest = 1;
    joint.lookAt = plant->lookAt;
  }
  inst->_skeleton.wantedEffectsMask = kJointEffects;
}
DETIP_NATIVE(sub_82311300, entityAvatarPinataBifPlant_meTickJointManipulation);

namespace {

constexpr int16_t kNoHead = 30;
constexpr uint32_t kCylinderMask = 1031;
constexpr uint32_t kStatGrown = 13;
constexpr uint32_t kEventGrown = 3;
constexpr uint32_t kModeGrownVegetable = 8;
constexpr int32_t kModeOld = 4;
constexpr int32_t kFloatIconNone = -1;

constexpr float kFadeTime = 2.0f;    // 0x820E6F80
constexpr float kFadeScale = 0.5f;   // 0x820CC70C
constexpr float kFullScale = 1.0f;   // 0x8215C734
constexpr float kSmallestScale = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1

// The bif part collaboration's own tick (its class's tick slot).
void TickManager(entityAvatarPinataBifPlantInst_s* plant) {
  bif::bifPartInst_s* manager = plant->collaboration;
  reinterpret_cast<const bif::bifPartFunc_s*>(manager->inst.func.get())->tick(manager);
}

// A float timer less the plant's step, held at 0 (fsel on its negation). Returns what it is.
float CountDown(avatar::avatarInst_s* inst, float* timer) {
  const float left = *timer - inst->_timer.secs;
  const float kept = std::max(left, 0.0f);
  *timer = kept;
  return kept;
}

// A timer that has run out: not above 0 (a NaN has run out too).
bool RunOut(float timer) {
  return !(timer > 0.0f);
}

// The juice's float icon held at -1 or more.
void ClampJuiceIcon(avatar::avatarInst_s* inst) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  juice->floaticons.highestPriority = std::max(juice->floaticons.highestPriority, kFloatIconNone);
}

// A plant that is not a vegetable is happy or not with its water and animates; a vegetable is always happy.
void TickWaterOrVegetable(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
    entityAvatarPinataBifPlant_meTickHappinessFromWater(inst);
    _entityAvatarPinataBifPlantInstAnimTick(inst);
  } else {
    BifPlantOf(inst)->isHappy = 1;
  }
}

// Once its parts are in after its first tick: a plant whose bif part manager is not fully grown is happy, else it is
// past its growth spurt.
void NoteParts(entityAvatarPinataBifPlantInst_s* plant) {
  if (plant->isPastGrowthSpurt != 0 || plant->hasTickedMoreThanOnce == 0) {
    return;
  }
  if (plant->collaboration->isFullyGrown == 0) {
    plant->isHappy = 1;
  } else {
    plant->isPastGrowthSpurt = 1;
  }
}

// The cylinder set from the volume mask, once.
void SetCylinderOnce(avatar::avatarInst_s* inst, entityAvatarPinataBifPlantInst_s* plant) {
  if (plant->volume == 0) {
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, kCylinderMask);
    plant->volume = 1;
  }
}

// A weed grown ripe goes to mode 6 to spread, or 5 on a client.
void SetWeedRipe(avatar::avatarInst_s* inst) {
  _entityAvatarPinataBifPlantInstSetMode(inst, IsClient() ? 5u : 6u);
}

// On the host a plant whose time until dieing is up dies.
void DieWhenTimeIsUp(avatar::avatarInst_s* inst, entityAvatarPinataBifPlantInst_s* plant) {
  if (RunOut(plant->lifespan.timeUntilDieing) && !IsClient()) {
    entityAvatarPinataBifplantInstKill(inst);
  }
}

// The plant has grown: its growth is logged (unless the happy meter's events are frozen), the bag display is
// refreshed, the player's stat set (9245 a weed, 9246 a vegetable, else 9244), and the plant takes its grown mode.
void FinishGrowing(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  if (support::supportPinataGetHappyMeterEventsFrozen() == 0) {
    support::supportPinataAvatarLogPlayerEvent(inst, kEventGrown);
    if (!IsClient()) {
      const int32_t tag = inst->_pinata.tag;
      support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatGrown, tag, 1u);
      player::playerNetSyncSendIncDecPinataAutoScriptStat(kStatGrown, tag);
    }
  }
  support::supportPinataMsg_Send_CursorRefreshBagDisplay();
  const uint32_t flags = stats->plantMask;
  if ((flags & kBifPlantStatsWeed) != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9245u);
    SetWeedRipe(inst);
  } else if ((flags & kBifPlantStatsVegetable) != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9246u);
    _entityAvatarPinataBifPlantInstSetMode(inst, kModeGrownVegetable);
  } else {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9244u);
    _entityAvatarPinataBifPlantInstSetMode(inst, 3u);
  }
}

// Mode 14: the plant fades out over 2 seconds, its scale following the fade (at least the stats' smallest scale, and
// 0.1); once the fade has run out it leaves the scene.
void TickFadeOut(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  support::supportPinataAvatarFadeOut(inst, plant->timer, kFadeTime);
  const float fade = plant->timer * kFadeScale;
  float share = kFullScale;
  if (!(fade > kFullScale)) {
    share = std::max(0.0f, fade);
  }
  const float wanted = stats->bifcommon.avatarCommon.common.drawnScale * share;
  const float scale = std::max(kSmallestScale, wanted);
  if (inst->scale.x != scale || inst->scale.y != scale || inst->scale.z != scale) {
    const uint32_t flags = inst->objectInstance._netsync.actualDirtyFlags;
    inst->scale.x = scale;
    inst->scale.y = scale;
    inst->_mtx.isValid = 0;
    inst->scale.z = scale;
    inst->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
  if (std::bit_cast<uint32_t>(plant->timer) != 0 && CountDown(inst, &plant->timer) == 0.0f) {
    scene::sceneAvatarRemoveInstX(inst);
    return;
  }
  if (RunOut(plant->timer)) {
    scene::sceneAvatarRemoveInstX(inst);
  }
}

// Mode 6: a weed spreading: its colour shows, its head joint's position is kept (when it has a head), and at the end
// of its anim it goes on (mode 8 for a vegetable, 14 else), or to mode 4 when it is old.
void TickSpreading(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const int16_t statsJoint = stats->vegetable.cutOffJoint;
  bif::bifColourDispTick(&plant->colourDisp);
  if (stats->vegetable.noHead == 0 && statsJoint != kNoHead) {
    avatar::avatarAnimJointGetPositionFromRef(inst, static_cast<uint32_t>(static_cast<int32_t>(plant->jointRef)), &plant->curJtWp, 0u);
  }
  if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
    _entityAvatarPinataBifPlantInstSetMode(inst, (stats->plantMask & kBifPlantStatsVegetable) != 0 ? 8u : 14u);
  }
  if (RunOut(plant->lifespan.timeUntilOldAge)) {
    _entityAvatarPinataBifPlantInstSetMode(inst, kModeGrowing);
  }
}

// The modes' own work; returns false for the mode that ends the tick without the common work after it.
bool TickMode(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  switch (plant->mode) {
    case 1:  // planted, waiting to grow
      NoteParts(plant);
      TickManager(plant);
      _entityAvatarPinataBifTreeVibrationTick(inst, &plant->vibration, inst->_timer.secs);
      ClampJuiceIcon(inst);
      bif::bifLifespanTick(&plant->lifespan);
      TickWaterOrVegetable(inst, stats);
      support::supportPinataBifCheckDistFromCamera(inst);
      if (RunOut(plant->lifespan.timeUntilOldAge)) {
        _entityAvatarPinataBifPlantInstTrySetOldAge(inst);
      }
      if (plant->isPastGrowthSpurt != 0 && plant->isHappy != 0) {
        _entityAvatarPinataBifPlantInstSetMode(inst, 2u);
      }
      break;
    case 2:  // growing
      SetCylinderOnce(inst, plant);
      ClampJuiceIcon(inst);
      bif::bifLifespanTick(&plant->lifespan);
      TickWaterOrVegetable(inst, stats);
      support::supportPinataBifCheckDistFromCamera(inst);
      entityAvatarPinataBifPlant_meCheckSurfaceTyp(inst, stats);
      if (plant->collaboration.get() != nullptr) {
        TickManager(plant);
      }
      if (RunOut(plant->lifespan.timeUntilOldAge)) {
        _entityAvatarPinataBifPlantInstTrySetOldAge(inst);
      }
      if (plant->growingBifPartCount == 0) {
        FinishGrowing(inst, stats);
      }
      break;
    case 3:  // grown
      bif::bifLifespanTick(&plant->lifespan);
      entityAvatarPinataBifPlant_meCheckSurfaceTyp(inst, stats);
      bif::bifColourDispTick(&plant->colourDisp);
      TickManager(plant);
      if (RunOut(plant->lifespan.timeUntilOldAge)) {
        _entityAvatarPinataBifPlantInstTrySetOldAge(inst);
      }
      if (plant->growingBifPartCount == 0 && (stats->plantMask & kBifPlantStatsWeed) != 0) {
        SetWeedRipe(inst);
      }
      break;
    case 4:  // old
      plant->isHappy = 0;
      TickManager(plant);
      bif::bifColourDispTickBasedOnWatermeter(&plant->colourDisp, &plant->watermeter, static_cast<int32_t>(plant->colourDisp.targetReason));
      bif::bifLifespanTick(&plant->lifespan);
      DieWhenTimeIsUp(inst, plant);
      break;
    case 6:
      TickSpreading(inst, stats);
      break;
    case 7:  // spread: leaves the scene at the end of its anim
      if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
        scene::sceneAvatarRemoveInstX(inst);
      }
      break;
    case 8:  // a grown vegetable
      bif::bifLifespanTick(&plant->lifespan);
      entityAvatarPinataBifPlant_meCheckSurfaceTyp(inst, stats);
      TickManager(plant);
      if (RunOut(plant->lifespan.timeUntilOldAge)) {
        _entityAvatarPinataBifPlantInstSetMode(inst, kModeVegetable);
      }
      entityAvatarPinataBifPlantWeedTick(inst, nullptr);
      break;
    case 9:  // an old vegetable
      bif::bifColourDispTickBasedOnWatermeter(&plant->colourDisp, &plant->watermeter, static_cast<int32_t>(plant->colourDisp.targetReason));
      bif::bifLifespanTick(&plant->lifespan);
      TickManager(plant);
      DieWhenTimeIsUp(inst, plant);
      break;
    case 10:  // dead
      plant->isHappy = 0;
      SetCylinderOnce(inst, plant);
      NoteParts(plant);
      break;
    case 11:  // on the wrong surface: wilts
      bif::bifLifespanTick(&plant->lifespan);
      entityAvatarPinataBifPlant_meCheckSurfaceTyp(inst, stats);
      if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
        entityAvatarPinataBifPlant_meTickHappinessFromWater(inst);
        _entityAvatarPinataBifPlantInstAnimTick(inst);
      }
      plant->isHappy = 0;
      TickManager(plant);
      if (RunOut(plant->lifespan.excludedSurfaceTime)) {
        _entityAvatarPinataBifPlantInstSetMode(inst, (stats->plantMask & kBifPlantStatsVegetable) != 0 ? kModeVegetable : kModeGrowing);
      }
      break;
    case 12:
    case 16:
      TickManager(plant);
      break;
    case 13:  // rotting
      bif::bifLifespanTick(&plant->lifespan);
      if (RunOut(plant->lifespan.timeUntilDead)) {
        _entityAvatarPinataBifPlantInstSetMode(inst, 14u);
      }
      break;
    case 14:
      TickFadeOut(inst, stats);
      break;
    case 15:  // hit: rots at the end of its anim
      if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
        _entityAvatarPinataBifPlantInstSetMode(inst, 13u);
      }
      break;
    case 17:  // being eaten
      support::supportPinataAvatarEatTick(inst, &plant->eatData, plant->foodSource);
      break;
    case 20:  // leaving: out of its scene at once, without the common work
      if (inst->scene.get() != nullptr) {
        scene::sceneAvatarRemoveInstX(inst);
      }
      return false;
    default:
      break;
  }
  return true;
}

}  // namespace

// _entityAvatarPinataBifPlantInstTick(plant): the plant's mode's work (above), then for every mode but 20 the reaction
// and impact cooldowns run down, the joints follow the light (when its stats say so), the rain waters a plant that is
// not a vegetable, the pinata avatar ticks, and a plant that is not a decoy (and not in mode 4) has its cylinder set
// again.
void _entityAvatarPinataBifPlantInstTick(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const StatsPlant* stats = Stats(inst);
  if (!TickMode(inst, stats)) {
    return;
  }
  if (std::bit_cast<uint32_t>(plant->stuntedAlertTimer) != 0) {
    CountDown(inst, &plant->stuntedAlertTimer);
  }
  if (stats->lookAtSun != 0) {
    entityAvatarPinataBifPlant_meTickJointManipulation(inst);
  }
  if ((stats->plantMask & kBifPlantStatsVegetable) == 0) {
    support::supportPinataBifTickResponseToRain(inst, &plant->watermeter);
  }
  if (std::bit_cast<uint32_t>(plant->projectileHitDelayTimer) != 0) {
    CountDown(inst, &plant->projectileHitDelayTimer);
  }
  pinataavatar::pinataavatarInstTick(inst);
  plant->hasTickedMoreThanOnce = 1;
  if (support::supportPinataObjIsDecoy(inst) == 0 && plant->mode != kModeOld) {
    plant->volume = 0;
  }
}
DETIP_NATIVE(sub_823107B0, _entityAvatarPinataBifPlantInstTick);

}  // namespace detip::native::entity
