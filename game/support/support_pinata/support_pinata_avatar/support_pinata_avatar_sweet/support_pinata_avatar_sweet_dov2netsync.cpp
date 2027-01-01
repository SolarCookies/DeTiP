// support_pinata_avatar_sweet_dov2netsync, native: the second version of a sweet's dynamic object net sync: the create
// message with the sweet's position, mode and state (and the colour of the coloured sweets), and the sweet set up from
// it.

#include <cstdint>

#include "core/native.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/sweet_tags.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr uint32_t kFoodSourceSweet = 10;

}  // namespace

// supportPinataAvatarSweetDOV2NetSyncPackCreate(avatar, sweet, buffer, bit): the sweet's position (its three floats
// from the timer on), mode and modes packed at *bit, which moves on; a coloured sweet adds its colour (its golf par
// byte) through the pinata pack at +464.
void supportPinataAvatarSweetDOV2NetSyncPackCreate([[maybe_unused]] avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint8_t* buffer, uint32_t* bit) {
  live::netPackInst_s* pack = net::netPackGetPinataSweetDOV2Pack();
  net::netPackInstCompressTo(pack, buffer, &sweet->timer, 0, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->healthyTime, 1, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->rottingTime, 2, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->mode, 3, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->prevMode, 4, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->nextWantedMode, 5, *bit);
  const uint32_t next = *bit + PackBits(pack);
  *bit = next;
  if (!tags::IsGolfSweet(sweet->avatar->_pinata.tag)) {
    return;
  }
  live::netPackInst_s* colourPack = net::netPackGetPinataRequirementsPack();
  const uint32_t colour = sweet->golfPar;
  net::netPackInstCompressTo(colourPack, buffer, &colour, 0, next);
  *bit += PackBits(colourPack);
}
DETIP_NATIVE(sub_825696C0, supportPinataAvatarSweetDOV2NetSyncPackCreate);

// supportPinataAvatarSweetDOV2NetSyncUnpackCreate(avatar, params, buffer, bit): the create message read into params,
// the colour too for a coloured sweet's tag, *bit moved on past it.
void supportPinataAvatarSweetDOV2NetSyncUnpackCreate([[maybe_unused]] avatar::avatarInst_s* avatar, supportPinataAvatarSweetDOV2CreateParams_s* params, const uint8_t* buffer, uint32_t* bit) {
  live::netPackInst_s* pack = net::netPackGetPinataSweetDOV2Pack();
  net::netPackInstCompressFrom(pack, buffer, &params->pos.x, 0, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->pos.y, 1, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->pos.z, 2, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->mode, 3, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->prevMode, 4, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->nextWantedMode, 5, *bit);
  const uint32_t next = *bit + PackBits(pack);
  *bit = next;
  if (!tags::IsGolfSweet(params->tag)) {
    return;
  }
  live::netPackInst_s* colourPack = net::netPackGetPinataRequirementsPack();
  net::netPackInstCompressFrom(colourPack, buffer, &params->colour, 0, next);
  *bit += PackBits(colourPack);
}
DETIP_NATIVE(sub_825697D0, supportPinataAvatarSweetDOV2NetSyncUnpackCreate);

// supportPinataAvatarSweetDOV2NetSyncCreateExecute(avatar, sweet, params): the sweet set up from its create params: a
// food source in the active scene when it has none yet, its mode, position, modes and colour, the colour applied.
void supportPinataAvatarSweetDOV2NetSyncCreateExecute(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetDOV2CreateParams_s* params) {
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
  sweet->golfPar = static_cast<uint8_t>(params->colour);
  supportPinataAvatarSweetApplyColour(sweet->avatar, sweet);
}
DETIP_NATIVE(sub_825698D0, supportPinataAvatarSweetDOV2NetSyncCreateExecute);

}  // namespace detip::native::support
