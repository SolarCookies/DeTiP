// support_pinata_avatar_harvest, native: an avatar being harvested (a produce item shaken loose from its plant): its
// start, its messages, its tick (the shake, the move off the locator, the time before it goes), its modes and its
// serialiser.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kRemoveTime = 30.0f;  // 0x820E74F4

// The abilities a harvested avatar loses.
constexpr uint32_t kAbilityThree = 3;
constexpr uint32_t kAbilityFour = 4;

// The messages the harvest handler answers: removed (345), still being harvested (346), its value asked for (347) and
// cleared (487).
constexpr uint32_t kMsgRemove = 345;
constexpr uint32_t kMsgIsBeingHarvested = 346;
constexpr uint32_t kMsgTakeValue = 347;
constexpr uint32_t kMsgClear = 487;

// The tag classes the harvest takes (the table at 0x820E6514).
constexpr int32_t kHarvestClasses[] = {17, 16, 25, 28, 36};

// What 347 carries: where the value goes, null for nowhere.
struct MsgValuePtr_s {
  obj::objMsg_s head;
  Ptr<int32_t> value;
};

// A timer stepped down by the avatar's tick, held at 0 (fsel on its negation). True when it has just run out.
bool StepTimer(float* timer, const avatar::avatarInst_s* avatar) {
  return CountDown(timer, avatar->_timer.secs);
}

void AbilityOff(avatar::avatarInst_s* avatar, uint32_t ability) {
  supportPinataMsg_Send_AbilityModify(avatar, ability, 0);
}

}  // namespace

// supportPinataAvatarHarvestInit(avatar, plant, harvest, locator): the harvest started: the wobble copied from its
// asset (named in the harvest), its shake timer set and its position taken, the move starting at the plant's locator
// (the plant's origin when it has no such locator), the avatar's abilities 3 and 4 off and 30 seconds before it goes.
void supportPinataAvatarHarvestInit(avatar::avatarInst_s* avatar, avatar::avatarInst_s* plant, supportPinataAvatarHarvest_s* harvest, uint32_t locator) {
  const auto* wobble = static_cast<const supportPinataAvatarPosWobble_s*>(asset::assetManOpen(harvest->wobbleAsset));
  harvest->wobbleData = *wobble;
  harvest->wobbleData.wobbleTimer = harvest->wobbleData.duration;
  avatar::avatarPosGet(avatar, &harvest->wobbleData.originalWp);
  asset::assetManCloseData(wobble);
  const db::dbLocatorUnit_s* unit = FindLocator(plant->_model.model.get(), locator);
  avatar::avatarMtxBuild(plant);
  const ml::mlMtx44 mtx = plant->_mtx.basis;
  db::dbLocatorGetPosition(unit, &mtx, ModelPose(plant), &harvest->moveData.targetWp);
  harvest->mode = kHarvestModeShaking;
  AbilityOff(avatar, kAbilityThree);
  AbilityOff(avatar, kAbilityFour);
  harvest->failTimer = kRemoveTime;
}
DETIP_NATIVE(sub_82563960, supportPinataAvatarHarvestInit);

// supportPinataAvatarHarvestMessageHandler(avatar, harvest, msg): the harvest messages: removed (345), whether it is
// still being harvested (346), its value asked for and then removed (347), cleared (487).
void supportPinataAvatarHarvestMessageHandler(avatar::avatarInst_s* avatar, supportPinataAvatarHarvest_s* harvest, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgRemove:
      scene::sceneAvatarRemoveInstX(avatar);
      return;
    case kMsgIsBeingHarvested:
      if (harvest->mode == kHarvestModeShaking || harvest->mode == kHarvestModeMoving) {
        reinterpret_cast<MsgWord_s*>(msg)->value = 1;
      }
      return;
    case kMsgTakeValue: {
      MsgValuePtr_s* take = reinterpret_cast<MsgValuePtr_s*>(msg);
      if (take->value != nullptr) {
        const int32_t value = supportPinataMsg_Send_CalculateValue(avatar, 0, 1);
        *take->value = value;
      }
      scene::sceneAvatarRemoveInstX(avatar);
      return;
    }
    case kMsgClear:
      reinterpret_cast<MsgWord_s*>(msg)->value = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82563AB8, supportPinataAvatarHarvestMessageHandler);

