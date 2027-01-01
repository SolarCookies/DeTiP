// entity_avatar_pinata_biftree_tick, native: the tree's tick: by mode its growth, lifespan, water and happiness, the
// seed holes it grows over, growth spurts, its water icons, the surface it stands on and its solid volume. (Stage 1
// keeps the bouncer board's class after it in the same file; natively the board is in the bud's folder,
// entity_avatar_pinata_bud_bouncerboard.cpp.)

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_pending.h"
#include "game/obj/obj.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/support/support_avatar/support_avatar.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr float kDieStrength = -1.0f;  // 0x820F5ABC

constexpr uint32_t kCylinderMask = 1031;
constexpr uint32_t kVolumeSolid = 4;      // the solid volume, and the surfaces the seed hole check hits
constexpr uint32_t kKnockWrongSurface = 8;
constexpr uint32_t kMsgHasFruit = 412;
constexpr uint32_t kSurfaceQuery = 25;
constexpr uint32_t kPathObjectTicking = 8;  // the path object's flag cleared while it ticks
constexpr int32_t kTagNotExploded = 733;

// The explode parts the seed hole check makes of a prize it lands on.
constexpr int32_t kExplodeCallout = 21;
constexpr float kExplodeSpeed = 0.7f;    // 0x8204E438
constexpr float kExplodeSpread = 1.0f;   // 0x8215C734
constexpr float kExplodeGravity = 0.2f;  // 0x820C92DC
constexpr float kExplodeSpin = 0.3f;     // 0x8210AA10

// slw: a shift by 32 or more (of the low six bits) gives 0.
uint32_t SurfaceBit(uint32_t type) {
  const uint32_t shift = type & 63u;
  return shift < 32 ? 1u << shift : 0u;
}

// A timer counted down by the avatar's step, held at 0 (fsel: a NaN stays). Returns the new value.
float CountDown(avatar::avatarInst_s* inst, float* timer) {
  const float left = *timer - inst->_timer.secs;
  const float kept = std::max(left, 0.0f);
  *timer = kept;
  return kept;
}

// The same, only while the timer's bits are not 0 (the original tests them as a word).
void CountDownIfSet(avatar::avatarInst_s* inst, float* timer) {
  if (std::bit_cast<uint32_t>(*timer) != 0) {
    CountDown(inst, timer);
  }
}

// The bif part manager's own tick (its class's tick slot).
void TickManager(entityAvatarPinataBifTreeInst_s* tree) {
  bif::bifPartInst_s* manager = tree->collaboration;
  reinterpret_cast<const bif::bifPartFunc_s*>(manager->inst.func.get())->tick(manager);
}

avatar::avatarInst_s* ManagerAvatar(entityAvatarPinataBifTreeInst_s* tree) {
  return avatar_support::AsAvatar(&tree->collaboration->inst);
}

// A tree whose lifespan has run out grows old (not dying).
void CheckLifeLeft(avatar::avatarInst_s* inst) {
  if (!(BifTreeOf(inst)->lifespan.timeUntilOldAge > 0.0f)) {
    _entityAvatarPinataBifTreeInstTrySetOldAge(inst, 0u);
  }
}

// The juice's meter display closed, as before every mode change below. (The original also looks up the active app
// scene first and does nothing with it.)
void CloseDisplay(avatar::avatarInst_s* inst) {
  JuiceOf(inst)->display.showMeter = 0;
  ui::uiGameAvatarCloseDisplay(nullptr, inst, 0u);
}

// A tree with no bif parts growing that may give produce: with produce points it produces (mode 3); without, on the
// host it goes old and bare (mode 5), on a client it produces.
void CheckProducePoints(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (tree->growingBifPartCount != 0) {
    return;
  }
  uint32_t out = 0;
  uint32_t points = 0;
  CloseDisplay(inst);
  support::supportPinataMsg_Send_GetNumProdPoints(ManagerAvatar(tree), &out, &points);
  uint32_t mode = kBifTreeModeMature;
  if (!(static_cast<int32_t>(points) > 0) && !IsClient()) {
    mode = kBifTreeModeOldAged;
  }
  _entityAvatarPinataBifTreeInstSetMode(inst, mode);
}

