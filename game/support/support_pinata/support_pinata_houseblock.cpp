// support_pinata_houseblock, native: the house blocks a pinata house is built from.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::support {

// supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(other): nonzero for the avatars a house block being placed may
// overlap, by their tag class: bif plants, fruit, seeds, seed holes and vegetables (5, 17, 28, 29 and 36), and produce
// (25) whose tag is not 719 or 723 to 725.
uint32_t supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(avatar::avatarInst_s* other) {
  switch (other->_pinata.tagClass) {
    case 5:
    case 17:
    case 28:
    case 29:
    case 36:
      return 1;
    case 25: {
      const int32_t tag = other->_pinata.tag;
      if (tag == 719) {
        return 0;
      }
      if (tag <= 722 || tag > 725) {
        return 1;
      }
      return 0;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8257E2E8, supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced);

}  // namespace detip::native::support
