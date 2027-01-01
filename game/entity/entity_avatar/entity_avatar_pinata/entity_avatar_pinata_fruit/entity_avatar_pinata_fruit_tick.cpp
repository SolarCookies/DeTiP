// entity_avatar_pinata_fruit_tick, native: a fruit's tick through its modes (growing, ripe on its tree, rotting,
// falling, resting, squashed, eaten and harvested), and a growing fruit told by the host to take its full size (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_tick.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/support/support_pinata_avatar.h"
#include "ml/ml_fpu.h"
#include "ml/ml_interp.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kFallGravity = std::bit_cast<float>(0xC37A0000u);  // 0x821618E0: -250
constexpr uint32_t kFallLanded = 2;

// The scale through a fruit's growth (0x82BD7608, 16 keys of a scalar table; the guest's read only data).
constexpr ml::mlInterpKey_s kGrowthCurve[] = {
    {std::bit_cast<float>(0x00000000u), std::bit_cast<float>(0x3A83126Fu)},
    {std::bit_cast<float>(0x3DCCCCCDu), std::bit_cast<float>(0x3A83126Fu)},
    {std::bit_cast<float>(0x3E2E147Bu), std::bit_cast<float>(0x3E570A3Du)},
    {std::bit_cast<float>(0x3E4CCCCDu), std::bit_cast<float>(0x3E4CCCCDu)},
    {std::bit_cast<float>(0x3E99999Au), std::bit_cast<float>(0x3E4CCCCDu)},
    {std::bit_cast<float>(0x3EBD70A4u), std::bit_cast<float>(0x3ED70A3Du)},
    {std::bit_cast<float>(0x3E99999Au), std::bit_cast<float>(0x3ECCCCCDu)},
    {std::bit_cast<float>(0x3ECCCCCDu), std::bit_cast<float>(0x3ECCCCCDu)},
    {std::bit_cast<float>(0x3F11EB85u), std::bit_cast<float>(0x3F2147AEu)},
    {std::bit_cast<float>(0x3F19999Au), std::bit_cast<float>(0x3F19999Au)},
    {std::bit_cast<float>(0x3F333333u), std::bit_cast<float>(0x3F19999Au)},
    {std::bit_cast<float>(0x3F451EB8u), std::bit_cast<float>(0x3F570A3Du)},
    {std::bit_cast<float>(0x3F4CCCCDu), std::bit_cast<float>(0x3F4CCCCDu)},
    {std::bit_cast<float>(0x3F666666u), std::bit_cast<float>(0x3F4CCCCDu)},
    {std::bit_cast<float>(0x3F7851ECu), std::bit_cast<float>(0x3F866666u)},
    {std::bit_cast<float>(0x3F800000u), std::bit_cast<float>(0x3F800000u)},
};

// The avatar scaled to `scale` on all three axes when it is not already (its matrix marked stale and its scale dirty).
void SetScale(avatarInst_s* fruit, float scale) {
  if (fruit->scale.x == scale && fruit->scale.y == scale && fruit->scale.z == scale) {
    return;
  }
  const uint32_t flags = fruit->objectInstance._netsync.actualDirtyFlags;
  fruit->scale.x = scale;
  fruit->scale.y = scale;
  fruit->_mtx.isValid = 0;
  fruit->scale.z = scale;
  fruit->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
}

// The colour displacement of a ripening or rotting fruit: the share of its colour time gone (1 without a time, held to
// 0 to 1), set in its model's channels `a` and `b`; then its colour timer counted down unless it is 0.
void TickColour(avatarInst_s* fruit, float time, uint32_t a, uint32_t b) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const float timer = part->colourDisplacementTimer;
  if (!(timer > 0.0f)) {
    return;
  }
  float amount = 1.0f;
  if (time != 0.0f) {
    const float share = (timer - time) / -time;
    if (!(share > 1.0f)) {
      amount = std::max(0.0f, share);
    }
  }
  model::modelInst_s* model = fruit->_model.draw;
  if (model != nullptr) {
    gl::glModelSetColourDisplacementInBaseTargetFormat(model, a, b, amount);
  }
  if (IsRunning(part->colourDisplacementTimer)) {
    CountDown(fruit, &part->colourDisplacementTimer);
  }
}

// Mode 1, growing: the grown amount moves toward 1 by the scale step times the step (the scale step itself cleared once
// it arrives), and the fruit takes its final scale times the growth curve at that amount.
void TickGrowing(avatarInst_s* fruit, float step) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const float gap = 1.0f - part->scaleCycle;
  const float scaleStep = part->scaleStep;
  const float amount = scaleStep * step;
  const float beyond = std::fabs(gap) - amount;
  part->scaleStep = beyond >= 0.0f ? scaleStep : 0.0f;
  const float grown = part->scaleCycle;
  const float moved = beyond >= 0.0f ? amount : 0.0f;
  const float toGo = 1.0f - grown;
  const float next = (toGo >= 0.0f ? moved : -moved) + grown;
  part->scaleCycle = beyond >= 0.0f ? next : 1.0f;
  const float clamped = std::min(part->scaleCycle, 1.0f);
  const float curve = ml::mlInterpTable(clamped, kGrowthCurve, 16, 0);
  SetScale(fruit, curve * part->finalScale);
  avatar::avatarMtxBuild(fruit);
}