// The growing modes' check of the tree's solid volume: seed holes and prizes under it destroyed, and a tree whose
// volume (with 5 to spare) reaches past half the garden's size goes out of bounds (mode 14). Returns whether it did.
bool CheckSolidVolume(avatar::avatarInst_s* inst) {
  // Retail quirk: the original leaves the centre as its frame had it when the tree has no solid volume; natively it
  // starts at the origin. The radius starts at 0 there too.
  ml::mlVec wp{};
  float radius = 0.0f;
  entityAvatarPinataBifTree_meGetSolidVolumeWpRadius(inst, &wp, &radius);
  const float r = radius;
  bool out = entityAvatarPinataBifTree_meDestroyIntersectionSeedHoles(inst, &wp, r) != 0;
  if (!out) {
    const float half = static_cast<float>(garden::gardenMainGetMaxHalfSize(JuiceOf(inst)->garden));
    const float x = std::fabs(wp.x);
    const float z = std::fabs(wp.z);
    out = (x + r) + 5.0f > half || (z + r) + 5.0f > half;
  }
  if (out) {
    _entityAvatarPinataBifTreeInstSetMode(inst, kBifTreeModeDelete);
  }
  return out;
}

// Once: the tree's animated cylinder set from its volume.
void SetCylinderOnce(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (tree->volume == 0) {
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, kCylinderMask);
    tree->volume = 1;
  }
}

// Mode 1, growing: out of bounds, or the growth spurt, lifespan, part manager, vibration, icons, happiness, surface
// and camera distance ticked; then a tree with no bif parts growing checks its produce points, and a happy tree past
// its growth spurt goes on to mode 2. Returns whether the tree counts as ticked.
bool TickGrowing(avatar::avatarInst_s* inst, float step) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (CheckSolidVolume(inst)) {
    return false;
  }
  entityAvatarPinataBifTree_meTickGrowthSpurt(inst);
  bif::bifLifespanTick(&tree->lifespan);
  CheckLifeLeft(inst);
  TickManager(tree);
  _entityAvatarPinataBifTreeVibrationTick(inst, &tree->vibration, step);
  entityAvatarPinataBifTree_meTickFloatIcons(inst);
  entityAvatarPinataBifTree_meTickHappinessFromWater(inst);
  entityAvatarPinataBifTree_meCheckSurfaceTyp(inst);
  support::supportPinataBifCheckDistFromCamera(inst);
  CheckProducePoints(inst);
  if (tree->isPastGrowthSpurt != 0 && tree->isHappy != 0) {
    _entityAvatarPinataBifTreeInstSetMode(inst, kBifTreeModeGrown);
  }
  return true;
}

// Mode 2, grown: out of bounds, or the cylinder, lifespan, happiness, surface and camera distance ticked; the path
// object refreshed when its timer runs out (to the stats' path object time); then the part manager, icons and
// vibration, and the produce points check.
bool TickGrown(avatar::avatarInst_s* inst, float step) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (CheckSolidVolume(inst)) {
    return false;
  }
  SetCylinderOnce(inst);
  bif::bifLifespanTick(&tree->lifespan);
  CheckLifeLeft(inst);
  entityAvatarPinataBifTree_meTickHappinessFromWater(inst);
  entityAvatarPinataBifTree_meCheckSurfaceTyp(inst);
  support::supportPinataBifCheckDistFromCamera(inst);
  if (std::bit_cast<uint32_t>(tree->pathObjectTimer) != 0 && CountDown(inst, &tree->pathObjectTimer) == 0.0f) {
    scene::scenePathObject_s* path = inst->_pathObject.pathObject;
    tree->pathObjectTimer = BifTreeStats(inst)->pathObjectUpdateDelay;
    path->flags &= ~kPathObjectTicking;
    avatar::avatarPathObjectTick(inst);
    path->flags |= kPathObjectTicking;
  }
  TickManager(tree);
  entityAvatarPinataBifTree_meTickFloatIcons(inst);
  _entityAvatarPinataBifTreeVibrationTick(inst, &tree->vibration, step);
  CheckProducePoints(inst);
  return true;
}

