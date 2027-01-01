// entity_avatar_pinata_seed_tick, native: a seed's tick, by its mode: falling, resting, waiting to seed itself or to be
// planted, rotting into death, squashed, eaten or harvested; then its colour and the pinata avatar's tick (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_tick.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_pending.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kGravity = -250.0f;  // 0x821618E0
constexpr uint32_t kFallLanded = 2;

// The seed's timer run down by the frame's step and held at 0, when it is running. Returns whether it reached 0.
bool RunDownTimer(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  return IsRunning(part->timer) && CountDown(seed, &part->timer);
}

// Once its anim has ended the seed stands.
void StandWhenAnimEnds(avatarInst_s* seed) {
  if (avatar::avatarAnimIsStreamAtEnd(seed, 0) == 0) {
    return;
  }
  PlayAnim(seed, "stand");
}

// The seed goes to `mode` and tells the session whether it is healthy.
void SetModeAndHealth(avatarInst_s* seed, int32_t mode, uint32_t healthy) {
  _entityAvatarPinataSeedSetMode(seed, mode);
  pinataavatar::pinataavatarNetSyncSendHealthChange(seed, healthy);
}

// A falling seed falls (its peak filled, bouncing by its stats, passing through the avatars of its ignore list) until it
// lands. (The original also leaves the fall's ground callback, 0x8257D118, and the list in two unused argument slots.)
void TickFalling(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  ds::dsList2_s* list = &part->avatarIgnoreList;
  void* hits = list->top.get() != list->base.get() ? list : nullptr;
  if (support::supportPinataAvatarTickFall(seed, seed->_timer.secs, kGravity, 1, &part->peakHeight, &part->peakPitch, &part->peakRoll, SeedStats(seed)->damping, 0.0f, hits, 1, 1, 0) == kFallLanded) {
    _entityAvatarPinataSeedSetMode(seed, kSeedModeLand);
  }
}

// Seeding itself: when its timer runs out, a seed that can seed is let off big brother once, and plants itself (telling
// the session) when its food source is gone, big brother agrees and it can be planted here; otherwise it waits its
// stats' plant time again. One that cannot seed waits on its excluded surface. Then it stands once its anim ends.
void TickSelfSeed(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  if (RunDownTimer(seed)) {
    const int32_t tag = SeedStats(seed)->produceDb;
    if (_entityAvatarPinataSeedCanSeed(seed) != 0) {
      part->plantOnBuy = 1;
      if (scene::scenePinataFoodSourceGetValid(part->foodSource) == 0 && entityAvatarPinataSeedBigBrotherSaysYes(seed, tag, 0) != 0 && entityAvatarPinataSeedCanBePlanted(seed, seed->scene) != 0) {
        _entityAvatarPinataSeedSetMode(seed, kSeedModeSeed);
        entityAvatarPinataSeedNetSyncSendSelfSeed(seed);
      } else {
        part->timer = stats::statsAvatarSeedGetPlantTime(SeedStats(seed));
      }
    } else {
      _entityAvatarPinataSeedSetMode(seed, kSeedModeOnExcludedSurface);
    }
  }
  StandWhenAnimEnds(seed);
}

// Seeding (not on a client): once its anim has ended and its plant's bundles are loaded, a seed that can be planted
// grows its plant and leaves the scene; one that cannot rests, the host telling the session.
void TickSeed(avatarInst_s* seed) {
  if (IsClient() || avatar::avatarAnimIsStreamAtEnd(seed, 0) == 0) {
    return;
  }
  if (asset::assetDbPackageManagerIsUnitLoaded(&SeedOf(seed)->loadUnit.unit) == 0) {
    return;
  }
  if (entityAvatarPinataSeedCanBePlanted(seed, seed->scene) != 0) {
    if (spawn::spawn_plant(seed) != 0) {
      scene::sceneAvatarRemoveInstX(seed);
    }
    return;
  }
  _entityAvatarPinataSeedSetMode(seed, kSeedModeRest);
  if (IsHosting()) {
    entityAvatarPinataSeedNetSyncSendPlant(seed);
  }
}

}  // namespace

// _entityAvatarPinataSeedInstTick(seed): a seed attempting its launch that cannot be launched leaves the scene; a
// falling one falls; a resting one rots (9) when its timer runs out, else stands; one on an excluded surface rots when
// its timer runs out and it cannot seed, then stands; one seeding itself (7) or seeding (8) goes on; a rotting one dies
// (10) when its timer runs out; a squashed one comes back when the squash is over; an eaten or harvested one ticks that.
// Then its colour and the pinata avatar's tick.
void _entityAvatarPinataSeedInstTick(avatarInst_s* seed) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  switch (part->mode) {
    case kSeedModeAttemptLaunch:
      if (part->canBeLaunched == 0) {
        scene::sceneAvatarRemoveInstX(seed);
      }
      break;
    case kSeedModeFall:
      TickFalling(seed);
      break;
    case kSeedModeRest:
      if (RunDownTimer(seed)) {
        SetModeAndHealth(seed, kSeedModeRot, 1);
        break;
      }
      StandWhenAnimEnds(seed);
      break;
    case kSeedModeOnExcludedSurface:
      if (RunDownTimer(seed) && _entityAvatarPinataSeedCanSeed(seed) == 0) {
        SetModeAndHealth(seed, kSeedModeRot, 1);
      }
      StandWhenAnimEnds(seed);
      break;
    case kSeedModeSelfSeed:
      TickSelfSeed(seed);
      break;
    case kSeedModeSeed:
      TickSeed(seed);
      break;
    case kSeedModeRot:
      if (RunDownTimer(seed)) {
        SetModeAndHealth(seed, kSeedModeDie, 0);
      }
      break;
    case kSeedModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(seed, &part->squashEffect) != 0) {
        _entityAvatarPinataSeedUnSquash(seed);
      }
      break;
    case kSeedModeBeingEaten:
      support::supportPinataAvatarEatTick(seed, &part->eatData, part->foodSource);
      break;
    case kSeedModeBeingHarvested:
      support::supportPinataAvatarHarvestTick(seed, &part->harvestData);
      break;
    default:
      break;
  }
  if (part->colourDisp.get() != nullptr) {
    bif::bifColourDispTick(part->colourDisp);
  }
  pinataavatar::pinataavatarInstTick(seed);
}
DETIP_NATIVE(sub_8235DA18, _entityAvatarPinataSeedInstTick);

}  // namespace detip::native::entity
