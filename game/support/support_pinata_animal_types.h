#pragma once

// support_pinata_animal, native: the structures and tables of the animal support files (the anim tables of the pinata
// classes, the speech phrase lists and the spade's queued actions, the gossip assets, the experience table of the
// memories, the special ability asset, the queue entries and the dinosaur and dragon switch and colour tables).
//
// Fields keep the guest's order with the guest offsets in the comments; names are proposed where stage 1 has none. In
// 32 bit pointer mode the structures that live in guest memory have the guest's size, checked at the end. The tables
// are the guest's .rdata read from its image.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity {

struct entityStatePinataSpecialParams_s;

}  // namespace detip::native::entity

namespace detip::native::support {

// ---------------------------------------------------------------------------------------------------------------------
// The anim tables (support_pinata_animtable*.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataAnimTableClassInstance_s: a tag's built table and how many hold a reference to it.
struct supportPinataAnimTableClassInstance_s {
  uint32_t uses;                    // +0x00
  Ptr<anim::animTable_s> table;     // +0x04
};

// supportPinataAnimTableClassGroup_s (24 bytes, one per pinata class from 0x83D1B9D0, the none class last): the class's
// anim table asset and a list with one slot per tag of the class.
struct supportPinataAnimTableClassGroup_s {
  Ptr<const anim::animTableAsset_s> asset;  // +0x00 the class's anim table asset (the beta's classAnimTableTemplate)
  Ptr<ds::dsList_s> instances;                     // +0x04 a Ptr<supportPinataAnimTableClassInstance_s> per tag
  int32_t tagClass;                                // +0x08
  uint32_t unknown_0C;                             // +0x0C
  uint32_t used;                                   // +0x10 how many slots hold an instance
  uint32_t setUp;                                  // +0x14
};

// The instance in a slot of a group's list, null for an empty slot (or a group that has no list).
inline supportPinataAnimTableClassInstance_s* supportPinataAnimTableClassGroupSlot(const supportPinataAnimTableClassGroup_s* group, uint32_t index) {
  const ds::dsList_s* list = group->instances;
  if (list == nullptr) {
    return nullptr;
  }
  const auto* slot = reinterpret_cast<const Ptr<supportPinataAnimTableClassInstance_s>*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
  return slot->get();
}

// ---------------------------------------------------------------------------------------------------------------------
// The speech phrase lists and the spade's queued actions (support_pinata_speechphraselist.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataSpeechPhraseList_s (12 bytes, the characters' at 0x83D1DCF0 and the shopkeepers' after it): the phrases
// as an asset id array, the tag that opened it and how many hold it.
struct supportPinataSpeechPhraseList_s {
  Ptr<asset::assetIdArray_s> array;  // +0x00
  int32_t tag;                       // +0x04
  uint32_t uses;                     // +0x08
};

// supportPinataSpadeAction_s: an action queued for the spade. A wait or a glide counts `left` down, a glide moves the
// cursor from `from` to its own point over `length`, a dig keeps its two hole sizes in from.x and from.y.
struct supportPinataSpadeAction_s {
  uint32_t type;     // +0x00 1 a wait, 2 a cursor glide, 3 a dig, else the queue ends
  float length;      // +0x04
  float left;        // +0x08
  ml::mlVec from;    // +0x0C
  uint32_t sent;     // +0x18 a dig's action message, once sent
};

// ---------------------------------------------------------------------------------------------------------------------
// The queues, the gossip and the memories
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataQueueEntry_s (8 bytes): an avatar waiting in a queue and its priority.
struct supportPinataQueueEntry_s {
  Ptr<avatar::avatarInst_s> avatar;  // +0x00
  int32_t priority;                  // +0x04
};

// supportPinataGossip_s: the levels of players a gossip asset suits (its name is the asset's own first bytes).
struct supportPinataGossip_s {
  char name[128];     // +0x00
  int32_t minLevel;   // +0x80
  int32_t maxLevel;   // +0x84
};

// supportPinataGossipHeard_s: a gossip line a player has heard from a tag (the aid text of the line first).
struct supportPinataGossipHeard_s {
  int32_t tag;       // +0x00
  char aid[128];     // +0x04
};

// The callback of an experience, run on the pinata once enough memories of it are kept.
using supportPinataMemoryExperienceFunc = void (*)(avatar::avatarInst_s* pinata);

// supportPinataMemoryExperience_s (28 bytes on the guest, the table at 0x820D3828): a memory kind's name, its length in
// game hours, its memory group, how many memories make it take effect, the body flag it sets (-1 for none), its
// callback and how many are kept (-1 for any number).
struct supportPinataMemoryExperience_s {
  const char* name;
  float hours;
  int32_t group;
  int32_t needed;
  int32_t flag;
  supportPinataMemoryExperienceFunc callback;
  int32_t kept;
};

// ---------------------------------------------------------------------------------------------------------------------
// The special ability asset (support_pinata_animal_specialability.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataSpecialAbilityParams_s: the ability asset an animal's stats name
// (aid_misc_pinata_actor_animal_specialability_*), the data assetManOpen gives for it (docs/native_install.md 10.4,
// Misc as native records): its id and duration (the state that runs it reads these two through
// entity::entityStatePinataSpecialParams_s, the same first members), then what the ability of that id reads, each from
// the json's field of the same name where the asset has it: the strength, the first fx's name, the second fx's name or
// the locator its fx comes from. On the console the strength and the first name shared their bytes (+0x08), and the
// second name and the locator theirs (+0x88); an ability whose asset ends before a field reads it as empty or 0 (the
// console read past the asset).
struct supportPinataSpecialAbilityParams_s {
  uint32_t id;
  float duration;
  float strength = 0.0f;
  std::string firstFx;
  std::string secondFx;
  uint16_t locator = 0;
};

// The ability a special state's params are the first words of.
inline const supportPinataSpecialAbilityParams_s* AsAbilityParams(const entity::entityStatePinataSpecialParams_s* params) {
  return reinterpret_cast<const supportPinataSpecialAbilityParams_s*>(params);
}

// ---------------------------------------------------------------------------------------------------------------------
// The dinosaur and the dragon (support_pinata_animal_anger.cpp, support_pinata_animal_dragon.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataAnimalSwitch_s (8 bytes): a model switch of a dinosaur or dragon, the group it belongs to, its id and how
// many states it has.
struct supportPinataAnimalSwitch_s {
  int32_t group;
  uint8_t id;
  uint8_t states;
};

// The dinosaur's three colour switches (0x820D5FE4).
inline constexpr supportPinataAnimalSwitch_s kDinosaurSwitches[] = {{1, 10, 3}, {2, 11, 3}, {3, 12, 3}};
inline constexpr uint32_t kDinosaurSwitchCount = sizeof(kDinosaurSwitches) / sizeof(kDinosaurSwitches[0]);

// The dragon's nine switches in five groups (0x820D5F70).
inline constexpr supportPinataAnimalSwitch_s kDragonSwitches[] = {{1, 10, 3}, {2, 11, 3}, {2, 12, 1}, {3, 13, 3}, {3, 14, 3}, {4, 15, 3}, {4, 16, 3}, {5, 17, 3}, {5, 18, 3}};

// supportPinataAnimalDinosaurColour_s (16 bytes on the guest, the table at 0x820D6008): a colour and the face, body and
// tail texture names it wears. The last colour is the elite one.
struct supportPinataAnimalDinosaurColour_s {
  int32_t colour;
  const char* face;
  const char* body;
  const char* tail;
};

inline constexpr supportPinataAnimalDinosaurColour_s kDinosaurColours[] = {
    {1, "aid_texture_pinata_actor_animal_zz3dinosaur_blue_face", "aid_texture_pinata_actor_animal_zz3dinosaur_blue_body", "aid_texture_pinata_actor_animal_zz3dinosaur_blue_tail"},
    {2, "aid_texture_pinata_actor_animal_zz3dinosaur_green_face", "aid_texture_pinata_actor_animal_zz3dinosaur_green_body", "aid_texture_pinata_actor_animal_zz3dinosaur_green_tail"},
    {3, "aid_texture_pinata_actor_animal_zz3dinosaur_pink_face", "aid_texture_pinata_actor_animal_zz3dinosaur_pink_body", "aid_texture_pinata_actor_animal_zz3dinosaur_pink_tail"},
    {4, "aid_texture_pinata_actor_animal_zz3dinosaur_elite_face", "aid_texture_pinata_actor_animal_zz3dinosaur_elite_body", "aid_texture_pinata_actor_animal_zz3dinosaur_elite_tail"},
};
inline constexpr uint32_t kDinosaurColourCount = sizeof(kDinosaurColours) / sizeof(kDinosaurColours[0]);

// supportPinataAnimalTextureVariant_s (8 bytes on the guest, the table at 0x820D5F58): a variant colour's id and the
// format of the texture asset name it wears (the species' name goes in).
struct supportPinataAnimalTextureVariant_s {
  int32_t id;
  const char* format;
};

inline constexpr supportPinataAnimalTextureVariant_s kTextureVariants[] = {
    {1, "aid_texture_pinata_actor_animal_%s_default"},
    {2, "aid_texture_pinata_actor_animal_%s_sand"},
    {3, "aid_texture_pinata_actor_animal_%s_ice"},
};
inline constexpr uint32_t kTextureVariantCount = sizeof(kTextureVariants) / sizeof(kTextureVariants[0]);

// The size of an asset id (assetId_s) in bytes.
inline constexpr uint32_t kAidBytes = 8;

// The animal body's texture unit that holds the dinosaur's face (+3088; the dragon's own is the one before it).
inline constexpr uint32_t kDinosaurTextureFirst = 1;

// The texture units the dinosaur uses from there: the face, body and tail and their elite sets.
inline constexpr uint32_t kDinosaurTextureUnits = 6;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataAnimTableClassGroup_s) == 24);
static_assert(sizeof(supportPinataAnimTableClassInstance_s) == 8);
static_assert(sizeof(supportPinataSpeechPhraseList_s) == 12);
static_assert(sizeof(supportPinataSpadeAction_s) == 28);
static_assert(sizeof(supportPinataQueueEntry_s) == 8);
#endif

}  // namespace detip::native::support
