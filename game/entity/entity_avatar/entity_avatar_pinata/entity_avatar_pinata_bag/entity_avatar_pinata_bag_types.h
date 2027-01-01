#pragma once

// entity_avatar_pinata_bag, native (stage 2): the bag the player places seeds, plants and other shop items from (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag.cpp). A bag is 4416 bytes on the guest, its
// parameters 768 (entityAvatarPinataBag_meGetSize, 82304F90): a pinata avatar, then the bag's own part
// (entityAvatarPinataBagInst_s, guest +0xEC0 on), found with BagOf.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor), an avatar

}  // namespace detip::native::cursor

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::entity {

// A bag item (24 bytes on the guest, a block of the bag's item list): its tag and class, the fertiliser's colour
// displacement target and model flag bits, its image once loaded, and the image's asset id while it loads (0 after).
struct entityAvatarPinataBagItem_s {
  int32_t tag;               // +0x00
  int32_t tagClass;          // +0x04
  uint8_t colour;            // +0x08
  uint8_t colourBits;        // +0x09
  uint8_t unknown_0A[2];     // +0x0A
  Ptr<void> texture;         // +0x0C the image's data
  uint8_t pending[avatar::kAidSize];  // +0x10
};

// entityAvatarPinataBagInst_s: the bag's own fields, guest +0xEC0 to +0x1140.
struct entityAvatarPinataBagInst_s {
  int32_t mode;                                    // +0xEC0 kBagMode*
  int32_t shop;                                    // +0xEC4 the shop the bag comes from (41 leaves some tags out)
  int32_t kind;                                    // +0xEC8 the tag class it holds, 14 fertiliser, 46 a tag group
  uint8_t unknown_ECC[4];                          // +0xECC
  uint8_t tagGroup[avatar::kAidSize];              // +0xED0 the tag group a kind 46 bag holds
  uint8_t fx[avatar::kAidSize];                    // +0xED8 the placing effect
  ml::mlVec targetPos;                             // +0xEE0
  ml::mlRot_s targetRot;                           // +0xEEC
  Ptr<cursor::cursorInst_s> owner;                 // +0xEF8 the cursor that places from it
  int32_t ownerRemote;                             // +0xEFC the owner's remote word
  uint32_t display;                                // +0xF00 the BagDisplay's XUI handle, -1 for none
  float displayHeight;                             // +0xF04 the display's height over the target
  uint32_t ownerCounted;                           // +0xF08 the owner counts this bag
  float animSpeed;                                 // +0xF0C
  Ptr<void> texture;                               // +0xF10 the bag's own texture
  Ptr<gl::glModelTexOverride_s> texOverride;       // +0xF14
  int32_t bundleTag;                               // +0xF18 the tag whose bundles are loaded, 1 for none
  Ptr<avatar::avatarInst_s> hidden;                // +0xF1C the avatar shown where the item goes
  pinataavatar::pinataavatarLoadUnit_u loadUnit;   // +0xF20 the bundles it loaded
  Ptr<entityAvatarPinataBagItem_s> currentItem;    // +0x10F8 the item shown on the bag
  uint32_t fromShop;                               // +0x10FC
  uint32_t trapBait;                               // +0x1100
  uint32_t poured;                                 // +0x1104 the pour placed its item
  ds::dsList2_s items;                             // +0x1108 entityAvatarPinataBagItem_s
  ds::dsList2_s markers;                           // +0x111C the avatars the cursor marker tints (Ptr<avatarInst_s>)
  float fertiliseRadius;                           // +0x1130
  float placeTimer;                                // +0x1134 a client's wait for the host's answer
  uint32_t placeReason;                            // +0x1138 the reason kept while it waits
  uint8_t unknown_113C[4];                         // +0x113C
};

// entityAvatarPinataBagInst_s.mode.
inline constexpr int32_t kBagModeIdle = 1;
inline constexpr int32_t kBagModeAsked = 2;    // becomes pouring for a bag that is not fertiliser
inline constexpr int32_t kBagModePouring = 3;
inline constexpr int32_t kBagModeDone = 4;     // becomes idle for a bag that is not fertiliser

// The bags by number (entityAvatarPinataBagInst_s.shop, and the level the bag tool is asked for at): the game's three,
// and native only the two the More Bags setting adds (docs/native_bags.md). An added bag is the bait bag's avatar, whose
// button places an item and no more, holding the unlocked items of the shop classes AddedBagClasses gives for it.
inline constexpr int32_t kBagSeeds = 39;
inline constexpr int32_t kBagFertiliser = 40;
inline constexpr int32_t kBagBait = 41;
inline constexpr int32_t kBagCandy = 42;
inline constexpr int32_t kBagProduce = 43;

inline constexpr bool IsAddedBag(int32_t bag) {
  return bag == kBagCandy || bag == kBagProduce;
}

// The characters of the bag's texture name in its params.
inline constexpr uint32_t kBagTextureNameSize = 128;

// entityAvatarPinataBagParams_s: the bag's own parameters, guest +0x268 to +0x300.
struct entityAvatarPinataBagParams_s {
  float displayHeight;                    // +0x268
  float fertiliseRadius;                  // +0x26C
  float animSpeed;                        // +0x270
  uint8_t unknown_274[4];                 // +0x274
  uint8_t fx[avatar::kAidSize];           // +0x278
  char texture[kBagTextureNameSize];      // +0x280 an aid_ asset name
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataBagItem_s) == 24);
static_assert(sizeof(entityAvatarPinataBagInst_s) == 4416 - 0xEC0 && sizeof(entityAvatarPinataBagParams_s) == 768 - 0x268);
static_assert(offsetof(entityAvatarPinataBagInst_s, owner) == 3832 - 0xEC0 && offsetof(entityAvatarPinataBagInst_s, loadUnit) == 3872 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBagInst_s, currentItem) == 4344 - 0xEC0 && offsetof(entityAvatarPinataBagInst_s, items) == 4360 - 0xEC0);
static_assert(offsetof(entityAvatarPinataBagInst_s, markers) == 4380 - 0xEC0 && offsetof(entityAvatarPinataBagInst_s, placeReason) == 4408 - 0xEC0);
#endif

// The bag's own part of an avatar and of its parameters.
inline entityAvatarPinataBagInst_s* BagOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBagInst_s>(avatar);
}

inline const entityAvatarPinataBagParams_s* BagParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataBagParams_s>(params);
}

}  // namespace detip::native::entity
