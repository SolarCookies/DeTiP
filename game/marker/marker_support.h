#pragma once

// marker, native: what the markers that make objects share: the inlined assetId_s test and copy, and flagging a new
// object for network sync.

#include <cstdint>
#include <cstring>

#include "game/asset/asset_aid.h"
#include "game/marker/marker_pending.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj.h"

namespace detip::native::marker {

// Whether an assetId_s is set (its 64 bits nonzero).
inline bool AidSet(const uint8_t* aid) {
  uint64_t value;
  std::memcpy(&value, aid, sizeof(value));
  return value != 0;
}

using asset::CopyAid;

// An avatar as the object it is: its instance starts with its objInst_s.
inline obj::objInst_s* AsObjInst(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<obj::objInst_s*>(avatar);
}

// A new object made from a marker that asks to be created locally in a network game: flagged to always sync, and its
// sync state set.
inline void FlagNetSync(const marker_Common_Structure_s* marker, obj::objInst_s* inst) {
  if (inst == nullptr || marker->createLocalInNetGame == 0) {
    return;
  }
  inst->_netsync.properties |= obj::kNetSyncAlwaysSync;
  inst->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(inst);
}

}  // namespace detip::native::marker