// A timer that is running counted down; true when it reaches 0.
bool TimerEnds(avatarInst_s* fruit, float* timer) {
  return IsRunning(*timer) && CountDown(fruit, timer);
}

}  // namespace

// entityAvatarPinataFruit_meReceiveFullSize(fruit, msg, offset) (name proposed): the message unpacked; a growing or
// paused fruit takes its full scale (its matrix marked stale when that changed it), its matrix built again and its
// grown amount set to 1.
void entityAvatarPinataFruit_meReceiveFullSize(avatarInst_s* fruit, platform::online::liveMsg_s* msg, uint32_t offset) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0u));
  platform::online::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (part->mode == kFruitModeGrow || part->mode == kFruitModePause) {
    SetScale(fruit, part->finalScale);
    avatar::avatarMtxBuild(fruit);
    part->scaleCycle = 1.0f;
  }
  platform::online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82342B50, entityAvatarPinataFruit_meReceiveFullSize);

// _entityAvatarPinataFruitInstTick(fruit): nothing while it waits for its tree. Otherwise its fall timer counts down,
// and by mode: growing (1) until full grown, then the host sends that once and its ripe colour comes in (ripe, mode 3,
// when it has none left); ripe (3) until its timer ends, when it falls (mode 6, sent) unless its stats keep it on the
// tree or this box is a client; rotting (4) until it dies (mode 5, sent) as its rot colour comes in; falling (6) until
// it lands (mode 7); resting (8) until it rots (mode 4, sent); squashed (11), eaten (12) and harvested (13) by their own
// ticks. Then the pinata avatar's tick.
void _entityAvatarPinataFruitInstTick(avatarInst_s* fruit) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const stats::statsAvatarFruit_s* stats = FruitStats(fruit);
  if (part->waitingForTree != 0) {
    return;
  }
  const float step = fruit->_timer.secs;
  if (IsRunning(part->willFallIfAttackedTimer)) {
    CountDown(fruit, &part->willFallIfAttackedTimer);
  }
  switch (part->mode) {
    case kFruitModeGrow:
      if (part->scaleCycle < 1.0f) {
        TickGrowing(fruit, step);
        break;
      }
      if (part->haveSentLiveMatureMsg == 0) {
        part->haveSentLiveMatureMsg = 1;
        if (IsHosting()) {
          entityAvatarPinataFruitNetSyncSendGrown(fruit);
        }
      }
      if (!(part->colourDisplacementTimer > 0.0f)) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeRipe);
        break;
      }
      TickColour(fruit, stats->timers.ripenTime, 1, 2);
      break;
    case kFruitModeRipe:
      if (!TimerEnds(fruit, &part->timer)) {
        break;
      }
      // Without stats the original reads the flag from guest address 840; a native fruit has its stats.
      if (stats->doesntDrop != 0 || IsClient()) {
        break;
      }
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
      entityAvatarPinataFruitNetSyncSendDropOffTree(fruit, 1);
      break;
    case kFruitModeRot:
      if (TimerEnds(fruit, &part->timer)) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeDie);
        pinataavatar::pinataavatarNetSyncSendHealthChange(fruit, 0);
      }
      TickColour(fruit, stats->timers.rottingTime, 2, 3);
      break;
    case kFruitModeFall:
      // The step, gravity, the stats' bounce and no drag; its peak filled; it may bounce and is kept in the garden.
      // (The original also leaves the fall's ground callback, 0x8257D118, in two unused argument slots.)
      if (support::supportPinataAvatarTickFall(fruit, step, kFallGravity, 1, &part->peakHeight, &part->peakPitch, &part->peakRoll, stats->damping, 0.0f, nullptr, 1, 1, 0) == kFallLanded) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeLand);
      }
      break;
    case kFruitModeRest:
      if (TimerEnds(fruit, &part->timer)) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeRot);
        pinataavatar::pinataavatarNetSyncSendHealthChange(fruit, 1);
      }
      break;
    case kFruitModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(fruit, &part->squashEffect) != 0) {
        _entityAvatarPinataFruitUnSquash(fruit);
      }
      break;
    case kFruitModeBeingEaten:
      support::supportPinataAvatarEatTick(fruit, &part->eatData, part->foodSource);
      break;
    case kFruitModeBeingHarvested:
      support::supportPinataAvatarHarvestTick(fruit, &part->harvestData);
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(fruit);
}
DETIP_NATIVE(sub_82342C48, _entityAvatarPinataFruitInstTick);

}  // namespace detip::native::entity
