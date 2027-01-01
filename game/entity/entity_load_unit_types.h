#pragma once

// entity, native: the bundles' load unit as the guest's structures hold it in place. The guest keeps 472 bytes for it;
// the native unit is smaller in 32 bit pointer mode, so the guest's room is kept around it and the structures that
// hold one keep their guest layout. The one home of kGuestLoadUnitSize for the pinata avatar, the strategies and the
// scene controllers (the dastardos, title garden and others).

#include <cstdint>

#include "game/asset/asset_types.h"

namespace detip::native::entity {

inline constexpr uint32_t kGuestLoadUnitSize = 472;

union entityLoadUnit_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kGuestLoadUnitSize];
};

}  // namespace detip::native::entity
