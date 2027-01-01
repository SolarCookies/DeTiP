// avatar_callout_inst, native: an avatar's callout asset, opened and closed.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"

namespace detip::native::avatar {

// avatarCalloutInstSetCallout(callout, aid): the callout asset aid opened in place of the old one (closed); a null aid
// clears the asset id.
void avatarCalloutInstSetCallout(avatarCallout_s* callout, const uint8_t* aid) {
  if (callout->head != nullptr) {
    asset::assetManCloseData(callout->head);
    callout->head = nullptr;
  }
  if (aid == nullptr) {
    std::memset(callout->aid, 0, kAidSize);
    return;
  }
  callout->head = static_cast<db::dbCallout_CommonAndSize_s*>(asset::assetManOpen_821D1CD0(aid));
  if (callout->aid != aid) {
    std::memcpy(callout->aid, aid, kAidSize);
  }
}
DETIP_NATIVE(sub_821E0038, avatarCalloutInstSetCallout);

}  // namespace detip::native::avatar