// Mode 8, on the wrong surface: lifespan, surface and happiness ticked, the tree unhappy, its part manager ticked; once
// its excluded surface time is not above 0, on a surface it grows on (by the scene's A star map) it takes its previous
// mode back (and its lifespan its previous mode and excluded surface time), else its produce is knocked off and (on the
// host) it goes old and bare.
void TickWrongSurface(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  bif::bifLifespan_s* lifespan = &tree->lifespan;
  bif::bifLifespanTick(lifespan);
  entityAvatarPinataBifTree_meCheckSurfaceTyp(inst);
  entityAvatarPinataBifTree_meTickHappinessFromWater(inst);
  tree->isHappy = 0;
  TickManager(tree);
  if (lifespan->excludedSurfaceTime > 0.0f) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const uint32_t type = scene::sceneAStarGetSurfaceTypeAtPosition(&inst->scene->aStar, &pos) & 0xFFu;
  if ((tree->preferredSurfaces & SurfaceBit(type)) != 0) {
    tree->mode = tree->prevMode;
    lifespan->mode = lifespan->prevMode;
    lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
    return;
  }
  support::supportPinataMsg_Send_KnockProduceOff(ManagerAvatar(tree), kKnockWrongSurface, 1u);
  CloseDisplay(inst);
  if (!IsClient()) {
    _entityAvatarPinataBifTreeInstSetMode(inst, kBifTreeModeOldAged);
  }
}

// Mode 5, old and bare: the fade channel of the model (when there is one) set from the fade timer mapped from 0 to 5
// onto 1 to 0, the timer counted down; then the part manager and the colour display ticked.
void TickFading(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const int32_t channel = tree->fadeChannel;
  if (channel != -1) {
    const float fade = ml::mlMap(tree->fadeTimer, 0.0f, 5.0f, 1.0f, 0.0f);
    model::modelInstGetBlendShapeWeights(inst->_model.draw)[channel] = fade;
    CountDownIfSet(inst, &tree->fadeTimer);
  }
  TickManager(tree);
  bif::bifColourDispTick(&tree->colourDisp);
}

}  // namespace

// _entityAvatarPinataBifTreeInstTick(inst): the tree's tick by its mode, then for every mode the rain's water, two
// timers, the pinata avatar's tick and the volume flag cleared; a tree that ticked in a mode and is not in the A star
// map yet (and not being deleted) is added to it. Mode 12 ends when its explosion does: the tree is removed.
void _entityAvatarPinataBifTreeInstTick(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const float step = inst->_timer.secs;
  bool ticked = false;
  switch (tree->mode) {
    case kBifTreeModeYoung:
      ticked = TickGrowing(inst, step);
      break;
    case kBifTreeModeGrown:
      ticked = TickGrown(inst, step);
      break;
    case kBifTreeModeMature:
      entityAvatarPinataBifTree_meTickFloatIcons(inst);
      bif::bifLifespanTick(&tree->lifespan);
      entityAvatarPinataBifTree_meCheckSurfaceTyp(inst);
      TickManager(tree);
      CheckLifeLeft(inst);
      ticked = true;
      break;
    case kBifTreeModeWaitForOldAge:
      ticked = true;
      break;
    case kBifTreeModeOldAged:
      TickFading(inst);
      ticked = true;
      break;
    case kBifTreeModeDying:
      TickManager(tree);
      bif::bifColourDispTick(&tree->colourDisp);
      ticked = true;
      break;
    case kBifTreeModeDecoy:
      tree->isHappy = 0;
      SetCylinderOnce(inst);
      entityAvatarPinataBifTree_meTickGrowthSpurt(inst);
      TickManager(tree);
      break;
    case kBifTreeModeTolerateExcludedSurface:
      TickWrongSurface(inst);
      ticked = true;
      break;
    case kBifTreeModeNetSync:
      TickManager(tree);
      break;
    case kBifTreeModeExplode:
      if (support::supportAvatarExplodeTick(&tree->explodeData, 1u) != 0) {
        scene::sceneAvatarRemoveInstX(inst);
        return;
      }
      break;
    case kBifTreeModeRestartAnims:
      bif::bifLifespanTick(&tree->lifespan);
      bif::bifColourDispTick(&tree->colourDisp);
      entityAvatarPinataBifTree_meTickHappinessFromWater(inst);
      ticked = true;
      break;
    case kBifTreeModeDelete:
      if (inst->scene.get() != nullptr) {
        scene::sceneAvatarRemoveInstX(inst);
      }
      break;
    default:
      break;
  }
  support::supportPinataBifTickResponseToRain(inst, &tree->watermeter);
  CountDownIfSet(inst, &tree->projectileHitDelayTimer);
  CountDownIfSet(inst, &tree->stuntedAlertTimer);
  pinataavatar::pinataavatarInstTick(inst);
  tree->volume = 0;
  if (!ticked) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  if ((juice == nullptr || juice->isAffectingAStar == 0) && inst->deleteListNode.prevPtr.get() == nullptr) {
    pinataobj::pinataobjAffectAStar(inst, 1u);
  }
}
DETIP_NATIVE(sub_8231A7A0, _entityAvatarPinataBifTreeInstTick);

