// entity_avatar_pinata_prop_mode, native: a garden prop's modes (rising, vibrating, disappearing, digging, landing,
// turning on and off, its ward, the used wishing well), its tick through them and its insertion into a scene.

#include <bit>
#include <cstdint>
#include <limits>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace prop;

namespace {

constexpr float kSurfaceGap = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kDigUnderRadius = 24.0f;                           // 0x821611D8
constexpr float kClientWellDelay = 2000.0f;                        // 0x82161C98
constexpr int32_t kCalloutLanded = 17;
constexpr uint32_t kSurfaceMaskLanded = 4;
constexpr uint32_t kAbilityThrowMoney = 21;
constexpr uint32_t kSwitchWard = 21;
constexpr uint32_t kSfxChannelProp = 4;   // the prop's own sound (+1288)
constexpr uint32_t kSfxChannelCoins = 1;  // the wishing well's coin sound (+1012)
constexpr uint32_t kSfxChannelThrow = 2;  // its throw sound (+1104)
constexpr int32_t kNetCorrectTurnOn = 2;
constexpr int32_t kNetCorrectTurnOff = 3;
constexpr int32_t kTagTotemFirst = 799;   // the totem pieces a client puts on the garden's pole
constexpr int32_t kTagTotemLast = 802;
constexpr int32_t kTagTotemSecondFirst = 860;
constexpr int32_t kTagTotemSecondLast = 867;
constexpr const char* kAnimOn = "on";            // 0x82116628
constexpr const char* kAnimTurnOn = "turnon";    // 0x8212E1DC
constexpr const char* kAnimTurnOff = "turnoff";  // 0x8212E1E4

using WellItem = support::supportPinataWishingWellItem_s;

scene::sceneSfxUnit_s* SfxUnit(avatarInst_s* prop, uint32_t channel) {
  return &prop->_sfx.channelData[channel].sfxUnit;
}

bool IsTotemPiece(int32_t tag) {
  return (tag >= kTagTotemSecondFirst && tag <= kTagTotemSecondLast) || (tag >= kTagTotemFirst && tag <= kTagTotemLast);
}

// The bonus items of the wishing well, as a range.
WellItem* ItemsBegin(entityAvatarPinataPropWishingWell_s& well) {
  return reinterpret_cast<WellItem*>(well.bonusItems.base.get());
}

WellItem* ItemsEnd(entityAvatarPinataPropWishingWell_s& well) {
  return reinterpret_cast<WellItem*>(well.bonusItems.top.get());
}

// The prop's particle fx left to die out and forgotten.
void EndPropFx(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  if (part->fx.prop == kNoFx) {
    return;
  }
  EndEmitter(prop, &part->fx.prop);
}

// Leaving the wishing well's used mode (14): its sound stopped, its throw ability back, the mode sent when hosting (the
// new one), the well's money and its bonus items' bundles let go.
void LeaveWishingWellUsed(avatarInst_s* prop, uint32_t mode) {
  entityAvatarPinataPropWishingWell_s& well = PropOf(prop)->wishingWell;
  scene::sceneSfxUnit_s* unit = SfxUnit(prop, kSfxChannelProp);
  if (scene::sceneSfxUnitIsActiveOrPending(&prop->scene->sfx, unit) != 0) {
    scene::sceneSfxUnitRelease(&prop->scene->sfx, unit);
  }
  support::supportPinataMsg_Send_AbilityModify(prop, kAbilityThrowMoney, 1u);
  if (IsHosting()) {
    entityAvatarPinataPropNetSyncSendMode(prop, mode);
  }
  well.randomSpeechTimer = std::numeric_limits<float>::quiet_NaN();  // 0x7FC00000
  well.coinInput = 0;
  for (WellItem* item = ItemsBegin(well); item < ItemsEnd(well); ++item) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&item->unit);
  }
  well.bonusItems.listSize = 0;
  well.bonusItems.top = well.bonusItems.base;
  well.coinOutput = 0;
}

