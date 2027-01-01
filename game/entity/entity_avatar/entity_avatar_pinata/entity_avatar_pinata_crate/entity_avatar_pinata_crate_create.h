#pragma once

// entity_avatar_pinata_crate_create, native: the crate's create params (stage 1 entity_avatar_pinata_crate_create.h and
// the create messages' offsets): the live create's (920 bytes) and the digital object's versions 1 (600 bytes) and 2
// (624 bytes), which carry the stored objects' create params after their fixed part (a table of each one's offset from
// the params, then the params one after another, each recording its size at its +12). The create params are the
// guest's unpacked bytes: the pinata avatar's part and the generic part have no native layout here, so their bytes keep
// the guest's count, and the offsets in the table are byte offsets either way.

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::entity::crate {

// The live create's params (_entityAvatarPinataCrateNetSyncGetCreateParamsSize, 82328FC0, reports 920).
struct crateCreateParams_s {
  uint8_t pinataavatar[304];                       // +0x000 the pinata avatar's part
  support::supportPinataLabelReceived_s label;     // +0x130 the original owner's label
  uint32_t cash;                                   // +0x140
  uint32_t readOnlyCashLevel;                      // +0x144
  int32_t accessoryTag;                            // +0x148 create pack entry 0
  int32_t accessoryColour;                         // +0x14C create pack entry 1
  int32_t sceneId;                                 // +0x150 create pack entry 2
  int32_t tag;                                     // +0x154 create pack entry 3
  char16_t from[kCrateFromLength];                 // +0x158
  char16_t message[kCrateMessageLength];           // +0x178
  int32_t topTag;                                  // +0x378 the tag of the first stored unit
  uint32_t numOfObj;                               // +0x37C
  uint32_t maxObj;                                 // +0x380
  uint32_t properties;                             // +0x384
  int32_t mode;                                    // +0x388
  int32_t preferredMode;                           // +0x38C
  int32_t numWildcards;                            // +0x390 create pack entry 4
  int32_t surpriseType;                            // +0x394 create pack entry 5
};

// The generic part every digital object create's params start with (its id, version, size, class and params asset).
inline constexpr uint32_t kGenericParamsSize = 24;

// Version 1's params (_entityAvatarPinataCrateDOV1NetSyncGetCreateParamsSize, 82328220: 600 and the stored ones).
struct crateDOV1CreateParams_s {
  uint8_t generic[kGenericParamsSize];             // +0x000
  support::supportPinataLabelReceived_s label;     // +0x018
  uint32_t cash;                                   // +0x028 entry 1
  int32_t accessoryTag;                            // +0x02C entry 2
  int32_t accessoryColour;                         // +0x030 entry 3
  uint32_t count;                                  // +0x034 entry 0: the units in use
  char16_t from[kCrateFromLength];                 // +0x038
  char16_t message[kCrateMessageLength];           // +0x058
};

// Version 2's params (_entityAvatarPinataCrateDOV2NetSyncGetCreateParamsSize, 823287A0: 624 and the stored ones).
struct crateDOV2CreateParams_s {
  uint8_t generic[kGenericParamsSize];             // +0x000
  support::supportPinataLabelReceived_s label;     // +0x018
  uint32_t cash;                                   // +0x028 entry 1
  int32_t accessoryTag;                            // +0x02C entry 2
  int32_t accessoryColour;                         // +0x030 entry 3
  int32_t sceneId;                                 // +0x034 entry 4
  int32_t tag;                                     // +0x038 entry 5: the crate's tag
  uint32_t hasWildcards;                           // +0x03C entry 6
  int32_t surpriseType;                            // +0x040 entry 7
  uint32_t host;                                   // +0x044 entry 8
  uint32_t count;                                  // +0x048 entry 0: the units in use
  int32_t topTag;                                  // +0x04C entry 9: the storage group's tag
  char16_t from[kCrateFromLength];                 // +0x050
  char16_t message[kCrateMessageLength];           // +0x070
};

inline constexpr uint32_t kDOV1FixedSize = 600;
inline constexpr uint32_t kDOV2FixedSize = 624;

static_assert(sizeof(crateCreateParams_s) == 920 && offsetof(crateCreateParams_s, cash) == 320 && offsetof(crateCreateParams_s, topTag) == 888);
static_assert(sizeof(crateDOV1CreateParams_s) == kDOV1FixedSize && offsetof(crateDOV1CreateParams_s, from) == 56);
static_assert(sizeof(crateDOV2CreateParams_s) == kDOV2FixedSize && offsetof(crateDOV2CreateParams_s, count) == 72 && offsetof(crateDOV2CreateParams_s, from) == 80);

// The table of the stored params' offsets after a version's fixed part, and a stored params block by its entry.
inline uint32_t* StoredTable(obj::objNetSyncCreateParams_s* params, uint32_t fixed) {
  return reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(params) + fixed);
}

