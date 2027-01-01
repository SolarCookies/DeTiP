#pragma once

// entity_avatar_pinata_crate, native (stage 2): the crate's structures (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate, whose files reach them by offset). A crate
// is 6384 bytes on the guest (entityAvatarPinataCrate_meGetSize, 8232C2F0), its parameters 616: a pinata avatar, then
// the crate's own part (entityAvatarPinataCrateInst_s, guest +0xEC0 on), found with CrateOf. The crate has no
// parameters of its own.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments,
// unknown_NN padding for what is not pinned yet; the names are the ones entityAvatarPinataCrateInst_Serialise saves the
// fields under. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataactor/pinataactor_types_pending.h"

namespace detip::native::entity {

// entityAvatarPinataCrateStorageUnit_s (32 bytes, entityAvatarPinataCrateStorageUnit_Serialise 8232EEC0): one stored
// avatar, or the create params to make it from (a digital object's params block, its size at the block's +12).
struct entityAvatarPinataCrateStorageUnit_s {
  Ptr<avatar::avatarInst_s> target;            // +0x00 "target", null while only the params are held
  uint32_t paramsSize;                         // +0x04 "paramsSize"
  Ptr<obj::objNetSyncCreateParams_s> params;   // +0x08 "params", glMemAlloc'd
  uint32_t validTarget;                        // +0x0C "validTarget": the avatar was made here or packed (hidden from the send)
  float timer;                                 // +0x10 "timer": the hide's wait
  int32_t mode;                                // +0x14 "mode": the hide's step, 0 to 4
  uint32_t disintegrated;                      // +0x18 "disintegrated": the hide effect ended
  int32_t verifyIndex;                         // +0x1C the index of its name in the crate's string verify, -1 for none
};

// entityAvatarPinataCrateStorage_s (20 bytes, entityAvatarPinataCrateStorage_Serialise 8232F150): what the crate holds:
// the storage group (an animal's base tag, 1 for none) and variant (46 for none), the units in use and the units.
struct entityAvatarPinataCrateStorage_s {
  int32_t storedTag;                                  // +0x00 "storedTag": the group, held while properties bit 0 is set
  int32_t storedTagClass;                             // +0x04 "storedTagClass": the variant, held while properties bit 5 is set
  uint32_t numOfObj;                                  // +0x08 "numOfObj": units in use
  uint32_t maxObj;                                    // +0x0C "maxObj": units
  Ptr<entityAvatarPinataCrateStorageUnit_s> units;    // +0x10 "storageUnit", maxObj of them, glMemAlloc'd
};

// The surprise's load units, each held in the guest's 472 bytes.
inline constexpr uint32_t kCrateSurpriseUnits = 4;

// entityAvatarPinataCrateSurprise_s (1912 bytes, "surprise"): what a surprise crate opens into: its kind (1 coins, 2
// calm, 3 anger; also the unpack state the create messages carry), the four tags it loads and their load units.
struct entityAvatarPinataCrateSurprise_s {
  uint32_t unknown_00;                                                  // +0x00
  int32_t surpriseType;                                                 // +0x04 "surpriseType"
  pinataavatar::pinataavatarLoadUnit_u loadUnits[kCrateSurpriseUnits];  // +0x08
  int32_t tags[kCrateSurpriseUnits];                                    // +0x768 the tag each unit loads, 1 for none
};

// The bytes of the crate's sender name and message (wide characters).
inline constexpr uint32_t kCrateFromLength = 16;
inline constexpr uint32_t kCrateMessageLength = 256;

// entityAvatarPinataCrateInst_s: the crate's own fields, guest +0xEC0 to +0x18F0.
struct entityAvatarPinataCrateInst_s {
  int32_t mode;                                              // +0xEC0 "mode" (kCrateMode*)
  int32_t preferredMode;                                     // +0xEC4 "preferredMode": the mode the guide lets it go on to
  uint32_t properties;                                       // +0xEC8 "properties" (kCrateProperty*)
  uint32_t destroyWhenComplete;                              // +0xECC "destroyWhenComplete"
  uint32_t destroyContentsWhenComplete;                      // +0xED0 "destroyContentsWhenComplete": its avatars leave the scene with it
  uint32_t cash;                                             // +0xED4 "cash"
  uint32_t readOnlyCashLevel;                                // +0xED8 "readOnlyCashLevel": the host keeps the lowest cash
  pinataactor::pinataactorAccessoryTypeInTransit_s accessory;  // +0xEDC "accessory": what it holds, 2148 (coins) or 1 for avatars
  entityAvatarPinataCrateStorage_s storage;                  // +0xEE4 "storage"
  int32_t sceneId;                                           // +0xEF8 "sceneId"
  int32_t tag;                                               // +0xEFC "tag"
  int32_t numWildcards;                                      // +0xF00 "numWildcards": its special avatars; above 0 it cannot be sent on
  uint8_t unknown_F04[4];                                    // +0xF04
  uint64_t fromId;                                           // +0xF08 "fromId"
  char16_t from[kCrateFromLength];                           // +0xF10 "from": the sender's gamertag
  char16_t message[kCrateMessageLength];                     // +0xF30 "buffer"
  live::liveSupportStringVerify_s verify;                    // +0x1130 the message and names sent to Live's string verify
  uint8_t unknown_116C[4];                                   // +0x116C
  entityAvatarPinataCrateSurprise_s surprise;                // +0x1170 "surprise"
  uint32_t verifyTask;                                       // +0x18E8 the string verify's task, 0 when none runs
  uint8_t unknown_18EC[4];                                   // +0x18EC
};

// entityAvatarPinataCrateInst_s.mode (names proposed): received (1), ready to send (2), its message being written (3),
// sending (4), closing (5), disappearing (6), freed (7) and opening a surprise (8).
inline constexpr int32_t kCrateModeNone = 0;
inline constexpr int32_t kCrateModeReceived = 1;
inline constexpr int32_t kCrateModeReady = 2;
inline constexpr int32_t kCrateModeMessage = 3;
inline constexpr int32_t kCrateModeSending = 4;
inline constexpr int32_t kCrateModeClosing = 5;
inline constexpr int32_t kCrateModeDisappearing = 6;
inline constexpr int32_t kCrateModeFreed = 7;
inline constexpr int32_t kCrateModeSurprise = 8;

// entityAvatarPinataCrateInst_s.properties: it holds one storage group (bit 0), it can only be used on the host (bit
// 3, also "received"), it is ready (bit 4), it holds one variant (bit 5), its animals are hidden as it is sent (bit 6).
inline constexpr uint32_t kCratePropertyGroup = 0x1;
inline constexpr uint32_t kCratePropertyHostOnly = 0x8;
inline constexpr uint32_t kCratePropertyReady = 0x10;
inline constexpr uint32_t kCratePropertyNamed = 0x18;
inline constexpr uint32_t kCratePropertyVariant = 0x20;
inline constexpr uint32_t kCratePropertyHideAnimals = 0x40;

// A crate's own part of an avatar.
inline entityAvatarPinataCrateInst_s* CrateOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataCrateInst_s>(avatar);
}

inline const entityAvatarPinataCrateInst_s* CrateOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataCrateInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataCrateStorageUnit_s) == 32 && sizeof(entityAvatarPinataCrateStorage_s) == 20);
static_assert(sizeof(entityAvatarPinataCrateSurprise_s) == 1912 && offsetof(entityAvatarPinataCrateSurprise_s, tags) == 6360 - 4464);
static_assert(sizeof(entityAvatarPinataCrateInst_s) == 6384 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCrateInst_s, accessory) == 3804 - 0xEC0 && offsetof(entityAvatarPinataCrateInst_s, storage) == 3812 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCrateInst_s, numWildcards) == 3840 - 0xEC0 && offsetof(entityAvatarPinataCrateInst_s, fromId) == 3848 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCrateInst_s, from) == 3856 - 0xEC0 && offsetof(entityAvatarPinataCrateInst_s, message) == 3888 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCrateInst_s, verify) == 4400 - 0xEC0 && offsetof(entityAvatarPinataCrateInst_s, surprise) == 4464 - 0xEC0);
static_assert(offsetof(entityAvatarPinataCrateInst_s, verifyTask) == 6376 - 0xEC0);
#endif

}  // namespace detip::native::entity
