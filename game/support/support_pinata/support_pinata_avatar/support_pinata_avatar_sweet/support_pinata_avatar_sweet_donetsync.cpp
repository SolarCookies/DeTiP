// support_pinata_avatar_sweet_donetsync, native: the first version of a sweet's dynamic object net sync: the create
// message that carries a sweet's position, mode and state to the other box, and the sweet set up from it there.

#include <cstdint>

#include "core/native.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_support.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr uint32_t kFoodSourceSweet = 10;

}  // namespace

// _entityAvatarPinataProduceNetSyncGetCreateParamsSize(): the size of the first version's create params (312 bytes on
// the guest).
uint32_t _entityAvatarPinataProduceNetSyncGetCreateParamsSize() {
  return static_cast<uint32_t>(sizeof(supportPinataAvatarSweetDOV1CreateParams_s));
}
DETIP_NATIVE(sub_82352150, _entityAvatarPinataProduceNetSyncGetCreateParamsSize);

// supportPinataAvatarSweetDOV1NetSyncPackCreate(avatar, sweet, buffer, bit): the sweet's position (its three floats
// from the timer on), mode, previous mode and next wanted mode packed at *bit, which moves on; a picked up sweet adds
// the cursor carrying it.
void supportPinataAvatarSweetDOV1NetSyncPackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint8_t* buffer, uint32_t* bit) {
  live::netPackInst_s* pack = net::netPackGetPinataSweetDOV1Pack();
  net::netPackInstCompressTo(pack, buffer, &sweet->timer, 0, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->healthyTime, 1, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->rottingTime, 2, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->mode, 3, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->prevMode, 4, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->nextWantedMode, 5, *bit);
  *bit += PackBits(pack);
  if (sweet->mode == kSweetModePickedUp) {
    net::netPackDOV1PinataCompressCarryingCursor(avatar, buffer, bit);
  }
}
DETIP_NATIVE(sub_82569418, supportPinataAvatarSweetDOV1NetSyncPackCreate);

// supportPinataAvatarSweetDOV1NetSyncUnpackCreate(avatar, params, buffer, bit): the create message read into params
// (the session key cleared to -2 first, read only for a picked up sweet), *bit moved on past it.
void supportPinataAvatarSweetDOV1NetSyncUnpackCreate([[maybe_unused]] avatar::avatarInst_s* avatar, supportPinataAvatarSweetDOV1CreateParams_s* params, const uint8_t* buffer, uint32_t* bit) {
  live::netPackInst_s* pack = net::netPackGetPinataSweetDOV1Pack();
  params->sessionKey = 0xFE;
  net::netPackInstCompressFrom(pack, buffer, &params->pos.x, 0, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->pos.y, 1, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->pos.z, 2, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->mode, 3, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->prevMode, 4, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->nextWantedMode, 5, *bit);
  const uint32_t next = *bit + PackBits(pack);
  *bit = next;
  if (params->mode == kSweetModePickedUp) {
    const uint32_t read = net::netPackCommonCompressSessionKeyFrom(buffer, &params->sessionKey, next);
    *bit += read;
  }
}
DETIP_NATIVE(sub_82569500, supportPinataAvatarSweetDOV1NetSyncUnpackCreate);

// supportPinataAvatarSweetDOV1NetSyncCreateExecute(avatar, sweet, params): the sweet set up from its create params: a
// food source in the active scene when it has none yet, its mode, position and modes.
void supportPinataAvatarSweetDOV1NetSyncCreateExecute(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetDOV1CreateParams_s* params) {
  if (sweet->foodSource == nullptr) {
    app::appScene_s* scene = ActiveScene();
    sweet->foodSource = scene::scenePinataFoodSourceInsert(&PinataOf(scene)->foodSource, avatar, avatar, nullptr, kFoodSourceSweet, 1);
  }
  supportPinataAvatarSweetSetMode(avatar, sweet, params->mode);
  sweet->timer = params->pos.x;
  sweet->healthyTime = params->pos.y;
  sweet->rottingTime = params->pos.z;
  sweet->prevMode = params->prevMode;
  sweet->wantedMode = params->mode;
  sweet->nextWantedMode = params->nextWantedMode;
}
DETIP_NATIVE(sub_825695F8, supportPinataAvatarSweetDOV1NetSyncCreateExecute);

}  // namespace detip::native::support
