#pragma once

// entity_avatar_pinata_slotmachine, native (stage 2): the slot machine, the shops' menu of reels the player picks
// items from (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine.cpp). A machine
// is 6072 bytes on the guest, its parameters 1080 (entityAvatarPinataSlotMachine_meGetSize, 82362128): a pinata
// avatar, then the machine's own part (entityAvatarPinataSlotMachineInst_s, guest +0xEC0 on), found with
// SlotMachineOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments, unknown_NN padding for what is not pinned yet. Sizes and offsets are checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::entity {

// An item of the machine's lists (36 bytes on the guest; the garden's shop item lists hold the same): its tag, its
// kind (the tag's class: 4 accessory, 10 crate, 19 house and so on), its type (the page kind: 0 an item, 1 a class,
// 12 obstacles, 46 the empty item), how many are new, a pass or position, whether it is unlockable and available, a
// label (a colour, a position, an index) and the source item whose availability gates it.
struct entityAvatarPinataSlotMachineItem_s {
  int32_t tag;                                       // +0x00
  int32_t kind;                                      // +0x04
  int32_t type;                                      // +0x08
  uint32_t count;                                    // +0x0C
  uint32_t pass;                                     // +0x10
  uint32_t unlockable;                               // +0x14
  uint32_t available;                                // +0x18
  int32_t label;                                     // +0x1C
  Ptr<entityAvatarPinataSlotMachineItem_s> parent;   // +0x20
};

// An icon of the reels (40 bytes): the machine it belongs to, its texture override, the texture it loaded and its
// state (1 loading, 2 loaded), the asset it loads, whether it shows the class's icon (an item not available), the
// garden label it shows instead (-1 for none) and, on the back bank, the back texture it shows.
struct entityAvatarPinataSlotMachineIcon_s {
  Ptr<avatar::avatarInst_s> machine;          // +0x00
  Ptr<gl::glModelTexOverride_s> override;     // +0x04
  Ptr<void> texture;                          // +0x08
  int32_t state;                              // +0x0C
  uint8_t aid[avatar::kAidSize];              // +0x10
  uint32_t usesClassIcon;                     // +0x18
  int8_t label;                               // +0x1C
  uint8_t unknown_1D[3];                      // +0x1D
  Ptr<void> backTexture;                      // +0x20
  uint8_t unknown_24[4];                      // +0x24
};

// The callback a slot machine calls with its actions and questions (+5928) and the owner it passes back (+5932). (As
// entity_scenecontrol_pinata_slotmachine_pending.h declares it.)
using entityAvatarPinataSlotMachineCallBack = int32_t (*)(avatar::avatarInst_s* machine, uint32_t action, void* data, void* owner);

// A check an ability row runs with the selected item: whether the ability is on, or whether its action may run.
using entityAvatarPinataSlotMachineCheck = uint32_t (*)(avatar::avatarInst_s* machine, entityAvatarPinataSlotMachineItem_s* item, uint32_t action);

// One of the five interface abilities a table sets (16 bytes): the ability (also the action it runs), the action slot,
// the check that enables it and the check its action needs.
struct entityAvatarPinataSlotMachineAbility_s {
  int32_t action;                                    // +0x00
  uint32_t slot;                                     // +0x04
  Fn<entityAvatarPinataSlotMachineCheck> enabled;    // +0x08
  Fn<entityAvatarPinataSlotMachineCheck> allowed;    // +0x0C
};

inline constexpr uint32_t kSlotMachineAbilities = 5;

struct entityAvatarPinataSlotMachineAbilityTable_s {
  entityAvatarPinataSlotMachineAbility_s abilities[kSlotMachineAbilities];
};

// The reels show five rows of four icons, on two banks (the front icons and their backs).
inline constexpr uint32_t kSlotMachineIcons = 20;
inline constexpr uint32_t kSlotMachineIconColumns = 4;
inline constexpr uint32_t kSlotMachineKinds = 45;  // the kinds with an icon asset of their own

