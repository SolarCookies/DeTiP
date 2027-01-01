// entity_avatar_pinata_vegetable_tick, native: a vegetable's tick: settling on the ground once its countdown ends, then
// by mode: falling, landing, ripening and rotting by its lifespan, being squashed, eaten or harvested; then the pinata
// avatar's own tick (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_tick.cpp).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_pending.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr uint32_t kFallLanded = 2;
constexpr float kGravity = std::bit_cast<float>(0xC37A0000u);  // 0x821618E0: -250

// The fall ticked: no pitch, the stats' bounce, no drag or hit data, it may bounce and is kept in the garden. (The
// original also leaves the fall's ground callback, 0x8257D118, in two unused argument slots, and r4 unset.) Without
// stats the original reads the bounce from guest address 932; a native vegetable has its stats.
uint32_t TickFall(avatarInst_s* veg) {
  const stats::statsAvatarVegetable_s* stats = VegetableStats(veg);
  return support::supportPinataAvatarTickFall(veg, veg->_timer.secs, kGravity, 0, nullptr, nullptr, nullptr, stats->damping, 0.0f, nullptr, 1, 1, 0);
}

// The colour and the lifespan ticked; once the lifespan's timer is not above 0 the vegetable goes to `next` and sends
// its health change.
void TickLifespan(avatarInst_s* veg, float bif::bifLifespan_s::*timer, int32_t next, uint32_t health) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  bif::bifColourDispTick(part->colourDisp);
  bif::bifLifespanTick(part->lifespan);
  if (part->lifespan.get()->*timer > 0.0f) {
    return;
  }
  _entityAvatarPinataVegetableSetMode(veg, next);
  pinataavatar::pinataavatarNetSyncSendHealthChange(veg, health);
}

}  // namespace

// _entityAvatarPinataVegetableInstTick(inst): the settle countdown (settling on the ground when it reaches 0), the
// mode's step, then pinataavatarInstTick.
void _entityAvatarPinataVegetableInstTick(avatarInst_s* inst) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(inst);
  if (part->settleFrames != -1) {
    if (part->settleFrames == 0) {
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(inst, nullptr, nullptr);
    }
    --part->settleFrames;
  }
  switch (part->mode) {
    case kVegetableModeGrowing:
      if (TickFall(inst) == kFallLanded) {
        _entityAvatarPinataVegetableSetMode(inst, kVegetableModeThrown);
      }
      break;
    case kVegetableModeThrown:
      if (avatar::avatarAnimIsStreamAtEnd(inst, 0) == 0) {
        break;
      }
      if (produce::IsClient()) {
        const int32_t next = part->nextWantedMode;
        if (next != kVegetableModeRotten && next != kVegetableModeResting) {
          part->nextWantedMode = kVegetableModeResting;
        }
      }
      _entityAvatarPinataVegetableSetMode(inst, part->nextWantedMode);
      break;
    case kVegetableModeResting:
      TickLifespan(inst, &bif::bifLifespan_s::timeUntilOldAge, kVegetableModeRotten, 1);
      break;
    case kVegetableModeKilled:
      if (avatar::avatarAnimIsStreamAtEnd(inst, 0) != 0) {
        _entityAvatarPinataVegetableSetMode(inst, kVegetableModeExploded);
      }
      break;
    case kVegetableModeRotten:
      TickLifespan(inst, &bif::bifLifespan_s::timeUntilDieing, kVegetableModeExploded, 0);
      break;
    case kVegetableModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(inst, &part->squashEffect) != 0) {
        _entityAvatarPinataVegetableUnSquash(inst);
      }
      break;
    case kVegetableModeEaten:
      support::supportPinataAvatarEatTick(inst, &part->eatData, part->foodSource);
      break;
    case kVegetableModeHarvested:
      support::supportPinataAvatarHarvestTick(inst, &part->harvestData);
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(inst);
}
DETIP_NATIVE(sub_82379F38, _entityAvatarPinataVegetableInstTick);

}  // namespace detip::native::entity
