// support_pinata_callout, native: the callout (the speech and icon bubble over an avatar) each pinata avatar and actor
// registers from its juice's stats.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The game asset refs of the avatars' and the actors' default callouts (0x8213DAE4 and 0x8213DAF8).
constexpr const char* kDefaultAvatarCallout = "avatarcommoncallout";
constexpr const char* kDefaultActorCallout = "actorcommoncallout";

// The callout aid of an avatar's stats copied into aid, or false when the avatar has no juice or stats.
bool CopyCalloutAid(const avatar::avatarInst_s* avatar, uint8_t* aid) {
  const pinatajuice::pinatajuiceInst_s* juice = AvatarJuice(avatar);
  if (juice == nullptr) {
    return false;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  if (unit == nullptr) {
    return false;
  }
  const stats::statsCommon_s* stats = unit->common;
  if (stats == nullptr) {
    return false;
  }
  std::memcpy(aid, stats::statsCommonGetCalloutAid(stats), kAidBytes);
  return true;
}

bool IsZeroAid(const uint8_t* aid) {
  static constexpr uint8_t kZeroAid[kAidBytes] = {};
  return std::memcmp(aid, kZeroAid, kAidBytes) == 0;
}

}  // namespace

// supportPinataCallout_meRegisterAvatarCalloutAsset(avatar): the avatar's callout set from its stats, or the default
// avatar callout when the stats have none or name one that does not exist. 0 for an avatar without stats.
uint32_t supportPinataCallout_meRegisterAvatarCalloutAsset(avatar::avatarInst_s* avatar) {
  uint8_t aid[kAidBytes];
  if (!CopyCalloutAid(avatar, aid)) {
    return 0;
  }
  if (IsZeroAid(aid) || asset::assetDbExists(aid) == 0) {
    game::gameAssetRefGetAid(kDefaultAvatarCallout, aid);
  }
  avatar::avatarCalloutInstSetCallout(&avatar->_callout, aid);
  return 1;
}
DETIP_NATIVE(sub_82573560, supportPinataCallout_meRegisterAvatarCalloutAsset);

// supportPinataCallout_meRegisterActorCalloutAsset(actor): the actor's callout set from its stats, or the default
// actor callout when the stats have none. 0 for an actor without stats.
uint32_t supportPinataCallout_meRegisterActorCalloutAsset(avatar::avatarInst_s* actor) {
  uint8_t aid[kAidBytes];
  if (!CopyCalloutAid(actor, aid)) {
    return 0;
  }
  if (IsZeroAid(aid)) {
    game::gameAssetRefGetAid(kDefaultActorCallout, aid);
  }
  avatar::avatarCalloutInstSetCallout(&actor->_callout, aid);
  return 1;
}
DETIP_NATIVE(sub_82573658, supportPinataCallout_meRegisterActorCalloutAsset);

}  // namespace detip::native::support