// entityAvatarPinataSlotMachineInst_s: the machine's own fields, guest +0xEC0 to +0x17B8.
struct entityAvatarPinataSlotMachineInst_s {
  int32_t mode;                                               // +0xEC0 kSlotMachineMode*
  int32_t list;                                               // +0xEC4 the list the reels show: 0 classes, 1 positions, 2 items, 3 none
  uint32_t enabled;                                           // +0xEC8 the abilities can be on
  Ptr<ds::dsList2_s> source;                                  // +0xECC the shop's items (entityAvatarPinataSlotMachineItem_s)
  ds::dsList2_s classes;                                      // +0xED0
  ds::dsList2_s items;                                        // +0xEE4
  ds::dsList2_s positions;                                    // +0xEF8
  uint32_t classIndex;                                        // +0xF0C the position the items list was made for
  uint32_t abilitiesHeld;                                     // +0xF10 the owner held the last ability update
  uint32_t heldEnable;                                        // +0xF14 and its enable
  uint32_t row;                                               // +0xF18 the selection: row and column of four
  uint32_t column;                                            // +0xF1C
  Ptr<void> cursor;                                           // +0xF20 the reels' xui control (SlotMachineCursor)
  Ptr<void> soldOut;                                          // +0xF24 the selected class's icon scene (SlotMachineSoldOut)
  Ptr<gl::glModelTexOverride_s> cursorOverride;               // +0xF28 REEL_CURSOR
  Ptr<gl::glModelTexOverride_s> faceOverride;                 // +0xF2C FACE_0
  entityAvatarPinataSlotMachineIcon_s icons[kSlotMachineIcons];  // +0xF30
  entityAvatarPinataSlotMachineIcon_s backs[kSlotMachineIcons];  // +0x1250
  Ptr<void> textureGift;                                      // +0x1570
  Ptr<void> textureDefault;                                   // +0x1574 an empty icon
  Ptr<void> textureBack;                                      // +0x1578
  Ptr<void> textureFrame;                                     // +0x157C the back of an item with something new
  Ptr<void> textureSlotA;                                     // +0x1580 gift slot 1's
  Ptr<void> textureSlotB;                                     // +0x1584
  Ptr<void> textureSlotC;                                     // +0x1588
  uint8_t unknown_158C[4];                                    // +0x158C
  uint8_t aids[4][avatar::kAidSize];                          // +0x1590 the class, positions, players and back icons
  uint8_t kindAids[kSlotMachineKinds][avatar::kAidSize];      // +0x15B0 each kind's class icon
  uint8_t aidsB[2][avatar::kAidSize];                         // +0x1718 the house and crate slot icons
  Fn<entityAvatarPinataSlotMachineCallBack> callBack;         // +0x1728
  Ptr<void> owner;                                            // +0x172C
  int32_t displayType;                                        // +0x1730 the shopkeeper's tag
  int32_t accessoryColour;                                    // +0x1734 the actor tag the accessories are for, 1 any
  int32_t position;                                           // +0x1738 the accessory position shown
  int32_t savedPosition;                                      // +0x173C the position to start at, -1 for the last row
  uint32_t notifyBack;                                        // +0x1740
  int32_t savedItem;                                          // +0x1744 the accessory to start at, -1 for the last row
  int32_t savedItemOffset;                                    // +0x1748
  uint8_t unknown_174C[4];                                    // +0x174C
  uint8_t accessoryAid[avatar::kAidSize];                     // +0x1750 the accessory loading or loaded
  Ptr<void> accessoryData;                                    // +0x1758
  int32_t accessoryState;                                     // +0x175C 1 loading, 2 loaded
  uint32_t confirming;                                        // +0x1760
  uint32_t confirmA;                                          // +0x1764 the owner's queries the confirmation ends with, 65 for none
  uint32_t confirmB;                                          // +0x1768
  Ptr<void> title;                                            // +0x176C the display scenes' elements and their overrides
  Ptr<gl::glModelTexOverride_s> titleOverride;                // +0x1770 TEXT_0
  Ptr<void> sale;                                             // +0x1774
  Ptr<gl::glModelTexOverride_s> saleOverride;                 // +0x1778 SALE_0
  Ptr<void> section;                                          // +0x177C
  Ptr<gl::glModelTexOverride_s> sectionOverride;              // +0x1780 TEXT_1
  Ptr<void> description;                                      // +0x1784
  Ptr<gl::glModelTexOverride_s> descriptionOverride;          // +0x1788 TEXT_4
  Ptr<void> price;                                            // +0x178C
  Ptr<gl::glModelTexOverride_s> priceOverride;                // +0x1790 TEXT_3
  uint8_t unknown_1794[8];                                    // +0x1794
  uint32_t classesBack;                                       // +0x179C the classes list goes back to its start
  uint32_t keepsClass;                                        // +0x17A0
  uint32_t canGoBack;                                         // +0x17A4
  Ptr<const entityAvatarPinataSlotMachineAbilityTable_s> abilityTable;  // +0x17A8 the table last applied
  uint32_t busy;                                              // +0x17AC
  uint32_t unknown_17B0;                                      // +0x17B0 cleared whenever the items list is made again
  uint8_t unknown_17B4[4];                                    // +0x17B4
};

