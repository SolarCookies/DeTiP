#pragma once

// pinatajuice, native (stage 2): the structures of a pinata's juice (stage 1 game/pinatajuice/) on host data: the
// juice every pinata thing carries (pinatajuiceInst_s, 840 bytes, at +2420 of a pinata avatar), its float icons,
// colour, rotation, relations, value and pickup blocks, and the assets and records the juice reads (its expression
// params, its speech events and the create data its net sync unpacks).
//
// Stage 1 reads all of these by offset. The names are the PDB's (the beta build's pinatajuiceInst_s, 752 bytes) and the
// retail serialisers', the retail only fields keep stage 1's descriptions, and the rest are unknown_ fields. Every
// guest address is a Ptr and every guest function pointer a Fn (native_ptr.h), so in 32 bit pointer mode the sizes and
// offsets are the guest's (checked below).

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/avatar/avatar_types.h"  // avatar::avatarExpressionParams_s
#include "game/ds/ds_types.h"
#include "game/requirements/requirements_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbTexture_s;  // an opened texture asset

}  // namespace detip::native::db

namespace detip::native::garden {

struct gardenMain_s;  // the garden a juice belongs to (gardenMainWorkspace_s), its scene at +0

}  // namespace detip::native::garden

namespace detip::native::stats {

struct statsManagerUnit_s;  // one loaded stats asset (stats_types.h)

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataTagGroup_Unit_s;  // an opened tag group asset
struct supportPinataLabelRawData_s;   // a label's raw texture data

}  // namespace detip::native::support

namespace detip::native::game {

// gameIdComplete_s (stage 1 game/game/game_types.h): an object's id across the network and saves, laid out here
// until the game module is native. The pinata code copies it as 6 bytes and tests it field by field.
struct gameIdComplete_s {
  uint16_t id;         // +0x00 1..0x1FFE, 0 for none
  uint8_t key;         // +0x02 0xFF for a local object, else the remote machine it came from
  uint8_t save;        // +0x03 bumped every time the id is saved
  uint8_t index;       // +0x04 the live session the id belongs to
  uint8_t unknown_05;  // +0x05
};

static_assert(sizeof(gameIdComplete_s) == 6);

// The key of no id, as the juice clears one: id 0, key 0xFF, save and index 0.
inline constexpr uint8_t kGameIdKeyNone = 0xFF;

}  // namespace detip::native::game

