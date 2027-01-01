#pragma once

// scene, native: the pinata food source and search area's structures (scene_pinata_foodsource.cpp,
// scene_pinata_foodsource/, scene_pinata_search.cpp, scene_pinata_search/): what the garden's animals eat and drink,
// and the searches for actors, items and groups.
//
// The search parameter blocks (scenePinataFoodSourceSearch_s, scenePinataSearchClose_s) live on their searches' stacks
// and point at other locals, so they hold plain pointers: a Ptr would have to point into the 32 bit arena. They keep
// the guest's field order, not its size.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_partition_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement's first entry (game/requirements)

}  // namespace detip::native::requirements

namespace detip::native::scene {

// scenePinataFoodSourceWorkspace_s: the pinata game's food sources (sceneMainPinataWorkspace_s +0x87C, 100 bytes): the
// scene and the two page lists of sources, the second for type 9 (the drinks). Blocks of both are
// scenePinataFoodSource_s.
struct scenePinataFoodSourceWorkspace_s {
  Ptr<app::appScene_s> scene;      // +0x00
  ds::dsPageList_s list;           // +0x04
  ds::dsPageList_s specialList;    // +0x34 the type 9 sources
};

// scenePinataFoodSource_s: one food or drink source (104 bytes, a block of one of the workspace's page lists). The
// names are those its serialiser saves. flags packs the type and the reference count with the state bits below; the
// partition entry files the source in the scene's partition, its cylinder's base being where the source is.
struct scenePinataFoodSource_s {
  Ptr<scenePinataFoodSourceWorkspace_s> manager;  // +0x00 also the page list block's in use word
  Ptr<avatar::avatarInst_s> owner;                // +0x04 ownerObject: what the source feeds, told when it is eaten
  Ptr<avatar::avatarInst_s> avatar;               // +0x08 onAvatar: where the source is
  Ptr<avatar::avatarInst_s> claimedBy;            // +0x0C who eats it
  uint32_t flags;                                 // +0x10 kFoodSource...
  uint8_t unknown_14[4];                          // +0x14
  scenePartitionInst_s partition;                 // +0x18 its cylinder at +0x1C, occupied cubes at +0x3C and +0x48
};

// The flags of a food source: the type in the top four bits, the reference count in the five below, then single bits
// by their saved names. valid is held while the source goes out (and set while it is live), enabled while it can be
// eaten, exists while it is in the partition.
inline constexpr uint32_t kFoodSourceTypeShift = 28;
inline constexpr uint32_t kFoodSourceTypeBits = 4;
inline constexpr uint32_t kFoodSourceRefCountShift = 23;
inline constexpr uint32_t kFoodSourceRefCountBits = 5;
inline constexpr uint32_t kFoodSourceType = 0xF0000000u;
inline constexpr uint32_t kFoodSourceRefCount = 0x0F800000u;
inline constexpr uint32_t kFoodSourceValid = 0x00400000u;
inline constexpr uint32_t kFoodSourceEnabled = 0x00200000u;
inline constexpr uint32_t kFoodSourceBad = 0x00100000u;
inline constexpr uint32_t kFoodSourceTagIsOnAvatar = 0x00080000u;
inline constexpr uint32_t kFoodSourceExists = 0x00040000u;

// The type of the drinks, which have their own page list, and the partition list masks of the two lists.
inline constexpr int32_t kFoodSourceTypeDrink = 9;
inline constexpr uint32_t kFoodSourceListMask = 64;
inline constexpr uint32_t kFoodSourceDrinkListMask = 128;

// What the custom food source search calls for each source it would keep: nonzero keeps it.
using scenePinataFoodSourceSearchFunc = int32_t (*)(scenePinataFoodSource_s* source, void* data);

// scenePinataFoodSourceSearch_s: what the food source searches hand their partition filters (44 bytes on the guest).
// The custom search (meCustomCallback) reads +0x00 to +0x1C, the type search (meCheckTypeCallback) the type and +0x20
// on.
struct scenePinataFoodSourceSearch_s {
  avatar::avatarInst_s* eater;                                // +0x00 never a result
  const requirements::reqAnimal_Structure_s* requirements;    // +0x04 the eater's, met by the source's avatar
  uint32_t requirementsData;                                  // +0x08 their mode
  int32_t type;                                               // +0x0C -1 for any
  avatar::avatarInst_s* attachedTo;                           // +0x10 the avatar the source must be on, or null
  int32_t skipInvalid;                                        // +0x14
  scenePinataFoodSourceSearchFunc callback;                   // +0x18 the caller's own test, or null
  void* callbackData;                                         // +0x1C
  uint32_t region;                                            // +0x20 the garden region, 0 for none
  int32_t exclusive;                                          // +0x24 nonzero: the mutually exclusive region test
  int32_t rejectAnswer;                                       // +0x28 the region test's answer that rejects
};

// The tag that matches every tag and the class that matches every class (also what an unclassified tag classifies
// as), as the searches take them.
inline constexpr int32_t kScenePinataTagAny = 1;
inline constexpr int32_t kScenePinataClassAny = 46;

// The type of each tag class (ClassTypes, 0x820D36F0, 46 words): 1 for the animal classes, 2 for the fourth, 3 for
// the rest.
inline constexpr uint32_t kScenePinataClassTypes[46] = {1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3};

// The type of a tag class, 0 for the class that matches every class.
inline uint32_t scenePinataClassType(int32_t tagClass) {
  return tagClass != kScenePinataClassAny ? kScenePinataClassTypes[tagClass] : 0u;
}

// scenePinataSearchFlags_s: what an avatar must be to pass a pinata search (scenePinataSearchFlagsTestAvatarAgainst):
// every attribute test of attributes, in one of the garden regions of locations when it names any, and not one of the
// owners and kinds ignore leaves out.
struct scenePinataSearchFlags_s {
  uint32_t attributes;  // +0x00 kSearchAttribute...
  uint32_t locations;   // +0x04 kSearchLocation...
  uint32_t ignore;      // +0x08 kSearchIgnore...
};

// The attribute flags, by the beta's names for the tests.
inline constexpr uint32_t kSearchAttributeCanBePlanted = 0x1;
inline constexpr uint32_t kSearchAttributeCanBeSelected = 0x2;
inline constexpr uint32_t kSearchAttributeIsTooDry = 0x4;
inline constexpr uint32_t kSearchAttributeCanBeHitBySpade = 0x40;
inline constexpr uint32_t kSearchAttributeCanBeMoved = 0x80;
inline constexpr uint32_t kSearchAttributeCanBeSold = 0x100;
inline constexpr uint32_t kSearchAttributeIsWaterSource = 0x200;
inline constexpr uint32_t kSearchAttributeIsMoney = 0x400;
inline constexpr uint32_t kSearchAttributeUnowned = 0x800;
inline constexpr uint32_t kSearchAttributeOwnedByShop = 0x1000;
inline constexpr uint32_t kSearchAttributeIsGardenJunk = 0x2000;
inline constexpr uint32_t kSearchAttributeIsIll = 0x4000;
inline constexpr uint32_t kSearchAttributeCanBeTinkered = 0x8000;
inline constexpr uint32_t kSearchAttributeCanBePacked = 0x10000;
inline constexpr uint32_t kSearchAttributeCanBeAccessorised = 0x20000;
inline constexpr uint32_t kSearchAttributeAvailableToFight = 0x40000;
inline constexpr uint32_t kSearchAttributeRuffianCanAttack = 0x80000;
inline constexpr uint32_t kSearchAttributeRuffianCanFight = 0x100000;
inline constexpr uint32_t kSearchAttributeNoClass = 0x200000;
inline constexpr uint32_t kSearchAttributeResident = 0x400000;
inline constexpr uint32_t kSearchAttributeAtMaximumCandiosity = 0x800000;
inline constexpr uint32_t kSearchAttributeWantedByWorldChallenge = 0x1000000;
inline constexpr uint32_t kSearchAttributeIsFlagged = 0x2000000;
inline constexpr uint32_t kSearchAttributeDrawnAndAwake = 0x4000000;
inline constexpr uint32_t kSearchAttributeSettledOwner = 0x8000000;
inline constexpr uint32_t kSearchAttributeCanMate = 0x10000000;
inline constexpr uint32_t kSearchAttributeCannotMate = 0x20000000;
inline constexpr uint32_t kSearchAttributePassesMemory = 0x40000000;
inline constexpr uint32_t kSearchAttributeFailsMemory = 0x80000000;

// The location flags: the garden, its perimeter and the forest.
inline constexpr uint32_t kSearchLocationForest = 0x1;
inline constexpr uint32_t kSearchLocationPerimeter = 0x2;
inline constexpr uint32_t kSearchLocationGarden = 0x4;

// The ignore flags: owned by the shop before placement, tag 29, and a juice with props bit 0x200.
inline constexpr uint32_t kSearchIgnoreShop = 0x1;
inline constexpr uint32_t kSearchIgnoreTag29 = 0x2;
inline constexpr uint32_t kSearchIgnoreProps = 0x4;

// The state meMatchPinataState asks for: the size (0 any, 1 normal, 2 small), the residency (0 any) and a mask of
// maturities (1 any).
struct scenePinataSearchState_s {
  int32_t size;       // +0x00
  int32_t residency;  // +0x04
  uint32_t maturity;  // +0x08
};

// A range of whole numbers, both ends in (the fight ability and logical size tests).
struct scenePinataSearchRange_s {
  int32_t min;  // +0x00
  int32_t max;  // +0x04
};

// The tests meFindClose gives each avatar: match(matchValue, candidate's tag) and extra(extraValue, candidate),
// nonzero to keep it.
using scenePinataSearchMatchFunc = int32_t (*)(const void* context, int32_t candidateTag);
using scenePinataSearchExtraFunc = int32_t (*)(void* context, avatar::avatarInst_s* candidate);

// scenePinataSearchClose_s: the state meFindClose keeps in its frame (at +0x70, 56 bytes on the guest) and hands every
// avatar the partition finds.
struct scenePinataSearchClose_s {
  avatar::avatarInst_s* self;               // +0x00 the searching avatar, never a result
  ml::mlVec pos;                            // +0x04 where the search is from
  scenePinataSearchMatchFunc match;         // +0x10 or null
  const void* matchValue;                   // +0x14
  const scenePinataSearchFlags_s* flags;    // +0x18
  scenePinataSearchExtraFunc extra;         // +0x1C or null
  void* extraValue;                         // +0x20
  uint32_t closest;                         // +0x24 nonzero: keep the closest; zero: stop at the first
  ds::dsList2_s* list;                      // +0x28 every match in range is pushed onto it, or null
  float radiusSq;                           // +0x2C
  float bestSq;                             // +0x30
  avatar::avatarInst_s* result;             // +0x34
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(scenePinataFoodSourceWorkspace_s) == 100 && offsetof(scenePinataFoodSourceWorkspace_s, specialList) == 0x34);
static_assert(sizeof(scenePinataFoodSource_s) == 104 && offsetof(scenePinataFoodSource_s, flags) == 0x10 && offsetof(scenePinataFoodSource_s, partition) == 0x18);
static_assert(offsetof(scenePinataFoodSource_s, partition) + offsetof(scenePartitionInst_s, occupiedMin) == 0x3C && offsetof(scenePinataFoodSource_s, partition) + offsetof(scenePartitionInst_s, listMask) == 0x54);
static_assert(sizeof(scenePinataSearchFlags_s) == 12 && sizeof(scenePinataSearchState_s) == 12 && sizeof(scenePinataSearchRange_s) == 8);
#endif

// A freed source's queue node sits over its owner, as on the guest.
static_assert(offsetof(scenePinataFoodSource_s, owner) == ds::kPageListFreeNodeOffset);

}  // namespace detip::native::scene