// entityAvatarPinataSlotMachineInst_s.mode.
inline constexpr int32_t kSlotMachineModeIdle = 1;
inline constexpr int32_t kSlotMachineModeShuntUp = 2;
inline constexpr int32_t kSlotMachineModeShuntDown = 3;
inline constexpr int32_t kSlotMachineModeSpin = 4;

// entityAvatarPinataSlotMachineParams_s: the machine's own parameters, guest +0x268 to +0x438: the textures and icon
// assets it opens.
struct entityAvatarPinataSlotMachineParams_s {
  uint8_t textureDefault[avatar::kAidSize];                   // +0x268
  uint8_t textureBack[avatar::kAidSize];                      // +0x270
  uint8_t textureFrame[avatar::kAidSize];                     // +0x278
  uint8_t unknown_280[avatar::kAidSize];                      // +0x280
  uint8_t textureSlotA[avatar::kAidSize];                     // +0x288
  uint8_t textureSlotB[avatar::kAidSize];                     // +0x290
  uint8_t textureSlotC[avatar::kAidSize];                     // +0x298
  uint8_t aids[4][avatar::kAidSize];                          // +0x2A0
  uint8_t kindAids[kSlotMachineKinds][avatar::kAidSize];      // +0x2C0
  uint8_t aidsB[2][avatar::kAidSize];                         // +0x428
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSlotMachineItem_s) == 36 && sizeof(entityAvatarPinataSlotMachineIcon_s) == 40);
static_assert(sizeof(entityAvatarPinataSlotMachineAbilityTable_s) == 80);
static_assert(sizeof(entityAvatarPinataSlotMachineInst_s) == 6072 - 0xEC0 && sizeof(entityAvatarPinataSlotMachineParams_s) == 1080 - 0x268);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, classes) == 3792 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, positions) == 3832 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, row) == 3864 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, icons) == 3888 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, backs) == 4688 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, textureDefault) == 5492 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, kindAids) == 5552 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, callBack) == 5928 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, accessoryAid) == 5968 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, confirming) == 5984 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, title) == 5996 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, price) == 6028 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineInst_s, classesBack) == 6044 - 0xEC0 && offsetof(entityAvatarPinataSlotMachineInst_s, unknown_17B0) == 6064 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSlotMachineParams_s, kindAids) == 704 - 0x268 && offsetof(entityAvatarPinataSlotMachineParams_s, aidsB) == 1064 - 0x268);
#endif

// The machine's own part of an avatar and of its parameters.
inline entityAvatarPinataSlotMachineInst_s* SlotMachineOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSlotMachineInst_s>(avatar);
}

inline const entityAvatarPinataSlotMachineInst_s* SlotMachineOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSlotMachineInst_s>(avatar);
}

inline const entityAvatarPinataSlotMachineParams_s* SlotMachineParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataSlotMachineParams_s>(params);
}

}  // namespace detip::native::entity