// Mode 4, disappearing: a prop whose juice affects the garden's diggable surface lets go of it (its juice no longer
// affecting it, unless the surface still monitors the prop); its fade time is its shake spline's length, and its fx and
// sound start again.
void Disappear(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
  if (juice != nullptr && juice->garden != nullptr) {
    diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(juice->garden);
    if (surface != nullptr) {
      bool listed = false;
      if (juice->isAffectingDiggableSurface != 0) {
        auto* end = reinterpret_cast<const Ptr<avatarInst_s>*>(surface->monitorList.top.get());
        for (auto* entry = reinterpret_cast<const Ptr<avatarInst_s>*>(surface->monitorList.base.get()); entry < end; ++entry) {
          if (entry->get() == prop) {
            listed = true;
            break;
          }
        }
      }
      if (listed) {
        pinatajuice::pinatajuiceAffectDiggableSurface(juice, prop, 0u);
      } else {
        juice->isAffectingDiggableSurface = 0;
        juice->isAffectingAStar = 0;
        juice->dontAffectAStarUponInsert = 1;
        prop->isMonitored = 0;
      }
    }
  }
  part->timer = part->perimeterStone.vibration.get()[kSplineLengthIndex];
  entityAvatarPinataProp_meStartParticleFx(prop);
  entityAvatarPinataProp_meStartSfx(prop);
  prop->_deflect.surfaceMask = 0;
}

// Mode 6: the garden's ground under the prop dug out (24 wide).
void DigUnder(avatarInst_s* prop) {
  garden::gardenMain_s* holder = JuiceOf(prop)->garden;
  if (holder == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(holder);
  if (surface == nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &pos, kDigUnderRadius, 0.0f, 0.0f, 3u, 1u, 1u, 0u, 1u, 1u);
}

// Mode 10, turning on: the button shows off, "turnon" plays (or "on"), the scene lights come on and the locator
// emitters run. The host sends the mode, adds it to the net correction, switches the other weather controllers off
// (for one), counts a gramophone and turns its global effects on. Its lights texture is replaced; a disco lamp starts
// its light sweep, a tag 848 prop holds the ambient tune.
void TurnOn(avatarInst_s* prop, const StatsProp* stats) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  entityAvatarPinataProp_meSetTurnOnOffButton(prop, 0u);
  if (avatar::avatarAnimTableSetAnimSafe(prop, kAnimTurnOn, nullptr) == nullptr) {
    avatar::avatarAnimTableSetAnimSafe(prop, kAnimOn, nullptr);
  }
  if (prop->scene != nullptr) {
    avatar::avatarModelSetAreAssociatedSceneLightsEnabled(prop, 1u);
  }
  part->particlesOn = 1;
  entityAvatarPinataProp_meStartLocatorEmitter(prop);
  if (!IsClient()) {
    entityAvatarPinataPropNetSyncSendMode(prop, kPropModeTurningOn);
    scenecontrol::entitySceneControlPinataNetCorrectAddObject(prop, kNetCorrectTurnOn, 0u);
    if (stats->isWeatherController != 0) {
      meSwitchOffAllOtherWeatherControllers(prop->scene, prop);
    }
    if (prop->_pinata.tag == kPropTagGramophone) {
      CountGramophones(prop, 1);
    }
    entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, 1);
  }
  asset::entityAvatarPinataProp_meReplaceLightsTexture(reinterpret_cast<entityAvatarPinataProp_s*>(prop));
  const int32_t tag = avatar_support::PinataAvatarOf(prop)->juice.tag;
  if (tag == kPropTagDiscoLamp) {
    entityAvatarPinataPropStartLightSweep(prop, -1, kEndLife);
  } else if (tag == kPropTagAmbientTune) {
    scenecontrol::ambientTuneSetHeld(1u);
  }
}