namespace detip::native::pinatajuice {

using game::gameIdComplete_s;

// The icons that can float above a pinata, its value's bonuses and multipliers, and the characters of its name.
inline constexpr uint32_t kFloatIconCount = 40;
inline constexpr uint32_t kValueBonusCount = 6;
inline constexpr uint32_t kValueMultiplierCount = 9;
inline constexpr uint32_t kUserDefinedNameChars = 24;

// The bytes of an assetId_s, of an animation id (an assetId_s and 8 more bytes), and of an aid text buffer.
inline constexpr uint32_t kAidSize = 8;
inline constexpr uint32_t kAnimIdSize = 16;
inline constexpr uint32_t kAidTextSize = 128;

// The expressions an expression params asset names, and the first of the avatar parameters' expressions they fill (the
// first is the avatar's own).
inline constexpr uint32_t kExpressionAnimCount = 9;
inline constexpr uint32_t kFirstJuiceExpression = 1;

// pinatajuiceFloatIcons_s (pinatajuiceFloatIcons_Serialise, 352 bytes): the icon assets, their fades and the tick's
// state.
struct pinatajuiceFloatIcons_s {
  Ptr<db::dbTexture_s> units[kFloatIconCount];  // +0x000 the icon assets, null when not opened
  float unitsAlpha[kFloatIconCount];            // +0x0A0 each icon's fade, 0 to 1
  int32_t highestPriority;                      // +0x140 the icon to show, -1 once taken
  int32_t prevHighestPriority;                  // +0x144 the icon shown last tick
  int32_t fadesHaveCompleted;                   // +0x148 every fade has settled
  uint32_t justForFunEnabled;                   // +0x14C the requirement icons show
  uint32_t isBaseJointOverrideActive;           // +0x150 the icons sit on the head joint
  uint32_t pulseActive;                         // +0x154 icon 10 pulses
  float pulseSpeed;                             // +0x158
  uint8_t unknown_15C[4];
};

// pinatajuiceImpacts_s (pinatajuiceImpacts_Serialise).
struct pinatajuiceImpacts_s {
  float timer;
  int32_t successiveHits;
};

// pinatajuiceColour_s (pinatajuiceColour_Serialise, 24 bytes): the tint the juice gives its avatar.
struct pinatajuiceColour_s {
  uint32_t rgb;                 // +0x00 RGBA, its low byte the alpha
  float alpha;                  // +0x04 the alpha's scale
  float persistentAlphaScalar;  // +0x08 0.4 for an owned pinata that is no actor, else 1
  float blend;                  // +0x0C the brightness, as a byte in the tint
  uint32_t useOpaqueDithering;  // +0x10 the avatar is tinted whatever the alpha
  uint32_t persistentRGB;       // +0x14
};

// pinatajuiceRotate_s (pinatajuiceRotate_Serialise): how the juice turns its avatar.
struct pinatajuiceRotate_s {
  int32_t axis;        // +0x00 in quarter turns
  uint32_t flags;      // +0x04 0 when not turning; 1 turns backwards, 4 settles on the axis
  float rotRate;       // +0x08 quarter turns a second while stepping round
  float autoRotRate;   // +0x0C half turns a second while settling
};

// pinatajuiceRelationsUnit_s (12 bytes): a resolved relation. The serialiser names +4 the owner and +8 the relative.
struct pinatajuiceRelationsUnit_s {
  uint32_t type;                       // pinatajuiceRelationType
  Ptr<avatar::avatarInst_s> owner;
  Ptr<avatar::avatarInst_s> relative;
};

// pinatajuiceRelationsSaveUnit_s (16 bytes): a relation as saved, by game ids.
struct pinatajuiceRelationsSaveUnit_s {
  uint32_t type;
  gameIdComplete_s ownerId;     // +0x04
  gameIdComplete_s relativeId;  // +0x0A
};

// The relation types, the index into the added and removed tables.
enum pinatajuiceRelationType : uint32_t {
  kRelationEgg = 0,
  kRelationBaby = 1,
  kRelationTwin = 2,
  kRelationParent = 3,
  kRelationTypeCount = 4,
};

// pinatajuiceRelations_s: the resolved relations (12 byte blocks) and the saved ones still waiting for their game ids
// (16 byte blocks).
struct pinatajuiceRelations_s {
  Ptr<ds::dsList_s> units;
  Ptr<ds::dsList_s> saveUnits;
};

// pinatajuiceRuntime_s: what the kind has animations for (meSetupHasFlags) and how far its jumps move it.
struct pinatajuiceRuntime_s {
  uint32_t hasFlagsTo;
  float runOutDistance;
};

// The carrier of a juice (pinatajuiceInst_s._pickup.pickedUpBy) and the avatar it is picking up.
struct pinatajuiceCarrier_s {
  Ptr<avatar::avatarInst_s> avatar;  // found from the id the first time it is asked for
  gameIdComplete_s id;
  uint8_t unknown_0A[2];
};

// pinatajuiceInst_s._pickup (36 bytes in retail): who carries the pinata and what it picks up.
struct pinatajuicePickup_s {
  pinatajuiceCarrier_s pickedUpBy;  // +0x00
  uint32_t oldDeflectMask;          // +0x0C the avatar's deflect mask while it is carried (0x40000000 when none)
  uint32_t hitResolverDisabled;     // +0x10 the carrier's hit resolver was disabled (retail)
  pinatajuiceCarrier_s pickingUp;   // +0x14
  float offset;                     // +0x20 the carry time
};

// pinatajuiceValueExtra_s (pinatajuiceValueExtra_Serialise, 60 bytes in retail): the bonuses added to the value and the
// multipliers it is scaled by.
struct pinatajuiceValueExtra_s {
  int32_t add[kValueBonusCount];
  float multiply[kValueMultiplierCount];
};

// The juice's display (44 bytes): what the info display shows of it. The serialiser names the fields it saves.
struct pinatajuiceDisplay_s {
  uint32_t shown;          // +0x00 "showName"
  int32_t nameIndex;       // +0x04 -1 for a pinata whose name nobody shows
  uint32_t unknown_08;
  uint32_t showMeter;      // +0x0C
  int32_t unknown_10;      // -1 when unset
  int32_t meterMin;        // +0x14
  int32_t meterMax;        // +0x18
  uint32_t showList;       // +0x1C
  int32_t maxListItems;    // +0x20
  int32_t unknown_24;      // -1 when unset
  int32_t unknown_28;      // -1 when unset
};

// supportPinataActorInteractionCtrl_s (16 bytes): two entries of a session key and a word.
struct pinatajuiceInteractionEntry_s {
  uint8_t key;
  uint8_t unknown_01[3];
  uint32_t value;
};

struct pinatajuiceInteractionCtrl_s {
  pinatajuiceInteractionEntry_s entries[2];
};

// An expression params asset (aid_expression_pinata_bodyparams_<name>), the one a pinata kind's stats name, the data
// assetManOpen gives for it: the beta PDB's pinatajuiceExpressionParams_s. Built by the expression loader
// (assets/loaders/expression.cpp) from content/expression/<name>.json, written by the installer's expression
// converter (docs/native_install.md 10.4): each member by its name. The range of seconds between speech variations
// (GabbleTime), then the nine expressions an avatar may show, four moods and five mouth shapes (visemes), each its
// expression database asset and blend time.
struct pinatajuiceExpressionParamsGabbleTime_s {
  float flMin;
  float flMax;
};

struct pinatajuiceExpressionParams_s {
  pinatajuiceExpressionParamsGabbleTime_s GabbleTime;
  avatar::avatarExpressionParams_s strExpressionHappy;
  avatar::avatarExpressionParams_s strExpressionSad;
  avatar::avatarExpressionParams_s strExpressionAngry;
  avatar::avatarExpressionParams_s strExpressionSurprised;
  avatar::avatarExpressionParams_s strVisemeClosed;
  avatar::avatarExpressionParams_s strVisemeO;
  avatar::avatarExpressionParams_s strVisemeM;
  avatar::avatarExpressionParams_s strVisemeE;
  avatar::avatarExpressionParams_s strVisemeA;
};

// The nine expressions in the order the avatar takes them, and their names (the json's fields).
inline constexpr avatar::avatarExpressionParams_s pinatajuiceExpressionParams_s::* kExpressionParams[kExpressionAnimCount] = {
    &pinatajuiceExpressionParams_s::strExpressionHappy, &pinatajuiceExpressionParams_s::strExpressionSad, &pinatajuiceExpressionParams_s::strExpressionAngry,
    &pinatajuiceExpressionParams_s::strExpressionSurprised, &pinatajuiceExpressionParams_s::strVisemeClosed, &pinatajuiceExpressionParams_s::strVisemeO,
    &pinatajuiceExpressionParams_s::strVisemeM, &pinatajuiceExpressionParams_s::strVisemeE, &pinatajuiceExpressionParams_s::strVisemeA,
};
inline constexpr const char* kExpressionParamNames[kExpressionAnimCount] = {
    "strExpressionHappy", "strExpressionSad", "strExpressionAngry", "strExpressionSurprised", "strVisemeClosed", "strVisemeO", "strVisemeM", "strVisemeE", "strVisemeA",
};
static_assert(sizeof(avatar::avatarExpressionParams_s) == kAnimIdSize && kFirstJuiceExpression + kExpressionAnimCount == avatar::kExpressions);

// One event of a speech (the json's events[i]): what it picks over a time range of the speech.
struct pinatajuiceSpeechEvent_s {
  int32_t type;   // 1 picks a mouth animation, 2 an expression
  float from;     // the time into the speech the event starts
  float to;
  uint32_t anim;  // the animation's index in its table
};

// pinatajuiceSpeech_s: an open speech events asset (aid_misc_pinata_speechevents_*), the data assetManOpen gives for
// it (docs/native_install.md 10.4, Misc as native records): its events in order. On the console the events were
// records linked by their size, ended by one of type 0; natively the end is not an event.
struct pinatajuiceSpeech_s {
  std::vector<pinatajuiceSpeechEvent_s> events;
};

// The speech events of a juice (+772).
struct pinatajuiceSpeechEvents_s {
  uint32_t talking;                                    // +0x00
  Ptr<const pinatajuiceExpressionParams_s> expression;  // +0x04 opened from the stats at construction
  Ptr<const pinatajuiceSpeech_s> speech;                // +0x08 the speech asset, while it talks
  float timer;                                          // +0x0C seconds to the next variation
  int32_t variation;                                    // +0x10 0 to 5
  float time;                                           // +0x14 seconds into the speech
  uint32_t statusLocked;                                // +0x18 the status no longer rises
  uint32_t unknown_1C[2];
};

// The functions a juice calls on its avatar (+0x1A4 to +0x1C8), which each class sets to its own through the setters of
// pinatajuice_inst_fields.h: whether the avatar could stand at a position, whether it may be placed there, an impact (and
// a hard one) from another avatar, the avatar moved, its A star occupancy changed, the scene inserting it (with whether
// it shows), and what its info display asks: the meter's value, a list's change and its entry at an index.
using pinatajuiceSurfaceCheckFunc = uint32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
using pinatajuicePlaceCheckFunc = uint32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
using pinatajuiceOnImpactFunc = void (*)(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
using pinatajuiceAdjustOccupancyFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t affect);
using pinatajuiceOnInsertFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t visible);
using pinatajuiceGetMeterValueFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceListChangedFunc = void (*)(avatar::avatarInst_s* avatar, void* entry, uint32_t added);
using pinatajuiceListEntryFunc = void* (*)(avatar::avatarInst_s* avatar, uint32_t index);

