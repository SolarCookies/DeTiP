#pragma once

// avatar_netsync_support, native: what the avatar's net sync files share: the module's own net sync state (the scene
// records, the sync slots and the pack instances the avatar sets up), the message parameters, the app scene type of the
// avatar's scene (which scene the receiver puts it in) and the bit offset bookkeeping every pack function does.

#include <cstddef>
#include <cstdint>

#include "game/app/app_access.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/net/net_pack_init.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar::netsync {

using platform::online::netPackInst_s;

// The scene types the app's scene units can hold, and the one sent for an avatar whose scene is not on the stack.
inline constexpr uint32_t kSceneUnits = 5;
inline constexpr uint32_t kSceneTypeNone = 29;

// objNetSyncProperties_e: the avatar's position is sent in full (the receiver is not in the same garden).
inline constexpr uint32_t kNetSyncFullPosition = 0x200;

// The game ids a scene record waits for are 6 bytes each.
inline constexpr uint32_t kGameIdSize = 6;

// A net sync scene record (108 bytes on the guest; names proposed): a box joining the session, the game ids it still
// waits for and its timers.
struct avatarNetSyncScene_s {
  uint8_t memberKey;   // the joining member's key
  uint8_t sessionKey;  // the session it joins
  uint8_t unknown_02[2];
  uint32_t unknown_04;
  uint32_t unknown_08;
  float timer;  // the ids are not flushed while it runs
  float wait;   // once run out the wait is over whatever ids are missing
  uint32_t unknown_14;
  Ptr<ds::dsBitArray_s> bits;  // 129 bits
  uint32_t unknown_1C;
  ds::dsList2_s ids;  // of 6 byte gameIdComplete_s the box waits for
  Ptr<void> friendsList;  // a live friends list (liveFriendsListRelease)
  uint8_t unknown_38[52];
};

// The timers of a sync slot, the last eight per startup packet.
inline constexpr uint32_t kSyncSlotTimers = 138;
inline constexpr uint32_t kSyncSlotPackets = 130;

// A sync slot (556 bytes on the guest; names proposed): a joining box's timers before a piece or packet is sent again.
struct avatarNetSyncSlot_s {
  int32_t used;  // some timer is at zero
  float timers[kSyncSlotTimers];
};

inline constexpr uint32_t kSyncSlotCount = 4;

// The avatar net sync's own state: the guest's statics, natively one allocation built on first use. The scene
// records (the dsList2_s at 0x83DBE294) with the pack instance after them (+20), the four sync slots (0x83A59EC0) and
// the pack instances the data table sets up (0x83D28C68 to 0x83D28CC8).
struct avatarNetSyncWorkspace_s {
  ds::dsList2_s scenes;  // of avatarNetSyncScene_s
  netPackInst_s scenePack;
  avatarNetSyncSlot_s syncSlots[kSyncSlotCount];
  netPackInst_s destroyPack;          // 0x83D28C68: the destroy's explosion flag
  netPackInst_s dov1CreatePack;       // 0x83D28C78: scene type, position and rotation of a version 1 create
  netPackInst_s dov2CreatePack;       // 0x83D28C88: the rotation of a version 2 create
  netPackInst_s updatePositionPack;   // 0x83D28C98: a position
  netPackInst_s updatePositionsPack;  // 0x83D28CA8: three entries
  netPackInst_s updateYawPack;        // 0x83D28CB8: a yaw
  netPackInst_s updateStillPack;      // 0x83D28CC8: the still flag
};

// The workspace (native only: the guest's are statics).
avatarNetSyncWorkspace_s* avatarNetSyncGetWorkspace();

// The parameters each message is unpacked into (names proposed); the header before the avatar's fields is the obj
// module's.
struct avatarNetSyncCreateParams_s {
  obj::objNetSyncCreateParams_s common;
  uint32_t sceneType;
  mlVec position;
  mlRot_s rotation;
};

struct avatarNetSyncDestroyParams_s {
  uint8_t header[12];
  int32_t exploded;  // an explosion removed the avatar
};

struct avatarNetSyncDOV1CreateParams_s {
  uint8_t header[24];
  uint32_t sceneType;
  mlVec position;
  mlRot_s rotation;
};

struct avatarNetSyncDOV2CreateParams_s {
  uint8_t header[24];
  mlRot_s rotation;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets.
static_assert(sizeof(avatarNetSyncScene_s) == 108 && offsetof(avatarNetSyncScene_s, bits) == 24 && offsetof(avatarNetSyncScene_s, ids) == 32 && offsetof(avatarNetSyncScene_s, friendsList) == 52);
static_assert(sizeof(avatarNetSyncSlot_s) == 556 && offsetof(avatarNetSyncWorkspace_s, scenePack) == 20);
static_assert(offsetof(avatarNetSyncCreateParams_s, sceneType) == 28 && offsetof(avatarNetSyncCreateParams_s, rotation) == 44);
static_assert(offsetof(avatarNetSyncDOV1CreateParams_s, position) == 28 && offsetof(avatarNetSyncDOV1CreateParams_s, rotation) == 40);
#endif
static_assert(sizeof(avatarNetSyncDOV2CreateParams_s) == 36);

// The bits of a pack instance's first entry.
inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// The bit index of a pack instance's entry, from its first.
inline uint32_t EntryIndexInBits(const netPackInst_s* pack, uint32_t entry) {
  return pack->firstEntry[entry].indexInBits;
}

using net::InitPack;

// The app scene type of the scene on the stack that is `scene`, kSceneTypeNone when none is.
inline uint32_t SceneTypeOf(const app::appScene_s* scene) {
  if (scene != nullptr) {
    for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
      if (scene == app::appSceneWorkspaceGetUnitScene(unit)) {
        return static_cast<uint32_t>(app::appSceneWorkspaceGetUnitType(unit));
      }
    }
  }
  return kSceneTypeNone;
}

using app::appSceneGetSceneInState;

// The avatar of an obj instance the class slots are handed (its objInst_s comes first).
inline avatarInst_s* AsAvatar(obj::objInst_s* inst) {
  return reinterpret_cast<avatarInst_s*>(inst);
}

}  // namespace detip::native::avatar::netsync