// Mode 11, turning off: the button shows on, "turnoff" plays (or "on"), in a scene the lights go off and the locator
// emitters stop. The host sends the mode, adds it to the net correction, turns its global effects off and counts a
// gramophone down. Its lights texture is let go; a disco lamp unlights its slabs, a tag 848 prop lets the ambient tune
// go.
void TurnOff(avatarInst_s* prop, const StatsProp* stats) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  entityAvatarPinataProp_meSetTurnOnOffButton(prop, 1u);
  if (avatar::avatarAnimTableSetAnimSafe(prop, kAnimTurnOff, nullptr) == nullptr) {
    avatar::avatarAnimTableSetAnimSafe(prop, kAnimOn, nullptr);
  }
  if (prop->scene != nullptr) {
    avatar::avatarModelSetAreAssociatedSceneLightsEnabled(prop, 0u);
    part->particlesOn = 0;
    entityAvatarPinataProp_meStopLocatorEmitter(prop);
  }
  if (!IsClient()) {
    entityAvatarPinataPropNetSyncSendMode(prop, kPropModeTurningOff);
    scenecontrol::entitySceneControlPinataNetCorrectAddObject(prop, kNetCorrectTurnOff, 0u);
    entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, 0);
    if (prop->_pinata.tag == kPropTagGramophone) {
      CountGramophones(prop, -1);
    }
  }
  asset::assetManClose(reinterpret_cast<entityAvatarPinataProp_s*>(prop));
  const int32_t tag = avatar_support::PinataAvatarOf(prop)->juice.tag;
  if (tag == kPropTagDiscoLamp) {
    entityAvatarPinataPropUnlightPavings(prop);
  } else if (tag == kPropTagAmbientTune) {
    scenecontrol::ambientTuneSetHeld(0u);
  }
}

// Mode 12, on: "on" plays; on the host a ward prop sends every avatar of its warded tag's class out of the garden (the
// tag passed on when it is a usable one) and turns its ward on. The button shows off and switch 21 shows.
void WardOn(avatarInst_s* prop, const StatsProp* stats) {
  avatar::avatarAnimTableSetAnimSafe(prop, kAnimOn, nullptr);
  if (!IsClient() && stats->_whenOn.canWard != 0) {
    const int32_t tag = stats->_whenOn.wardAwayAnimalTag;
    const int32_t kind = support::supportPinataTagClassify(tag);
    const int32_t* user = support::supportPinataTagIsUsable(tag) != 0 ? &tag : nullptr;
    // The search hands its data word to supportPinataMsg_Send_LeaveGarden as the tag pointer it takes.
    const auto leave = reinterpret_cast<scene::scenePinataAvatarCallback>(reinterpret_cast<void (*)()>(support::supportPinataMsg_Send_LeaveGarden));
    scene::scenePinataForEachAvatarOfDefinition(static_cast<uint32_t>(kind), leave, reinterpret_cast<avatarInst_s*>(const_cast<int32_t*>(user)));
    entityAvatarPinataProp_meWardSetActive(prop, tag, 1u);
  }
  entityAvatarPinataProp_meSetTurnOnOffButton(prop, 0u);
  avatar::avatarModelSetSwitchState(prop, kSwitchWard, 1u);
}

// Mode 13, off: on the host a ward prop's ward strength is 0 (its own and its juice's) and, for a warded tag of class
// 0, the garden's ward of that tag stops. Switch 21 is hidden.
void WardOff(avatarInst_s* prop, const StatsProp* stats) {
  if (!IsClient() && stats->_whenOn.canWard != 0) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
    const int32_t tag = stats->_whenOn.wardAwayAnimalTag;
    PropOf(prop)->health = 0.0f;
    juice->health = 0.0f;
    if (support::supportPinataTagClassify(tag) == 0) {
      StopWard(prop, tag);
    }
  }
  avatar::avatarModelSetSwitchState(prop, kSwitchWard, 0u);
}

// A mode's timer counted down by the avatar's step and clamped at 0, when it runs (its bits not 0). Whether it ran out.
bool ModeTimerDone(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  if (std::bit_cast<uint32_t>(part->timer) == 0) {
    return false;
  }
  const float left = part->timer - prop->_timer.secs;
  const double clamped = -static_cast<double>(left) >= 0.0 ? 0.0 : static_cast<double>(left);  // fsel
  part->timer = static_cast<float>(clamped);
  return clamped == 0.0;
}

// The height of the garden's ground under the prop (the original reads its juice's garden unchecked).
float GroundUnder(avatarInst_s* prop, const ml::mlVec* pos) {
  diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(JuiceOf(prop)->garden);
  return diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, pos);
}