// pinatajuiceInst_s (840 bytes in retail: a pinata avatar's juice at +2420 runs to its +3260).
// A property (pinatajuiceInst_s.props) of a pinata that counts for the achievement Famous Pinata when it leaves a crate.
inline constexpr uint32_t kJuiceFamous = 1u << 26;

struct pinatajuiceInst_s {
  int32_t tag;                                             // +0x000 supportPinataTag_e
  int32_t tagClass;                                        // +0x004 supportPinataTagClass_e
  Ptr<garden::gardenMain_s> garden;                        // +0x008 its +0 is the scene
  float creationPlayedTime;                                // +0x00C
  float age;                                               // +0x010
  int32_t breedingReqPts;                                  // +0x014
  uint32_t tame;                                           // +0x018 0 for a pest
  int32_t owner;                                           // +0x01C pinatajuice_Owner_e
  int32_t modelVersionId;                                  // +0x020
  int32_t tagBeforeTransmute;                              // +0x024 set to 1 at construction; 1 when the player directs it
  uint32_t isSubjectOfSpecialAbility;                      // +0x028
  float health;                                            // +0x02C
  Ptr<stats::statsManagerUnit_s> statsUnit;                // +0x030
  Ptr<requirements::requirementsManagerUnit_s> requirementsUnit;  // +0x034
  Ptr<support::supportPinataTagGroup_Unit_s> reactionUnit;  // +0x038
  Ptr<avatar::avatarInst_s> avatar;                        // +0x03C
  pinatajuiceFloatIcons_s floaticons;                      // +0x040
  float gameScale;                                         // +0x1A0
  Fn<pinatajuiceSurfaceCheckFunc> surfaceCheck;            // +0x1A4 the sweets' says whether it can be eaten
  Fn<pinatajuicePlaceCheckFunc> placeCheck;                // +0x1A8 null leaves the A star graph alone
  Fn<pinatajuiceOnImpactFunc> onImpact;                    // +0x1AC
  Fn<pinatajuiceOnImpactFunc> onImpactHard;                // +0x1B0
  Fn<pinatajuiceSetXZFunc> onSetXZ;                        // +0x1B4
  Fn<pinatajuiceAdjustOccupancyFunc> adjustOccupancy;      // +0x1B8
  Fn<pinatajuiceOnInsertFunc> onInsert;                    // +0x1BC
  Fn<pinatajuiceGetMeterValueFunc> getMeterValue;          // +0x1C0
  Fn<pinatajuiceListChangedFunc> listChanged;              // +0x1C4
  Fn<pinatajuiceListEntryFunc> listEntry;                  // +0x1C8
  uint32_t props;                                          // +0x1CC
  pinatajuiceImpacts_s impacts;                            // +0x1D0
  pinatajuiceImpacts_s projectileImpacts;                  // +0x1D8
  pinatajuiceColour_s colour;                              // +0x1E0
  pinatajuiceRotate_s rotate;                              // +0x1F8
  Ptr<uint32_t> abilities;                                 // +0x208 actionAbilities_s: a word per ability
  Ptr<uint8_t> actions;                                    // +0x20C actionInterface_s: 23 groups of 16 actions of 16 bytes
  Ptr<avatar::avatarInst_s> creator;                       // +0x210 cleared when that avatar goes
  pinatajuiceRelations_s juiceRelations;                   // +0x214
  pinatajuiceRuntime_s runtime;                            // +0x21C
  pinatajuicePickup_s pickup;                              // +0x224
  int32_t basicValue;                                      // +0x248
  pinatajuiceValueExtra_s extraValueBreakdown;             // +0x24C
  Ptr<requirements::requirementsMemoryUnit_s> memoryRequirements;  // +0x288
  uint32_t isAffectingAStar;                               // +0x28C nonzero while the pinata shows in its scene
  uint32_t dontAffectAStarUponInsert;                      // +0x290
  uint32_t isAffectingDiggableSurface;                     // +0x294
  pinatajuiceDisplay_s display;                            // +0x298
  Ptr<char16_t> userDefinedName;                           // +0x2C4 kUserDefinedNameChars wide characters, made on first use
  uint32_t renamedByUser;                                  // +0x2C8
  uint32_t nameColour;                                     // +0x2CC
  Ptr<void> labelTexOverride;                              // +0x2D0 glModelTexOverride_s
  uint32_t labelIsPlayerLabel;                             // +0x2D4
  Ptr<support::supportPinataLabelRawData_s> originalOwnersLabelData;  // +0x2D8
  uint32_t interactionPossible;                            // +0x2DC
  uint8_t lastDirectedBy;                                  // +0x2E0 the session key of the box that last directed it
  uint8_t sessionKey;                                      // +0x2E1
  gameIdComplete_s opponentId;                             // +0x2E2
  pinatajuiceInteractionCtrl_s interactionCtrl;            // +0x2E8
  Ptr<ds::dsList_s> drinkSourceList;                       // +0x2F8
  int32_t dropOnLanding;                                   // +0x2FC the avatar is sent dropped (279) when it lands
  int32_t selectOnLanding;                                 // +0x300 the avatar is sent 300 when it lands
  pinatajuiceSpeechEvents_s speechevents;                  // +0x304
  int32_t highestReportedStatus;                           // +0x328 pinatajuiceStatus_e
  uint8_t globalId[16];                                    // +0x32C gameGlobalId_s, random
  Ptr<avatar::avatarInst_s> objToNotifyOnSceneInsert;      // +0x33C
  uint32_t isFlagged;                                      // +0x340
  Ptr<db::dbTexture_s> flaggedIcon;                        // +0x344
};