// entityAvatarPinataBifTree_meTickHappinessFromWater(inst): a tree whose maturity is not 2 shows its water colour (its
// colour target 3 unless it is in 3 to 5). Else a tree with the always happy cheat is happy; a permanently happy one
// shows its water colour and is happy; otherwise its water meter ticks, it warns about water outside its ideal range,
// its colour follows the meter, and on the host a meter out of its living range kills the tree (old with fruit or bare
// when waiting for old age, else dying with the danger message); a tree past its growth spurt is happy inside its
// happy range and unhappy outside it. Then the wait for water counts down.
void entityAvatarPinataBifTree_meTickHappinessFromWater(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  bif::bifColourDisp_s* disp = &tree->colourDisp;
  bif::bifWatermeter_s* meter = &tree->watermeter;
  if (tree->maturity != 2) {
    const int32_t state = static_cast<int32_t>(disp->targetReason);
    if (state != 4 && state != 5 && state != 3) {
      disp->targetReason = 3;
    }
    bif::bifColourDispTickBasedOnWatermeter(disp, meter, static_cast<int32_t>(disp->targetReason));
    return;
  }
  if ((tree->cheatFlags & kBifTreeCheatAlwaysHappy) != 0) {
    tree->isHappy = 1;
    CountDownIfSet(inst, &tree->waitForWaterTimer);
    return;
  }
  if (tree->isPermanentlyHappy != 0) {
    bif::bifColourDispTickBasedOnWatermeter(disp, meter, static_cast<int32_t>(disp->targetReason));
    tree->isHappy = 1;
    CountDownIfSet(inst, &tree->waitForWaterTimer);
    return;
  }
  bif::bifWatermeterTick(meter);
  const float level = meter->level;
  tree->wasWarningAboutWater = (level < meter->spec.levels[2] || !(level < meter->spec.levels[3])) ? 1u : 0u;
  bif::bifColourDispTickBasedOnWatermeter(disp, meter, static_cast<int32_t>(disp->targetReason));
  const float now = meter->level;
  const bool living = now > meter->spec.minLevel && now < meter->spec.levels[6];
  if (!living && !IsClient()) {
    CloseDisplay(inst);
    if (!IsClient()) {
      uint32_t mode;
      if (tree->mode != kBifTreeModeWaitForOldAge) {
        support::supportPinataMsg_Send_WaterMeterInDangerLevels(ManagerAvatar(tree), 3u);
        mode = kBifTreeModeDying;
      } else {
        bif::bifMsg_s msg{};
        obj::objMsgInit(&msg.header, kMsgHasFruit);
        msg.value.i = -1;
        msg.pass = 1;
        msg.growthStage.i = -1;
        msg.arg[0].u = 0;
        msg.arg[1].u = 0;
        SendMsg(&tree->collaboration->inst, &msg.header);
        mode = msg.arg[1].i != 0 ? kBifTreeModeWaitForOldAge : kBifTreeModeOldAged;
      }
      _entityAvatarPinataBifTreeInstSetMode(inst, mode);
    }
  }
  if (tree->isPastGrowthSpurt != 0) {
    const float after = meter->level;
    const bool comfortable = after < meter->spec.levels[4] && after > meter->spec.levels[1];
    if (comfortable) {
      tree->isHappy = 1;
    } else if (tree->isHappy != 0) {
      tree->isHappy = 0;
    }
  }
  CountDownIfSet(inst, &tree->waitForWaterTimer);
}
DETIP_NATIVE(sub_8231AFE8, entityAvatarPinataBifTree_meTickHappinessFromWater);