// What the prop rises or sinks this frame.
//
// Frame rate fix: the original moves it by the whole step every frame, so a stone shot up and down at a high frame rate.
float RiseThisFrame(avatarInst_s* prop) {
  const float step = PropOf(prop)->perimeterStone.riseStep;
  return frame_rate::Enabled() ? step * frame_rate::ConsoleFrames(prop->_timer.secs) : step;
}

// Mode 1: the prop rises out of the ground by its rise step until it is 0.1 above it; then the garden's count of props
// still landing goes down, its fx and sound end, it settles into mode 0 and its rest height is where it stopped.
void TickRising(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  const float ground = GroundUnder(prop, &pos);
  const float height = pos.y;
  if (height < ground + kSurfaceGap) {
    pos.y = RiseThisFrame(prop) + height;
    avatar::avatarPosSet(prop, &pos);
    return;
  }
  uint32_t* landing = garden::gardenMainGetPropsLanding(JuiceOf(prop)->garden);
  --*landing;
  EndPropFx(prop);
  scene::sceneSfxUnitRelease(&prop->scene->sfx, SfxUnit(prop, kSfxChannelProp));
  entityAvatarPinataPropSetMode(prop, 0u);
  part->perimeterStone.initialWp.y = height;
}

// Mode 6: the prop sinks by its rise step while it is more than 0.1 above the ground, then lands (mode 8).
void TickSinking(avatarInst_s* prop) {
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  const float ground = GroundUnder(prop, &pos);
  const float height = pos.y;
  if (!(height > ground + kSurfaceGap)) {
    entityAvatarPinataPropSetMode(prop, kPropModeLanding);
    return;
  }
  pos.y = height - RiseThisFrame(prop);
  avatar::avatarPosSet(prop, &pos);
}

// Whether every bundle of the wishing well's bonus items is in: each item's load unit counts its net sync time down by
// the frame's length unless no net sync player waits for it (254); a unit not loaded yet, or one still waiting for
// acks with time left, stops the check.
bool WellBundlesReady(avatarInst_s* prop) {
  entityAvatarPinataPropWishingWell_s& well = PropOf(prop)->wishingWell;
  for (WellItem* item = ItemsBegin(well); item < ItemsEnd(well); ++item) {
    asset::assetDbPackageManagerLoadUnit_s& unit = item->unit;
    const int32_t loaded = unit.finishedLoading;
    if (unit.netSyncPlayer == asset::kNoNetSyncPlayer) {
      if (loaded == 0) {
        return false;
      }
      continue;
    }
    const float left = unit.netSyncTimer - gl::glTickerGetSecs();
    unit.netSyncTimer = left;
    if (loaded == 0) {
      return false;
    }
    if (unit.netSyncAcks != 0 && left > 0.0f) {
      return false;
    }
  }
  return true;
}

// Mode 14, a used wishing well: once its throw sound is over, the coin sound of the money thrown (by the bonus rows'
// money ranges) plays once; then its loop plays while no other sound does. On the host, its timer runs down and, once
// every bundle is in, the bonus (the first item's tag as the sample, or 1 without any) comes out and it settles (mode
// 0).
void TickWishingWell(avatarInst_s* prop) {
  entityAvatarPinataPropWishingWell_s& well = PropOf(prop)->wishingWell;
  scene::sceneSfxWorkspace_s* sfx = &prop->scene->sfx;
  if (well.playedCoinReactionSfx == 0 && scene::sceneSfxUnitIsActiveOrPending(sfx, SfxUnit(prop, kSfxChannelThrow)) == 0) {
    const int32_t money = well.coinInput;
    if (money != 0) {
      const entityAvatarPinataPropWellCues_s* cues = PropWellCues(prop);
      const char* cue;
      if (money >= cues->rows[0].lowest && money <= cues->rows[1].highest) {
        cue = cues->smallCue;
      } else if (money < cues->rows[2].lowest || money > cues->rows[2].highest) {
        cue = cues->largeCue;
      } else {
        cue = cues->mediumCue;
      }
      avatar::avatarSfxRequestExecDefault(prop, kSfxChannelCoins, cue, 0u, 0u, 0u, 1.0f);
    }
    well.playedCoinReactionSfx = 1;
  }
  if (well.playedCoinReactionSfx != 0 && scene::sceneSfxUnitIsActiveOrPending(sfx, SfxUnit(prop, kSfxChannelCoins)) == 0 && scene::sceneSfxUnitIsActiveOrPending(sfx, SfxUnit(prop, kSfxChannelProp)) == 0) {
    avatar::avatarSfxRequestExecDefault(prop, kSfxChannelProp, PropWellCues(prop)->loopCue, 0u, 0u, 0u, 1.0f);
  }
  if (IsClient()) {
    return;
  }
  if (std::bit_cast<uint32_t>(well.waitTimer) != 0) {
    const float left = well.waitTimer - prop->_timer.secs;
    well.waitTimer = static_cast<float>(-static_cast<double>(left) >= 0.0 ? 0.0 : static_cast<double>(left));  // fsel
  }
  if (well.waitTimer > 0.0f || !WellBundlesReady(prop)) {
    return;
  }
  if (ItemsEnd(well) == ItemsBegin(well)) {
    well.sampleBonusItemTag = 1;
  } else {
    well.sampleBonusItemTag = ItemsBegin(well)->tag;
  }
  support::supportPinataWishingWellOutputBonusItems(prop);
  entityAvatarPinataPropSetMode(prop, 0u);
}

}  // namespace