// The functions the relation types call when a relation is added (0x82BBBE34: with the unit's relative, then its owner)
// and when its avatar is removed (0x82BBBE44).
using pinatajuiceRelationAddedFunc = void (*)(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* relative, avatar::avatarInst_s* owner);
using pinatajuiceRelationRemovedFunc = void (*)(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* avatar);

// What the relation callbacks of dsListIterateAll count or gather: the relation type asked for, the answer, and the
// juice whose avatar a following baby follows.
struct pinatajuiceRelationQuery_s {
  uint32_t type;
  uint32_t result;
  Ptr<pinatajuiceInst_s> juice;
};

// The check a requirement type has for its float icon (0x82BBC350): it may leave the icon's aid, and answers nonzero
// when it does.
using pinatajuiceReqIconFunc = uint32_t (*)(const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid);

// The juice common params asset ("juicecommonparams"): the rotation rates every juice starts with.
struct pinatajuiceCommonParams_s {
  float rotRate;
  float autoRotRate;
};

// pinatajuiceCreateParams_s: what a juice is made from (the create params of its avatar, +456 of them).
struct pinatajuiceCreateParams_s {
  int32_t tag;                                // +0x00
  float creationPlayedTime;                   // +0x04
  float age;                                  // +0x08
  int32_t owner;                              // +0x0C
  Ptr<avatar::avatarInst_s> creator;          // +0x10
  Ptr<avatar::avatarInst_s> pickedUpBy;       // +0x14
  Ptr<avatar::avatarInst_s> pickingUp;        // +0x18
  float gameScale;                            // +0x1C
};