// entityAvatarPinataBifTree_meDestroyIntersectionSeedHoles(inst, wp, radius): every five seconds (the fade timer
// counts the wait down) the objects in the tree's solid volume (a sphere at wp) are dealt with by their tag's class:
// some die, others explode into parts (on a client the explosion is sent instead) and leave the scene; one of classes
// 9, 18, 19 or 41 stops the check and returns 1. Returns 0 otherwise.
uint32_t entityAvatarPinataBifTree_meDestroyIntersectionSeedHoles(avatar::avatarInst_s* inst, const ml::mlVec* wp, float radius) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (tree->fadeTimer > 0.0f) {
    if (std::bit_cast<uint32_t>(tree->fadeTimer) == 0) {
      return 0;
    }
    // bne: a NaN left is not 0, and waits on.
    if (CountDown(inst, &tree->fadeTimer) != 0.0f) {
      return 0;
    }
  }
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(&inst->scene->objhit);
  const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, wp, radius, kVolumeSolid);
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarInst_s* avatar = hits->contacts[i].avatar;
    const int32_t tag = avatar->_pinata.tag;
    if (support::supportPinataObjIsDecoy(avatar) != 0) {
      continue;
    }
    switch (support::supportPinataTagClassify(tag)) {
      case 5:
      case 29:
        support::supportPinataMsg_Send_Die(avatar, 0u, kDieStrength);
        break;
      case 7:
      case 13:
      case 15:
      case 16:
      case 17:
      case 21:
      case 24:
      case 25:
      case 27:
      case 28:
      case 35:
      case 36:
      case 42: {
        if (tag == kTagNotExploded) {
          break;
        }
        if (IsClient()) {
          support::supportPinataImpactNetSyncSendExplode(avatar, nullptr);
          break;
        }
        const db::dbModel_s* model = avatar->_model.model;
        const scenegraph::dbScenegraph_s* parts = model != nullptr ? static_cast<const scenegraph::dbScenegraph_s*>(model->runtime->scenegraph) : nullptr;
        if (parts != nullptr && parts->numExtendedJoints != 0) {
          // The original fills the params on its stack; natively they are allocated, as the factory may keep them.
          auto* params = static_cast<entityAvatarFxExplodePartsParams_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarFxExplodePartsParams_s))));
          entityAvatarFxExplodePartsParamsInit(params, avatar);
          params->speed = kExplodeSpeed;
          params->spread = kExplodeSpread;
          params->count = 0;
          params->gravity = kExplodeGravity;
          params->calloutId = kExplodeCallout;
          params->spin = kExplodeSpin;
          params->avatar.modelScale = avatar->_model.scale.z;
          obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
          gl::glMemFree(params);
        }
        scene::sceneAvatarRemoveInstX(avatar);
        break;
      }
      case 9:
      case 18:
      case 19:
      case 41:
        scene::sceneObjHitUnlock(hits);
        return 1;
      default:
        break;
    }
  }
  scene::sceneObjHitUnlock(hits);
  tree->fadeTimer = 5.0f;
  return 0;
}
DETIP_NATIVE(sub_8231B430, entityAvatarPinataBifTree_meDestroyIntersectionSeedHoles);

