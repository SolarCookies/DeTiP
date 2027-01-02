#pragma once

// pinataactor accessories, speech and net sync, native (stage 2): the accessories a pinata actor wears, its speech bank
// and the phrases it speaks, and the params its net sync create and update messages unpack into (stage 1
// game/pinataactor/pinataactor_accessory.cpp, pinataactor_speechbank/, pinataactor_speechphrase/ and the three net sync
// files).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments and unknown_NN padding for what is not pinned yet. The net sync params hold no pointers, so their layout is
// the guest's in both pointer modes.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;           // an avatar
struct avatarModelMembrane_s;  // a model's membranes (game/avatar), which pinataactorAccessoryMembranes_s mirrors

}  // namespace detip::native::avatar

namespace detip::native::model {

struct modelInst_s;  // a model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::scene {

struct sceneSfxUnit_s;  // a sound of a scene's sound player

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsManagerUnit_s;  // an open stats asset

}  // namespace detip::native::stats

namespace detip::native::pinataactor {

// The accessory tag of none (supportPinataTag_Null), and the positions an actor wears accessories in.
inline constexpr int32_t kAccessoryTagNone = 1;
inline constexpr uint32_t kAccessoryPositions = 6;

// The bytes of an assetId_s.
inline constexpr uint32_t kAccessoryAidSize = 8;

// The scenegraph bits an animated accessory's switches map to.
inline constexpr uint32_t kAccessorySwitches = 64;

// pinataactorAccessoryMembranes_s: an accessory's membranes, the avatar module's avatarModelMembrane_s (20 bytes on the
// guest) laid out here until the headers meet; the membrane functions are given it as that type.
struct pinataactorAccessoryMembranes_s {
  Ptr<ds::dsList_s> unitList;
  ml::mlVec appliedForce;
  uint32_t cachedMembraneTypeMask;
};

// pinataactorAccessory_s: one accessory an actor wears, a block of the accessory workspace's list (168 bytes on the
// guest; meAddAccessory, 8254D1B0, allocates the list; supportPinataActorAccessory_Serialise, 8254DBC8, names the
// fields). The beta's fields moved 8 bytes on: the appear effect's asset id comes first.
struct pinataactorAccessory_s {
  uint8_t appearParticleAid[kAccessoryAidSize];      // +0x00 assetId_s, the effect each section shows with
  int32_t tag;                                       // +0x08 supportPinataTag_e
  Ptr<stats::statsManagerUnit_s> statsUnit;          // +0x0C
  Ptr<model::modelInst_s> drawModel;                 // +0x10 glModel_s
  float fadeTimer;                                   // +0x14 how long it fades in
  float timer;                                       // +0x18 how long it has faded in
  ml::mlVec scaleOverride;                           // +0x1C
  int32_t useAnimatedSections;                       // +0x28 its sections show one by one
  uint16_t currentSwitchId;                          // +0x2C the next section
  uint8_t unknown_2E[2];                             // +0x2E
  float setSwitchTimer;                              // +0x30 seconds until the next section shows
  int32_t value;                                     // +0x34 the stats' basic value
  int32_t highlighted;                               // +0x38 drawn red
  int32_t transparent;                               // +0x3C drawn at alpha 100
  int32_t temporary;                                 // +0x40 no bonuses, no messages
  int32_t hidden;                                    // +0x44
  int32_t accessoryPos;                              // +0x48 pinataactorAccessoryPos_e
  int32_t colour;                                    // +0x4C pinataactorAccessoryColour_e
  int32_t addToGardenBudget;                         // +0x50
  pinataactorAccessoryMembranes_s membranes;         // +0x54
  int8_t switchBitIndex[kAccessorySwitches];         // +0x68 the scenegraph bit of each switch, -1 for none
};

// pinataactorAccessoryTypeInTransit_s: an accessory on its way to the actor (8 bytes).
struct pinataactorAccessoryTypeInTransit_s {
  int32_t tag;
  int32_t colour;
};

// The speech bank's priorities and its entries' name bytes.
inline constexpr uint32_t kSpeechPriorities = 3;
inline constexpr uint32_t kSpeechPhraseNameSize = 128;

// speechbankEntry_s: a phrase a speech bank may say (speechbankEntry_Serialise, 82510BF8; 140 bytes).
struct speechbankEntry_s {
  char phrase[kSpeechPhraseNameSize];  // assetId_s text
  int32_t repetitions;                 // left, -1 for always
  uint32_t nextStrategy;               // the strategy the phrase leads to
  int32_t type;
};

// pinataactorSpeechbankInst_s: a pinata's speech bank (pinataactorSpeechbankInst_Serialise, 82510AF8; 20 bytes).
struct pinataactorSpeechbankInst_s {
  Ptr<avatar::avatarInst_s> actor;
  Ptr<ds::dsList_s> list[kSpeechPriorities];  // speechbankEntry_s blocks per priority
  uint32_t randomGossipEnabled;               // gossip is said when no phrase is
};

// pinataactorSpeechPhraseAsset_s: an open speech phrase asset (aid_misc_pinata_speechphrase_*), the data assetManOpen
// gives for it (docs/native_install.md 10.4, Misc as native records), filled from the json's fields of the same names.
// The console's record was four texts of fixed size and two words: text at +0, eventsTag at +128, soundName at +256,
// minLevel at +384, maxLevel at +388 and shopTextName at +392.
inline constexpr uint32_t kSpeechPhraseTextSize = 128;
inline constexpr int32_t kSpeechPhraseLevelMax = 255;  // the maxLevel of a phrase for every level

struct pinataactorSpeechPhraseAsset_s {
  std::string text;          // the aid of the phrase's loc text
  std::string eventsTag;     // its speech events asset (support::supportPinataSpeechPhraseGetEventsTag)
  std::string soundName;     // its sound's cue name, empty for none
  int32_t minLevel = 0;      // the player levels it is gossip for (support::meSelectGossipAid)
  int32_t maxLevel = kSpeechPhraseLevelMax;
  std::string shopTextName;  // the name of its text in the "shopspeech" table, for the shops' bubbles
};

// The speech phrase's flags.
inline constexpr uint8_t kSpeechPhraseCallbacksSet = 1;
inline constexpr uint8_t kSpeechPhrasePrepared = 2;
inline constexpr uint8_t kSpeechPhraseStopped = 4;

// pinataactorSpeechPhrase_s: a phrase being spoken (pinataactorSpeechPhraseInit, 82510D90, allocates 40 bytes).
// The juice's speech events see it as a support::supportPinataSpeechPhrase_s.
struct pinataactorSpeechPhrase_s {
  Ptr<const pinataactorSpeechPhraseAsset_s> data;  // +0x00 the phrase asset
  Ptr<avatar::avatarInst_s> talker;                // +0x04
  Ptr<scene::sceneSfxUnit_s> unit;                 // +0x08 a sound unit of its own, when not in 3D
  Ptr<app::appScene_s> scene;                      // +0x0C the scene the unit plays in
  float duration;                                  // +0x10 -1 until the cue is prepared
  float timer;                                     // +0x14
  uint32_t eventsStarted;                          // +0x18 the talker's speech events run
  uint32_t is3D;                                   // +0x1C it plays on the talker
  uint32_t speaking;                               // +0x20
  uint8_t flags;                                   // +0x24 kSpeechPhrase*
  uint8_t unknown_25[3];                           // +0x25
};

// The net sync params hold no pointers: their layout is the guest's in both pointer modes. Each is laid out as far as
// its execute reads it; the unpack that fills it packs network bits and is not native.

inline constexpr uint32_t kCreateFeelings = 16;
inline constexpr uint32_t kDOV1Feelings = 12;  // the version 1 message's, and the feelings every execute sets
inline constexpr uint32_t kCreateNameChars = 24;
inline constexpr uint32_t kCreateMemoryBytes = 1152;
inline constexpr uint32_t kDragonSwitches = 10;
inline constexpr uint32_t kDinosaurSwitches = 4;
inline constexpr uint32_t kBonusSlots = 9;
inline constexpr uint32_t kGameKeyBytes = 6;  // gameIdComplete_s
inline constexpr uint32_t kBodyKeyBytes = 4;
inline constexpr uint32_t kLabelBytes = 12;   // supportPinataLabelRawData_s

// The accessory slots of the current and version 2 messages: six tags, then six colours.
inline constexpr uint32_t kCreateAccessorySlots = 6;
inline constexpr int32_t kAccessoryColours = 14;  // the default and the 13 named ones (pinataactor_accessory.cpp)

// pinataactorNetSyncCreateParams_s: the net sync create params (_pinataactorNetSyncUnpackCreate, 8250CC20;
// _pinataactorNetSyncCreateExecute, 8250D4B0; 1808 bytes). The juice's create data (pinatajuiceCreateData_s) starts at
// +124 (scale) and runs to +344.
struct pinataactorNetSyncCreateParams_s {
  obj::objNetSyncCreateParams_s generic;               // +0x000 its properties' bit 0: the spawn is given no params
  int32_t netState;                                    // +0x01C the state of the scene slot it is spawned in
  ml::mlVec position;                                  // +0x020
  ml::mlRot_s rotation;                                // +0x02C
  uint8_t unknown_038[4];                              // +0x038
  int32_t tag;                                         // +0x03C supportPinataTag_e
  uint32_t tamedFromPest;                              // +0x040
  int32_t accessoryTags[kCreateAccessorySlots];        // +0x044 1903 for an empty slot
  int32_t accessoryColours[kCreateAccessorySlots];     // +0x05C
  uint32_t shown;                                      // +0x074 the body's flag byte 80 (+1120)
  uint32_t bodyState;                                  // +0x078 the body's initial state id (+964)
  float scale;                                         // +0x07C the juice's create data starts here
  int32_t juiceOwner;                                  // +0x080 pinatajuice_Owner_e
  uint32_t modelId;                                    // +0x084
  uint8_t unknown_088[0x18];                           // +0x088
  uint32_t interactionPossible;                        // +0x0A0
  char16_t name[kCreateNameChars];                     // +0x0A4 the name the other box gave
  uint32_t props;                                      // +0x0D4
  uint8_t opponentId[kGameKeyBytes];                   // +0x0D8 gameIdComplete_s
  uint8_t unknown_0DE[2];                              // +0x0DE
  uint32_t hasOriginalOwnersLabel;                     // +0x0E0
  uint8_t originalOwnersLabel[kLabelBytes];            // +0x0E4
  uint32_t displayShowMeter;                           // +0x0F0
  uint32_t speechStatusLocked;                         // +0x0F4
  uint32_t speechUnknown;                              // +0x0F8 the juice's speech events' word at +0x1C
  int8_t carrierSessionKey;                            // +0x0FC the box carrying it, -1 for none
  uint8_t unknown_0FD[3];                              // +0x0FD
  uint32_t carriedItem;                                // +0x100
  uint32_t carriedByLocalUser;                         // +0x104
  int32_t transmutedFrom;                              // +0x108 1 when it was not transmuted
  float age;                                           // +0x10C
  uint8_t unknown_110[4];                              // +0x110
  uint32_t isMature;                                   // +0x114
  uint8_t unknown_118[0x40];                           // +0x118 the juice's value data
  float feelings[kCreateFeelings];                     // +0x158 0 for off, -1 for for ever
  int8_t cursorKey;                                    // +0x198 the cursor directing it, -1 for none
  uint8_t unknown_199[3];                              // +0x199
  float health;                                        // +0x19C
  int32_t bodyWord;                                    // +0x1A0 the body's +2788
  float bodyFloat;                                     // +0x1A4 the body's +2784
  uint8_t path[36];                                    // +0x1A8 the body's path, as its net sync unpack leaves it
  uint32_t availableForInteraction;                    // +0x1CC the answers the body keeps at +1472 and +1476
  uint32_t availableForCursorInteraction;              // +0x1D0
  uint32_t canMate;                                    // +0x1D4
  uint32_t feeling14;                                  // +0x1D8
  float bodyScale;                                     // +0x1DC
  uint32_t variantColour;                              // +0x1E0
  uint32_t isWildcard;                                 // +0x1E4
  uint32_t wildcardSwitch;                             // +0x1E8
  float birthTime;                                     // +0x1EC
  uint32_t readyToProduce;                             // +0x1F0
  uint32_t floatIconPulse;                             // +0x1F4
  uint32_t allMovesOff;                                // +0x1F8
  int32_t accessoryBonuses[kBonusSlots];               // +0x1FC
  uint32_t happiness;                                  // +0x220 the body's +2040
  uint8_t bodyKeys[2][kBodyKeyBytes];                  // +0x224 the body's two keys (+4144)
  uint32_t burning;                                    // +0x22C
  uint32_t helperAbility21;                            // +0x230
  uint8_t memories[kCreateMemoryBytes];                // +0x234 the requirement memories
  uint32_t memoryCount;                                // +0x6B4
  uint32_t flagWords[2];                               // +0x6B8 the body's +4112 and +4116
  uint32_t dragonSwitches[kDragonSwitches];            // +0x6C0 the last is the override texture's index
  uint32_t dinosaurSwitches[kDinosaurSwitches];        // +0x6E8 the last is the colour index
  uint32_t helperBits;                                 // +0x6F8
  uint32_t pestTamed;                                  // +0x6FC
  uint32_t pestAnswered;                               // +0x700
  uint32_t ability19;                                  // +0x704
  uint32_t colour;                                     // +0x708 the body's +2912
  uint32_t ageWord;                                    // +0x70C whole seconds
};

// pinataactorNetSyncUpdateParams_s: the net sync update params (_pinataactorNetSyncUnpackUpdate, 8250E138; 156 bytes
// on the guest): the actor's own update first (actor_netsync), then the pinata's fields and its body's path. The
// actor's part is its own struct, as natively it holds a pointer and is larger than the guest's 88 bytes.
struct pinataactorNetSyncUpdateParams_s {
  actor::actorNetSyncUpdateParams_s actor;  // +0x00 what _actorNetSyncUpdateExecute applies
  float speed;                              // +0x58 the body's +2372
  uint32_t state;                           // +0x5C the actor's +3572
  uint8_t unknown_60[4];                    // +0x60
  uint32_t happiness;                       // +0x64 the body's +2040
  uint32_t availableForInteraction;         // +0x68 the body's +1472
  uint32_t availableForCursorInteraction;   // +0x6C the body's +1476
  uint32_t canMate;                         // +0x70
  uint32_t feeling14;                       // +0x74
  uint32_t flag141;                         // +0x78 the body's flag byte 141 (+1181)
  uint8_t path[32];                         // +0x7C the body's path
};

// The accessory slots of the version 1 message: nine tags at +0x40 and nine colours at +0x58 (the retail unpack and
// execute use these offsets), so the colours of the first three slots are the last three tags and those of the last
// two are the body state and the first word of the initial speeds. The words are read by their offset from slotWords.
inline constexpr uint32_t kDOV1AccessorySlots = 9;
inline constexpr uint32_t kDOV1ColourSlot = 6;  // the word index of the first colour
inline constexpr uint32_t kDOV1SlotWords = 13;

// pinataactorDOV1CreateParams_s: the version 1 create params (_pinataactorDOV1NetSyncUnpackCreate, 82505EA0;
// _pinataactorDOV1NetSyncCreateExecute, 825062C0). The juice's version 1 create data (pinatajuiceDOV1CreateData_s)
// starts at +176 (scale).
struct pinataactorDOV1CreateParams_s {
  obj::objNetSyncCreateParams_s generic;      // +0x000
  ml::mlVec position;                         // +0x01C
  ml::mlRot_s rotation;                       // +0x028
  uint8_t unknown_034[4];                     // +0x034
  int32_t spawnTag;                           // +0x038 the tag it is spawned as
  int32_t tag;                                // +0x03C
  int32_t slotWords[kDOV1SlotWords];          // +0x040 the accessory tags from word 0, colours from word 6; shown at word 12
  uint32_t bodyState;                         // +0x074 the body's initial state id (+964)
  uint8_t initialSpeeds[56];                  // +0x078 the body's at +2376 and +2432
  float scale;                                // +0x0B0 the juice's create data starts here
  float spawnScale;                           // +0x0B4
  int32_t juiceOwner;                         // +0x0B8
  uint32_t modelId;                           // +0x0BC
  uint8_t unknown_0C0[0x18];                  // +0x0C0
  uint32_t interactionPossible;               // +0x0D8
  char16_t name[kCreateNameChars];            // +0x0DC
  uint8_t unknown_10C[4];                     // +0x10C
  uint8_t opponentId[kGameKeyBytes];          // +0x110
  uint8_t unknown_116[2];                     // +0x116
  uint32_t hasOriginalOwnersLabel;            // +0x118
  uint8_t originalOwnersLabel[kLabelBytes];   // +0x11C
  uint32_t displayShowMeter;                  // +0x128
  float age;                                  // +0x12C
  uint8_t unknown_130[0x40];                  // +0x130 the juice's value data
  float feelings[kDOV1Feelings];              // +0x170
  uint8_t unknown_1A0[0x10];                  // +0x1A0
  int8_t cursorKey;                           // +0x1B0
  uint8_t unknown_1B1[3];                     // +0x1B1
  float health;                               // +0x1B4
  int32_t bodyWord;                           // +0x1B8
  float bodyFloat;                            // +0x1BC
  uint8_t unknown_1C0[4];                     // +0x1C0
  uint32_t availableForInteraction;           // +0x1C4
  uint32_t availableForCursorInteraction;     // +0x1C8
  uint32_t canMate;                           // +0x1CC
  float bodyScale;                            // +0x1D0
  uint32_t variantColour;                     // +0x1D4
  uint32_t isWildcard;                        // +0x1D8
  float birthTime;                            // +0x1DC
  int32_t accessoryBonuses[kBonusSlots];      // +0x1E0
  uint32_t happiness;                         // +0x204 the body's +2040
};

// pinataactorDOV2CreateParams_s: the version 2 create params (_pinataactorDOV2NetSyncUnpackCreate, 82506FC8;
// _pinataactorDOV2NetSyncCreateExecute, 82507550; 1644 bytes). The juice's version 2 create data
// (pinatajuiceDOV2CreateData_s) starts at +104 (scale).
struct pinataactorDOV2CreateParams_s {
  uint8_t generic[24];                              // +0x000 objNetSyncCreateParams_s up to its properties
  ml::mlRot_s rotation;                             // +0x018
  uint8_t unknown_024[4];                           // +0x024
  int32_t spawnTag;                                 // +0x028 the tag it is spawned as
  int32_t tag;                                      // +0x02C
  int32_t accessoryTags[kCreateAccessorySlots];     // +0x030 1903 for an empty slot
  int32_t accessoryColours[kCreateAccessorySlots];  // +0x048
  uint32_t resident;                                // +0x060
  uint32_t bodyState;                               // +0x064 the body's initial state id (+964)
  float scale;                                      // +0x068 the juice's create data starts here
  int32_t juiceOwner;                               // +0x06C
  uint32_t modelId;                                 // +0x070
  char16_t name[kCreateNameChars];                  // +0x074 empty for none
  uint32_t props;                                   // +0x0A4
  uint32_t hasOriginalOwnersLabel;                  // +0x0A8
  uint8_t originalOwnersLabel[kLabelBytes];         // +0x0AC
  int32_t transmutedFrom;                           // +0x0B8 1 when it was not transmuted
  float age;                                        // +0x0BC
  uint8_t unknown_0C0[4];                           // +0x0C0
  uint32_t isMature;                                // +0x0C4
  uint8_t unknown_0C8[0x40];                        // +0x0C8 the juice's value data
  float feelings[kCreateFeelings];                  // +0x108
  float health;                                     // +0x148
  uint8_t unknown_14C[4];                           // +0x14C
  uint32_t canMate;                                 // +0x150
  float bodyScale;                                  // +0x154
  uint32_t variantColour;                           // +0x158
  uint32_t isWildcard;                              // +0x15C
  uint32_t wildcardSwitch;                          // +0x160
  float birthTime;                                  // +0x164
  uint32_t readyToProduce;                          // +0x168
  int32_t accessoryBonuses[kBonusSlots];            // +0x16C
  uint32_t happiness;                               // +0x190 the body's +2040
  uint8_t bodyKeys[2][kBodyKeyBytes];               // +0x194 the body's two keys (+4144)
  uint32_t flagWords[2];                            // +0x19C the body's +4112 and +4116
  uint32_t dragonSwitches[kDragonSwitches];         // +0x1A4 the last is the override texture's index
  uint32_t dinosaurSwitches[kDinosaurSwitches];     // +0x1CC the last is the colour index
  uint32_t colour;                                  // +0x1DC the body's +2912
  uint8_t memories[kCreateMemoryBytes];             // +0x1E0 the requirement memories
  uint32_t memoryCount;                             // +0x660
  uint32_t distanceWord;                            // +0x664 the body's distance travelled, whole
  uint32_t ageWord;                                 // +0x668 whole seconds
};

// Native only: the version 2 create params of a mod's custom variant, which end with its name (modding/variants). The game's
// own pinatas have the params above and no more.
inline constexpr uint32_t kCreateModVariantLength = 128;
struct pinataactorDOV2ModCreateParams_s {
  pinataactorDOV2CreateParams_s game;
  char16_t variant[kCreateModVariantLength];  // empty for none
};

static_assert(sizeof(pinataactorAccessoryTypeInTransit_s) == 8 && sizeof(speechbankEntry_s) == 140);
static_assert(sizeof(pinataactorNetSyncCreateParams_s) == 1808 && offsetof(pinataactorNetSyncCreateParams_s, feelings) == 344 && offsetof(pinataactorNetSyncCreateParams_s, memories) == 564);
static_assert(offsetof(pinataactorNetSyncCreateParams_s, dragonSwitches) == 1728 && offsetof(pinataactorNetSyncCreateParams_s, ageWord) == 1804);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinataactorNetSyncUpdateParams_s) == 156 && offsetof(pinataactorNetSyncUpdateParams_s, flag141) == 120);
#endif
static_assert(offsetof(pinataactorDOV1CreateParams_s, bodyState) == 116 && offsetof(pinataactorDOV1CreateParams_s, scale) == 176 && offsetof(pinataactorDOV1CreateParams_s, name) == 220);
static_assert(offsetof(pinataactorDOV1CreateParams_s, opponentId) == 272 && offsetof(pinataactorDOV1CreateParams_s, age) == 300 && offsetof(pinataactorDOV1CreateParams_s, feelings) == 368);
static_assert(offsetof(pinataactorDOV1CreateParams_s, cursorKey) == 432 && offsetof(pinataactorDOV1CreateParams_s, availableForInteraction) == 452 && offsetof(pinataactorDOV1CreateParams_s, happiness) == 516);
static_assert(sizeof(pinataactorDOV2CreateParams_s) == 1644 && offsetof(pinataactorDOV2CreateParams_s, spawnTag) == 40 && offsetof(pinataactorDOV2CreateParams_s, props) == 164 && offsetof(pinataactorDOV2CreateParams_s, feelings) == 264);
static_assert(offsetof(pinataactorDOV2CreateParams_s, canMate) == 336 && offsetof(pinataactorDOV2CreateParams_s, accessoryBonuses) == 364 && offsetof(pinataactorDOV2CreateParams_s, memories) == 480);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinataactorAccessoryMembranes_s) == 20 && sizeof(pinataactorAccessory_s) == 168);
static_assert(offsetof(pinataactorAccessory_s, membranes) == 0x54 && offsetof(pinataactorAccessory_s, switchBitIndex) == 0x68);
static_assert(sizeof(pinataactorSpeechbankInst_s) == 20 && sizeof(pinataactorSpeechPhrase_s) == 40);
#endif

}  // namespace detip::native::pinataactor