// The parts of the unpacked net create data the extra value functions read, laid out as far as they reach (the packers
// own the rest): the version 1 (pinatajuiceDOV1CreateData_s), version 2 (pinatajuiceDOV2CreateData_s) and current
// (pinatajuiceCreateData_s) layouts.
struct pinatajuiceDOV1CreateData_s {
  uint8_t unknown_00[132];
  int32_t bonuses[4];       // +0x84
  uint8_t unknown_94[8];
  float multipliers[5];     // +0x9C
};

struct pinatajuiceDOV2CreateData_s {
  uint8_t unknown_00[96];
  int32_t basicValue;                     // +0x60
  int32_t bonuses[kValueBonusCount];      // +0x64
  float multipliers[kValueMultiplierCount];  // +0x7C
};

struct pinatajuiceCreateData_s {
  uint8_t unknown_00[156];
  int32_t basicValue;                     // +0x9C
  int32_t bonuses[kValueBonusCount];      // +0xA0
  float multipliers[kValueMultiplierCount];  // +0xB8
};

static_assert(sizeof(pinatajuiceImpacts_s) == 8 && sizeof(pinatajuiceColour_s) == 24 && sizeof(pinatajuiceRotate_s) == 16 && sizeof(pinatajuiceRuntime_s) == 8);
static_assert(sizeof(pinatajuiceRelationsSaveUnit_s) == 16 && offsetof(pinatajuiceRelationsSaveUnit_s, relativeId) == 10);
static_assert(sizeof(pinatajuiceValueExtra_s) == 60 && sizeof(pinatajuiceDisplay_s) == 44 && sizeof(pinatajuiceInteractionCtrl_s) == 16);
static_assert(sizeof(pinatajuiceExpressionParams_s) == 152);
static_assert(offsetof(pinatajuiceDOV1CreateData_s, bonuses) == 132 && offsetof(pinatajuiceDOV1CreateData_s, multipliers) == 156);
static_assert(offsetof(pinatajuiceDOV2CreateData_s, basicValue) == 96 && offsetof(pinatajuiceDOV2CreateData_s, bonuses) == 100 && offsetof(pinatajuiceDOV2CreateData_s, multipliers) == 124);
static_assert(offsetof(pinatajuiceCreateData_s, basicValue) == 156 && offsetof(pinatajuiceCreateData_s, bonuses) == 160 && offsetof(pinatajuiceCreateData_s, multipliers) == 184);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinatajuiceFloatIcons_s) == 352 && sizeof(pinatajuiceRelationsUnit_s) == 12 && sizeof(pinatajuiceRelations_s) == 8);
static_assert(sizeof(pinatajuiceCarrier_s) == 12 && sizeof(pinatajuicePickup_s) == 36 && sizeof(pinatajuiceSpeechEvents_s) == 36);
static_assert(sizeof(pinatajuiceCreateParams_s) == 32);
static_assert(sizeof(pinatajuiceInst_s) == 840);
static_assert(offsetof(pinatajuiceInst_s, avatar) == 60 && offsetof(pinatajuiceInst_s, floaticons) == 64 && offsetof(pinatajuiceInst_s, gameScale) == 416);
static_assert(offsetof(pinatajuiceInst_s, onImpact) == 428 && offsetof(pinatajuiceInst_s, onSetXZ) == 436 && offsetof(pinatajuiceInst_s, onInsert) == 444);
static_assert(offsetof(pinatajuiceInst_s, props) == 460 && offsetof(pinatajuiceInst_s, colour) == 480 && offsetof(pinatajuiceInst_s, rotate) == 504);
static_assert(offsetof(pinatajuiceInst_s, abilities) == 520 && offsetof(pinatajuiceInst_s, juiceRelations) == 532 && offsetof(pinatajuiceInst_s, runtime) == 540);
static_assert(offsetof(pinatajuiceInst_s, pickup) == 548 && offsetof(pinatajuiceInst_s, basicValue) == 584 && offsetof(pinatajuiceInst_s, extraValueBreakdown) == 588);
static_assert(offsetof(pinatajuiceInst_s, memoryRequirements) == 648 && offsetof(pinatajuiceInst_s, display) == 664 && offsetof(pinatajuiceInst_s, userDefinedName) == 708);
static_assert(offsetof(pinatajuiceInst_s, lastDirectedBy) == 736 && offsetof(pinatajuiceInst_s, opponentId) == 738 && offsetof(pinatajuiceInst_s, interactionCtrl) == 744);
static_assert(offsetof(pinatajuiceInst_s, drinkSourceList) == 760 && offsetof(pinatajuiceInst_s, speechevents) == 772 && offsetof(pinatajuiceInst_s, highestReportedStatus) == 808);
static_assert(offsetof(pinatajuiceInst_s, globalId) == 812 && offsetof(pinatajuiceInst_s, objToNotifyOnSceneInsert) == 828 && offsetof(pinatajuiceInst_s, flaggedIcon) == 836);
#endif

}  // namespace detip::native::pinatajuice