// entityAvatarPinataBifTree_meTickGrowthSpurt(inst): after its required ticks, a tree not past its growth spurt sets its
// cylinder once and checks its height: below the growth spurt height it is happy, else it is past the spurt.
void entityAvatarPinataBifTree_meTickGrowthSpurt(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const int32_t wait = tree->requiredTicks;
  if (wait > 0) {
    tree->requiredTicks = wait - 1;
    return;
  }
  if (tree->isPastGrowthSpurt != 0) {
    return;
  }
  SetCylinderOnce(inst);
  const avatar::avatarExtentCylinder_s& cylinder = inst->_extent.animatedCylinder;
  const float extent = cylinder.above - cylinder.below;
  const float height = extent * inst->scale.y;
  if (height < tree->growthSpurtHeightMax) {
    tree->isHappy = 1;
  } else {
    tree->isPastGrowthSpurt = 1;
  }
}
DETIP_NATIVE(sub_8231AF48, entityAvatarPinataBifTree_meTickGrowthSpurt);

// entityAvatarPinataBifTree_meTickFloatIcons(inst): the water icon the tree wants over it (0 while it is happy, 2 at or
// over its happy range's top, -1 for none inside the range, else 3); the juice shows it when it is worse than the one
// it has.
void entityAvatarPinataBifTree_meTickFloatIcons(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  int32_t icon;
  if (tree->isHappy != 0) {
    icon = 0;
  } else {
    const bif::bifWatermeter_s* meter = &tree->watermeter;
    if (!(meter->level < meter->spec.levels[4])) {
      icon = 2;
    } else {
      icon = meter->level > meter->spec.levels[1] ? -1 : 3;
    }
  }
  pinatajuice::pinatajuiceFloatIcons_s& icons = JuiceOf(inst)->floaticons;
  icons.highestPriority = std::max(icons.highestPriority, icon);
}
DETIP_NATIVE(sub_8231B288, entityAvatarPinataBifTree_meTickFloatIcons);

// entityAvatarPinataBifTree_meCheckSurfaceTyp(inst): the surface under the tree changed: on one it does not grow on a
// young tree (modes 1 to 3) goes to the wrong surface mode, keeping its mode as the previous one; back on a good one a
// tree in that mode takes its previous mode (or the wanted one) back, with its lifespan's previous mode and excluded
// surface time. The surface is kept.
void entityAvatarPinataBifTree_meCheckSurfaceTyp(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const uint32_t type = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(inst->scene, &pos, kSurfaceQuery);
  const uint32_t surface = type & 0xFFu;
  if (tree->prevSurface != surface) {
    const int32_t kind = tree->mode;
    if ((SurfaceBit(surface) & tree->preferredSurfaces) == 0) {
      if (kind > 0 && kind <= 3) {
        tree->prevMode = kind;
        _entityAvatarPinataBifTreeInstSetMode(inst, kBifTreeModeTolerateExcludedSurface);
      }
    } else if (kind == kBifTreeModeTolerateExcludedSurface) {
      int32_t wanted = tree->prevMode;
      if (wanted == kBifTreeModeTolerateExcludedSurface) {
        wanted = tree->wantedMode;
      }
      tree->mode = wanted;
      bif::bifLifespan_s* lifespan = &tree->lifespan;
      lifespan->mode = lifespan->prevMode;
      lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
    }
  }
  tree->prevSurface = static_cast<uint8_t>(type);
}
DETIP_NATIVE(sub_8231B2F0, entityAvatarPinataBifTree_meCheckSurfaceTyp);

// entityAvatarPinataBifTree_meGetSolidVolumeWpRadius(inst, wp, radius): the tree's solid volume in world space: its
// centre in wp, its radius in *radius; nothing without one.
void entityAvatarPinataBifTree_meGetSolidVolumeWpRadius(avatar::avatarInst_s* inst, ml::mlVec* wp, float* radius) {
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(inst, kVolumeSolid, 0u, 0xFFFFFFFFu, 1u);
  if (volume == nullptr) {
    return;
  }
  model::modelInst_s* model = inst->_model.draw;
  anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  // The avatar's volume unit is its model's volume record.
  *radius = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &inst->_mtx.basis, pose, wp);
}
DETIP_NATIVE(sub_8231B3C0, entityAvatarPinataBifTree_meGetSolidVolumeWpRadius);

}  // namespace detip::native::entity