inline const uint32_t* StoredTable(const obj::objNetSyncCreateParams_s* params, uint32_t fixed) {
  return reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(params) + fixed);
}

inline obj::objNetSyncCreateParams_s* StoredParams(obj::objNetSyncCreateParams_s* params, uint32_t offset) {
  return reinterpret_cast<obj::objNetSyncCreateParams_s*>(reinterpret_cast<uint8_t*>(params) + offset);
}

inline const obj::objNetSyncCreateParams_s* StoredParams(const obj::objNetSyncCreateParams_s* params, uint32_t offset) {
  return reinterpret_cast<const obj::objNetSyncCreateParams_s*>(reinterpret_cast<const uint8_t*>(params) + offset);
}

// The word a stored params block is marked with when it is unpacked into a crate's params (its +28).
inline constexpr uint32_t kStoredUnpackedMark = 28;

// The stored objects' params read after the table: each one's offset recorded in the table, `unpack(buffer, offset,
// block)` reading it and its +28 marked; the blocks follow one another by their sizes.
template <typename Unpack>
void UnpackStoredParams(obj::objNetSyncCreateParams_s* params, uint32_t count, uint32_t fixed, Unpack unpack, const uint8_t* buffer, uint32_t* offset) {
  uint32_t* table = nullptr;
  uint32_t blockOffset = fixed;
  uint32_t tableBytes = 0;
  if (count != 0) {
    tableBytes = count << 2;
    table = StoredTable(params, fixed);
    blockOffset = tableBytes + fixed;
  }
  obj::objNetSyncCreateParams_s* block = StoredParams(params, tableBytes + fixed);
  for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
    *table = blockOffset;
    unpack(buffer, offset, block);
    const uint32_t size = block->size;
    SetParamsWord(block, kStoredUnpackedMark, 1u);
    block = StoredParams(block, size);
    ++table;
    blockOffset += size;
  }
}

// The size of crate create params: `fixed` bytes, the table of `count` offsets and the stored params it points at.
inline uint32_t ParamsSize(const obj::objNetSyncCreateParams_s* params, uint32_t fixed, int32_t count) {
  if (count == 0) {
    return fixed;
  }
  uint32_t size = static_cast<uint32_t>(count + static_cast<int32_t>(fixed / 4)) << 2;
  if (count <= 0) {
    return size;
  }
  const uint32_t* entry = StoredTable(params, fixed);
  do {
    const uint32_t offset = *entry;
    --count;
    ++entry;
    size += StoredParams(params, offset)->size;
  } while (count != 0);
  return size;
}

// The bits a crate's stored avatars add to a create message of net sync set `set`: per stored avatar its header
// (`headerBits`) and its update.
inline uint32_t StoredAvatarBits(const avatarInst_s* crate, uint32_t set, uint32_t headerBits) {
  const entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  uint32_t total = 0;
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    avatarInst_s* avatar = part->storage.units[i].target;
    if (avatar == nullptr) {
      continue;
    }
    uint32_t size = 0;
    obj::objInst_s* inst = avatar_support::AsObj(avatar);
    obj::objNetSyncGetUpdateSize(set, inst, inst->defId, &size);
    total = headerBits + size + total;
  }
  return total;
}

// A crate of `tag` made in the active scene at the crate start (the origin, no rotation), as the creates make one.
inline avatarInst_s* CreateCrate(int32_t tag) {
  static const ml::mlVec kPos{};    // 0x820EB760
  static const ml::mlRot_s kRot{};  // 0x8211A2EC
  return spawn::spawn_supportPinataCreateGeneral(app::appSceneGetActiveScene(), &kPos, &kRot, 1.0f, tag, 0.5f, 0u);
}

// The crate's name (its display refreshed) and message, then its cash and what it holds.
template <typename Params>
void TakeNamesAndCash(avatarInst_s* crate, const Params* params) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  libcmt::wcsncpy_s(part->from, kCrateFromLength, params->from, kCrateFromLength - 1);
  entityAvatarPinataCrate_meRefreshNameDisplay(crate);
  libcmt::wcsncpy_s(part->message, kCrateMessageLength, params->message, kCrateMessageLength - 1);
  entityAvatarPinataCrateInstSetCash(crate, params->cash);
  part->accessory.colour = params->accessoryColour;
  part->accessory.tag = params->accessoryTag;
}

// Each stored object's params added to the crate; `added(index)` runs after each.
template <typename Added>
void AddStored(avatarInst_s* crate, const obj::objNetSyncCreateParams_s* params, uint32_t count, uint32_t fixed, Added added) {
  const uint32_t* table = StoredTable(params, fixed);
  for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
    entityAvatarPinataCrateStorageAdd(crate, nullptr, StoredParams(params, table[i]), nullptr);
    added(static_cast<uint32_t>(i));
  }
}

}  // namespace detip::native::entity::crate