// supportPinataAvatarHarvestTick(avatar, harvest): the shake runs until its timer runs out (then the avatar moves off
// the plant), the move until the avatar stops (then it has landed), and the avatar goes from the scene when its time is
// up, unless it is already going.
void supportPinataAvatarHarvestTick(avatar::avatarInst_s* avatar, supportPinataAvatarHarvest_s* harvest) {
  const int32_t mode = harvest->mode;
  if (mode == kHarvestModeShaking) {
    if (HasBits(harvest->wobbleData.wobbleTimer) && StepTimer(&harvest->wobbleData.wobbleTimer, avatar)) {
      supportPinataAvatarHarvest_meSetMode(avatar, harvest, kHarvestModeMoving);
    } else {
      meShakeThatAss(avatar, &harvest->wobbleData);
    }
  } else if (mode == kHarvestModeMoving) {
    if (supportPinataAvatarPosIsMoving(avatar, &harvest->moveData) == 0) {
      harvest->mode = kHarvestModeLanded;
    }
  }
  bool remove = false;
  if (HasBits(harvest->failTimer)) {
    remove = StepTimer(&harvest->failTimer, avatar);
  }
  if (!remove) {
    if (harvest->failTimer > 0.0f) {
      return;
    }
  }
  if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr.get(), avatar);
    scene::meRemoveInst(avatar);
  }
}
DETIP_NATIVE(sub_82563DA8, supportPinataAvatarHarvestTick);

// meCanHarvestAvatar(gardenOwner, avatar) (name proposed): whether the avatar can be harvested and picked up: its class
// must be one of the harvest table's with the garden's synced effect for it not active, its tag not 699 nor 719 to 725,
// and its value above 0; then whatever supportPinataPickUpCanBePickedUp says.
uint32_t meCanHarvestAvatar(avatar::avatarInst_s* gardenOwner, avatar::avatarInst_s* avatar) {
  garden::gardenMain_s* garden = JuiceOf(gardenOwner)->garden.get();
  const int32_t tag = avatar->_pinata.tag;
  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  bool listed = false;
  for (const int32_t harvestClass : kHarvestClasses) {
    if (tagClass == harvestClass) {
      listed = true;
      break;
    }
  }
  if (!listed) {
    return 0;
  }
  if (garden::gardenGlobalEffectsIsSyncedEffectActive(garden, tagClass) != 0) {
    return 0;
  }
  if (tag == 699 || (tag > 718 && tag <= 725)) {
    return 0;
  }
  if (supportPinataMsg_Send_CalculateValue(avatar, 0, 1) <= 0) {
    return 0;
  }
  return supportPinataPickUpCanBePickedUp(avatar);
}
DETIP_NATIVE(sub_82563EC0, meCanHarvestAvatar);

// supportPinataAvatarHarvest_meSetMode(avatar, harvest, mode): the mode set; shaking takes abilities 3 and 4 off, moving
// keeps the offset from the avatar to the move's start, its length and the avatar's scale.
void supportPinataAvatarHarvest_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarHarvest_s* harvest, int32_t mode) {
  harvest->mode = mode;
  if (mode == kHarvestModeShaking) {
    AbilityOff(avatar, kAbilityThree);
    AbilityOff(avatar, kAbilityFour);
    return;
  }
  if (mode != kHarvestModeMoving) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  supportPinataAvatarPosMove_s& move = harvest->moveData;
  const ml::mlVec delta = move.targetWp - pos;
  move.dir = delta;
  move.originalDist = Length(delta);
  move.originalScale = avatar->scale.z;
}
DETIP_NATIVE(sub_82563F78, supportPinataAvatarHarvest_meSetMode);

// supportPinataAvatarHarvest_Serialise(stream, harvest): the wobble, the move, the mode (its result not kept) and the
// time left.
int32_t supportPinataAvatarHarvest_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarHarvest_s* harvest) {
  constexpr uint32_t kNodeWobble = static_cast<uint32_t>(-19458);
  constexpr uint32_t kNodeMove = static_cast<uint32_t>(-19459);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarHarvest_s));
  serialise::RWStructure(stream, &harvest->wobbleData, "wobbleData", kNodeWobble, 1, &supportPinataAvatarPosWobble_Serialise);
  serialise::RWStructure(stream, &harvest->moveData, "moveData", kNodeMove, 1, &supportPinataAvatarPosMove_Serialise);
  serialise::RWIntLeaveSuccess(stream, &harvest->mode, "mode");
  serialise::RWFloat(stream, &harvest->failTimer, "failTimer");
  return 1;
}
DETIP_NATIVE(sub_82564058, supportPinataAvatarHarvest_Serialise);

}  // namespace detip::native::support
