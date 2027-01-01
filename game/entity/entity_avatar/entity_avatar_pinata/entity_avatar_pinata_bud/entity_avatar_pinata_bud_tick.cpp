// entity_avatar_pinata_bud_tick, native: the bud's tick, the fx another box sent for it, and keeping a bud on its
// locator of the plant it grows on (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_tick.cpp).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/fx/fx.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kFallGravity = std::bit_cast<float>(0xC2960000u);    // 0x82161D38: -75
constexpr float kFxScaleStep = std::bit_cast<float>(0x3C000000u);    // 0x82161130: 1/128
constexpr float kFxQuickTime = -2.0f;                                // 0x82161104
constexpr uint32_t kPackFxScale = 464;                               // the pinata pack workspace's fx scale pack
constexpr uint32_t kFallLanded = 2;

// The fx owner record the received fx runs with (0x82C3AEE8: 0, the bud, 0) and its op code run time (0x83EA04C0), the
// guest's globals.
struct BudFxOwner {
  uint32_t first;
  Ptr<avatarInst_s> avatar;
  uint32_t last;
};

BudFxOwner& FxOwner() {
  static BudFxOwner owner{};
  return owner;
}

avatar::dbOpCodeRunTime_s& FxRunTime() {
  static avatar::dbOpCodeRunTime_s runTime{};
  return runTime;
}

// The bud's timer counted down by the step and held at 0; true once it reaches 0.
bool CountDownTimer(avatarInst_s* bud) {
  return CountDown(bud, &BudOf(bud)->timer);
}

// A timer that ends a mode: a running timer is counted down; the mode ends once it reaches 0, or when it was not running
// or is not above 0 (the original tests the word for 0, then the float).
bool TimerRunsOut(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  if (IsRunning(part->timer) && CountDownTimer(bud)) {
    return true;
  }
  return !(part->timer > 0.0f);
}

// Whether the bud's colour display follows its parent's water meter in a mode (2, 3, 4, 6 to 9, 12, or past 15).
bool FollowsWatermeter(int32_t mode) {
  switch (mode) {
    case kBudModeNone:
    case kBudModeResting:
    case kBudModeGrown:
    case kBudModeRotting:
    case kBudModeRemoved:
    case kBudModeEaten:
    case kBudModeHarvested:
    case kBudModeSold:
      return false;
    default:
      return true;
  }
}

}  // namespace

// entityAvatarPinataBud_meUpdatePosRot(bud): the bud moved and turned to its locator on the parent's posed model.
void entityAvatarPinataBud_meUpdatePosRot(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  avatarInst_s* parent = part->attachedToAvatar;
  const auto* locator = reinterpret_cast<const db::dbLocatorUnit_s*>(part->locUnit.get());
  model::modelInst_s* model = parent->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec pos;
  ml::mlRot_s rot;
  db::dbLocatorGetPosition(locator, &parent->_mtx.basis, pose, &pos);
  avatar::avatarModelLocatorGetRotation(part->attachedToAvatar, reinterpret_cast<const db::dbLocatorUnit_s*>(part->locUnit.get()), &rot);
  avatar::avatarPosSet(bud, &pos);
  avatar::avatarRotSetPYR(bud, &rot);
}
DETIP_NATIVE(sub_8231FA88, entityAvatarPinataBud_meUpdatePosRot);

// entityAvatarPinataBudReceiveFxMsg(bud, msg, offset) (name proposed): live message 177 from another box, an fx and its
// scale (sent in 1/128ths). With a scene active the fx is started at the bud, scaled by the bud's x scale times that,
// and its emitter made quick when it was made.
void entityAvatarPinataBudReceiveFxMsg(avatarInst_s* bud, platform::online::liveMsg_s* msg, uint32_t offset) {
  constexpr uint32_t kGameIdBits = 21;
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0u));
  platform::online::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  uint64_t aidValue = 0;
  uint32_t scaleWord = 0;
  const uint32_t aidBits = net::netPackPinataCompressXUIDFrom(buffer, &aidValue, kGameIdBits);
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetPack(kPackFxScale), buffer, &scaleWord, 0, aidBits + kGameIdBits);
  const float scale = static_cast<float>(scaleWord) * kFxScaleStep;
  platform::online::meLiveMsgsInstReleaseDataBuffer(buffer);
  app::appScene_s* scene = app::appSceneGetActiveScene();
  if (scene == nullptr) {
    return;
  }
  BudFxOwner& owner = FxOwner();
  avatar::dbOpCodeRunTime_s& runTime = FxRunTime();
  owner.first = 0;
  runTime.flags = 0;
  owner.avatar = bud;
  owner.last = 0;
  ml::mlVec pos;
  avatar::avatarPosGet(bud, &pos);
  runTime.userData = &owner;
  runTime.wp = pos;
  runTime.flags = runTime.flags | avatar::kRunTimeHasUserData | avatar::kRunTimeHasWp;
  runTime.scale = bud->scale.x * scale;
  runTime.flags |= avatar::kRunTimeHasScale;
  // The aid travels as eight bytes read as one value: kept as the guest held them (big endian).
  alignas(8) uint8_t aid[obj::kAidSize];
  for (uint32_t i = 0; i < obj::kAidSize; ++i) {
    aid[i] = static_cast<uint8_t>(aidValue >> (56 - 8 * i));
  }
  if (fx::fxNextGenSceneExecAsset(&scene->fxNextGen, aid, &runTime) == -1) {
    return;
  }
  support::supportFxNextGenIfMadeThenSetEmitterQuick(scene, kFxQuickTime);
}
DETIP_NATIVE(sub_8231F500, entityAvatarPinataBudReceiveFxMsg);