// entityAvatarPinataPropSetMode(prop, mode): leaving a vibrating mode (2 or 3) ends its fx and sound; leaving the used
// wishing well (14) resets it. Then the mode: 1 starts its fx and sound; 2, 3 and 5 time the vibration by the move
// spline; 4 disappears; 6 digs the ground under it; 8 lands it (the garden's landing count down, callout 17, its
// surfaces, matrix, cylinder and the diggable surface) and goes on into 9; 10 and 11 turn it on and off; 12 and 13
// its ward; 14 uses the wishing well (its timer from the well's params, 2000 more on a client, the throw ability off).
// The original reads the stats from guest address 0 on when there are none.
void entityAvatarPinataPropSetMode(avatarInst_s* prop, uint32_t mode) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  for (;;) {
    const StatsProp* stats = PropStats(prop);
    const int32_t previous = part->mode;
    if (previous >= 2 && previous <= 3) {
      EndPropFx(prop);
      scene::sceneSfxUnitRelease(&prop->scene->sfx, SfxUnit(prop, kSfxChannelProp));
    } else if (previous == kPropModeWishingWellUsed) {
      LeaveWishingWellUsed(prop, mode);
    }
    part->mode = static_cast<int32_t>(mode);
    switch (static_cast<int32_t>(mode)) {
      case kPropModeRising:
        entityAvatarPinataProp_meStartParticleFx(prop);
        entityAvatarPinataProp_meStartSfx(prop);
        prop->_deflect.surfaceMask = 0;
        return;
      case kPropModeDisappearing:
        Disappear(prop);
        return;
      case kPropModeDigging:
        DigUnder(prop);
        return;
      case kPropModeLanding: {
        uint32_t* landing = garden::gardenMainGetPropsLanding(JuiceOf(prop)->garden);
        --*landing;
        CalloutExec(prop, kCalloutLanded);
        prop->_deflect.surfaceMask = kSurfaceMaskLanded;
        avatar::avatarMtxBuild(prop);
        avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(prop, 0xFFFFFFFFu);
        pinatajuice::pinatajuiceAffectDiggableSurface(JuiceOf(prop), prop, 1u);
        mode = kPropModeLanded;
        continue;
      }
      case kPropModeTurningOn:
        TurnOn(prop, stats);
        return;
      case kPropModeTurningOff:
        TurnOff(prop, stats);
        return;
      case kPropModeOn:
        WardOn(prop, stats);
        return;
      case kPropModeOff:
        WardOff(prop, stats);
        return;
      case kPropModeWishingWellUsed: {
        const float wait = PropWellCues(prop)->usedTime;
        part->wishingWell.playedCoinReactionSfx = 0;
        part->wishingWell.waitTimer = wait;
        if (IsClient()) {
          part->wishingWell.waitTimer += kClientWellDelay;
        }
        support::supportPinataMsg_Send_AbilityModify(prop, kAbilityThrowMoney, 0u);
        return;
      }
      case 2:
      case 3:
      case 5:
        part->timer = part->perimeterStone.moveSpline.get()[kSplineLengthIndex];
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_82356FD0, entityAvatarPinataPropSetMode);

// entityAvatarPinataProp_meInstTick(prop): an ordered prop that is landed or on (9 or 12) sets props burning. Then its
// mode: at rest the wishing well ticks its ambient sound; it rises out of the ground (1) or sinks (6); it vibrates and
// moves (2, 3 and 5) or vibrates (4) for its timer, then moves on (2 to 6, 3 removed, 4 to 5, 5 to its wanted mode); 7
// sinks; the switch animations end (10 to 12, 11 to 13); the disco lamp's light sweep runs (12); the wishing well
// finishes (14). Its base changed flag clears, its fx ticks, its locator emitters retry, and it ticks as a pinata
// avatar.
void entityAvatarPinataProp_meInstTick(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  if (part->order != 0 && PropStats(prop)->canBurn != 0) {
    const int32_t mode = part->mode;
    if (mode == kPropModeLanded || mode == kPropModeOn) {
      entityAvatarPinataProp_meTestPropBurning(prop, prop);
    }
  }
  switch (part->mode) {
    case 0:
    case kPropModeLanded:
      if (avatar_support::PinataAvatarOf(prop)->juice.tag == kPropTagWishingWell) {
        support::supportPinataAvatarAmbientSoundTick(prop);
      }
      break;
    case kPropModeRising:
      TickRising(prop);
      break;
    case 2:
      entityAvatarPinataProp_meVibrateAndMove(prop);
      if (ModeTimerDone(prop)) {
        entityAvatarPinataPropSetMode(prop, kPropModeDigging);
      }
      break;
    case 3:
      entityAvatarPinataProp_meVibrateAndMove(prop);
      if (ModeTimerDone(prop)) {
        entityAvatarPinataPropSetMode(prop, 0u);
        scene::sceneAvatarRemoveInstX(prop);
      }
      break;
    case kPropModeDisappearing:
      entityAvatarPinataProp_meVibrate(prop);
      if (ModeTimerDone(prop)) {
        entityAvatarPinataPropSetMode(prop, 5u);
      }
      break;
    case 5:
      entityAvatarPinataProp_meVibrateAndMove(prop);
      if (ModeTimerDone(prop)) {
        entityAvatarPinataPropSetMode(prop, static_cast<uint32_t>(part->wantedMode));
      }
      break;
    case kPropModeDigging:
      TickSinking(prop);
      break;
    case 7:
      entityAvatarPinataPropSetMode(prop, kPropModeDigging);
      break;
    case kPropModeTurningOn:
      if (avatar::avatarAnimIsStreamAtEnd(prop, 0u) != 0) {
        entityAvatarPinataPropSetMode(prop, kPropModeOn);
      }
      break;
    case kPropModeTurningOff:
      if (avatar::avatarAnimIsStreamAtEnd(prop, 0u) != 0) {
        entityAvatarPinataPropSetMode(prop, kPropModeOff);
      }
      break;
    case kPropModeOn:
      if (prop->_pinata.tag == kPropTagDiscoLamp) {
        entityAvatarPinataPropTickLightSweep(prop);
      }
      break;
    case kPropModeWishingWellUsed:
      TickWishingWell(prop);
      break;
    default:
      break;
  }
  if (part->baseAvatarChanged != 0) {
    part->baseAvatarChanged = 0;
  }
  entityAvatarPinataProp_meTickParticleFx(prop);
  if (part->particlesOn != 0) {
    // Frame rate fix: the original counts the wait down every frame; every console frame here.
    const int32_t retry = part->fxRetryWait;
    if (retry > 0 && frame_rate::ConsoleFrameDue()) {
      const int32_t left = retry - 1;
      part->fxRetryWait = left;
      if (left <= 0) {
        entityAvatarPinataProp_meStartLocatorEmitter(prop);
      }
    }
  }
  pinataavatar::pinataavatarInstTick(prop);
}
DETIP_NATIVE(sub_82357D90, entityAvatarPinataProp_meInstTick);

// entityAvatarPinataProp_meHandleSceneInsertMsg(prop) (name proposed): a prop put in a scene. A vibrating one (733)
// flattens the ground under it and is lifted to it; one of this box in modes 1 to 6 stops there. A 734 (the challenges'
// trapdoor) makes itself the challenges' while the tutorial holds the game, a scarer without an owner raises the
// ruffians' count. A prop without a model of several units that is not on a floor leaves the scene; else (not a decoy)
// it takes its wanted mode, switches the other weather controllers off on the host, holds its global effects, attaches
// to its base on the host (the totem pieces, tags 799 to 802 and 860 to 867), and takes an order. Then a client takes
// its wanted mode, a prop with its particles on starts its locator emitters, and on a client the totem pieces are added
// to the garden's pole. The original reads the stats from guest address 0 on when there are none.
void entityAvatarPinataProp_meHandleSceneInsertMsg(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const int32_t tag = prop->_pinata.tag;
  if (tag == kPropTagVibrating) {
    diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(JuiceOf(prop)->garden);
    pinatajuice::pinatajuiceAffectDiggableSurface(JuiceOf(prop), prop, 1u);
    // The original passes a third argument (4), which the native definition does not take.
    support::meFlattenDiggableSurfaceAroundAvatar(garden::gardenMainGetGarden(), prop);
    ml::mlVec pos;
    avatar::avatarPosGet(prop, &pos);
    const float ground = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &pos);
    const float lifted = ground + kSurfaceGap;
    if (!(pos.y > lifted)) {
      pos.y = lifted;
      avatar::avatarPosSet(prop, &pos);
      avatar::avatarMtxBuild(prop);
    }
    const int32_t mode = part->mode;
    if (mode >= 1 && mode <= 6 && IsLocal(prop)) {
      return;
    }
  } else if (tag == kPropTagChallenge) {
    if (ui::uiTutorialGetReleased() == 0) {
      pinataobj::pinataobjSetInteractionPossible(prop, 0u);
      auto* runtime = static_cast<scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(garden::gardenMainChallenges(garden::gardenMainGetGarden()).get());
      runtime->trapdoor = prop;
    }
  } else if (tag == kPropTagScarer) {
    if (support::supportPinataMsg_Send_GetOwner(prop) == 0) {
      scenecontrol::entitySceneControlPinataRuffiansIncrementScarerPropCount();
    }
  }
  model::modelInst_s* model = prop->_model.draw;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
  if ((model == nullptr || gl::glModelGetUnitCount(model) <= 1) && juice != nullptr && juice->owner == 0) {
    scene::sceneAvatarRemoveInstX(prop);
  } else {
    const StatsProp* stats = PropStats(prop);
    if (support::supportPinataObjIsDecoy(prop) == 0) {
      if (part->wantedMode != part->mode) {
        entityAvatarPinataPropSetMode(prop, static_cast<uint32_t>(part->wantedMode));
      }
      if (IsHosting() && stats->isWeatherController != 0) {
        meSwitchOffAllOtherWeatherControllers(prop->scene, prop);
      }
      entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, 1);
      if (IsTotemPiece(prop->_pinata.tag) && !IsClient()) {
        entityAvatarPinataProp_meAttachToBase(prop);
      }
      if (stats->canBurn != 0) {
        TakeOrder(prop);
      }
    }
  }
  if (IsClient()) {
    entityAvatarPinataPropSetMode(prop, static_cast<uint32_t>(part->wantedMode));
  }
  if (part->particlesOn != 0) {
    entityAvatarPinataProp_meStartLocatorEmitter(prop);
  }
  if (!IsClient()) {
    return;
  }
  const int32_t kind = prop->_pinata.tag;
  if (IsTotemPiece(kind)) {
    const uint32_t onPole = JuiceOf(prop)->speechevents.statusLocked == 0 ? 1u : 0u;
    garden::gardenTotemPoleTryAddHead(garden::gardenMainGetGarden(), kind, prop, static_cast<int32_t>(onPole), static_cast<int32_t>(onPole));
  }
}
DETIP_NATIVE(sub_82359088, entityAvatarPinataProp_meHandleSceneInsertMsg);

}  // namespace detip::native::entity