// _entityAvatarPinataBudInstTick(bud): the bud through its modes: timed modes move on once the timer is out, modes on
// the parent follow its locator, falling drops it (gravity -75, its stats' bounce, landing on the ground), squashed
// returns to its mode before once the squash is done, eaten and harvested run those ticks. In most modes its colour
// follows the parent's water meter; then it ticks as a pinata avatar.
void _entityAvatarPinataBudInstTick(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  switch (part->mode) {
    case kBudModeResting:  // rotting once the timer is out
      if (IsRunning(part->timer) && CountDownTimer(bud)) {
        _entityAvatarPinataBudInstSetMode(bud, kBudModeRotting);
      }
      break;
    case kBudModeGrowing:  // on its parent: grown once the anim ends
      if (part->owner.get() != nullptr) {
        entityAvatarPinataBud_meUpdatePosRot(bud);
        if (avatar::avatarAnimIsStreamAtEnd(bud, 0) != 0) {
          _entityAvatarPinataBudInstSetMode(bud, kBudModeGrown);
        }
      }
      break;
    case kBudModeFalling:
      // The step, gravity, the stats' bounce and no drag; its peak filled; it may bounce and is kept in the garden. (The
      // original also leaves the fall's ground callback, 0x8257D118, and the stats in unused argument slots; without
      // stats it reads the bounce from guest address 908.)
      if (support::supportPinataAvatarTickFall(bud, bud->_timer.secs, kFallGravity, 1, &part->peakHeight, &part->peakPitch, &part->peakRoll, BudStats(bud)->damping, 0.0f, nullptr, 1, 1, 0) == kFallLanded) {
        _entityAvatarPinataBudInstSetMode(bud, kBudModeLanding);
      }
      break;
    case kBudModeGrown:  // grown on its locator: sprouting once the timer is out
      entityAvatarPinataBud_meUpdatePosRot(bud);
      if (TimerRunsOut(bud)) {
        _entityAvatarPinataBudInstSetMode(bud, kBudModeSprouting);
      }
      break;
    case kBudModeSprouting:  // on its locator: sprouted once the anim ends
      entityAvatarPinataBud_meUpdatePosRot(bud);
      if (avatar::avatarAnimIsStreamAtEnd(bud, 0) != 0) {
        _entityAvatarPinataBudInstSetMode(bud, kBudModeSprouted);
      }
      break;
    case kBudModeWobbling:  // "wobble" played once the timer is out
      if (IsRunning(part->timer) && CountDownTimer(bud)) {
        PlayAnim(bud, "wobble");
      }
      break;
    case kBudModeRotting:  // removed once the timer is out, the timer and fade duration set to 1
      if (TimerRunsOut(bud)) {
        part->fadeDuration = 1.0f;
        part->timer = 1.0f;
        _entityAvatarPinataBudInstSetMode(bud, kBudModeRemoved);
      }
      break;
    case kBudModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(bud, &part->squashEffect) != 0) {
        part->mode = part->prevMode;
        support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, support::kSquashModeStart);
        bud->_deflect.surfaceMask = 4;
      }
      break;
    case kBudModeEaten:
      support::supportPinataAvatarEatTick(bud, &part->eatData, part->foodSource);
      break;
    case kBudModeHarvested:
      support::supportPinataAvatarHarvestTick(bud, &part->harvestData);
      break;
    default:
      break;
  }
  if (FollowsWatermeter(part->mode)) {
    avatarInst_s* parent = part->attachedToAvatar;
    if (parent != nullptr) {
      bif::bifColourDispTickBasedOnWatermeter(part->colourDisp, entityAvatarPinataBudParentGetWatermeter(parent), entityAvatarPinataBudParentGetColourTarget(parent));
    }
  }
  pinataavatar::pinataavatarInstTick(bud);
}
DETIP_NATIVE(sub_8231F6C0, _entityAvatarPinataBudInstTick);

}  // namespace detip::native::entity
