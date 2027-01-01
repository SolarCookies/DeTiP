#pragma once

// generator2, the visitor generator, native (stage 2): the structs the stage 1 generator2 files reach by offset
// (stage 1 game/generator2), on host types.
//
// A generator2Generator_s belongs to a garden scene. Its active list says what it knows of each of the 166 animal
// species (tags 3 to 168); its slot, visit and peek settings decide when a visitor comes and which; its history (the
// "peek" the original allocates with generator2PeekCreate) remembers animals that left so they can come back; its create
// list holds the visitors waiting for their asset bundles. Same field order as the guest, little endian, every guest
// address a Ptr (native_ptr.h), so in 32 bit pointer mode the sizes are the guest's (checked below). Field names are
// the serialisers' where they name them and proposed otherwise; a guest word that holds a flag stays a 32 bit word,
// since several flags hold whatever value a caller passed.

#include <cstddef>
#include <cstdint>

#include "game/anim/anim_event_types.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/requirements/requirements_types.h"
#include "core/native_ptr.h"

namespace detip::native::assetdb {

struct assetDbPackageManagerLoadUnit_s;  // the bundles a visitor loads (472 bytes in the guest)

}  // namespace detip::native::assetdb

namespace detip::native::support {

// supportPinataTimeCtrl_s (36 bytes on the guest): a time control over an anim events timeline
// (game/support/support_pinata/support_pinata_timectrl.cpp): the cycle at the last update, the events, the cycle's
// offset, the owner told of the events, and five flag values the events set. The time control functions use it through
// supportPinataTimeCtrlLayout_s (support_pinata_msg_types.h), which must lay it out the same in both pointer modes: with
// the owner a 32 bit word here, the functions' flags sat 8 bytes further on in 64 bit mode, and a species' calendar
// flag 4 overwrote the next species' tag in the generator's active list.
struct supportPinataTimeCtrl_s {
  float lastCycle;
  Ptr<const anim::animEvent_Common_Structure_s> events;
  float offset;
  Ptr<obj::objInst_s> owner;
  int32_t flags[5];
};

// An event of kind 34 or 35 of a time control's timeline (animEvent_PinataTime_SetFlag and _SetFlagDuration, records of
// the anim events asset, game/anim/anim_event_types.h): sets flag flagId to set at its start (and, for 35, to setOut at
// its end). Both kinds start alike, so both are read through the longer one's structure; setOut only for 35.
using supportPinataTimeCtrlSetFlagEvent_s = anim::animEvent_PinataTime_SetFlagDuration_Structure_s;

inline constexpr uint16_t kTimeCtrlSetFlag = 34;          // sets its flag at its start
inline constexpr uint16_t kTimeCtrlSetFlagStartEnd = 35;  // sets its flag at its start and at its end

}  // namespace detip::native::support

namespace detip::native::generator2 {

// The active list has an entry a species (tags::SpeciesCount(); 166 on the guest, tags 3 to 168, a species being tag - 3;
// docs/native_tags.md 3.3). The base game's first species tag is kept for the converted code that names it.
inline constexpr int32_t kFirstSpeciesTag = 3;
inline constexpr uint32_t kResidentSlots = 2;      // resident requirement memories a species keeps
inline constexpr uint32_t kPlayerLevels = 11;      // the chances of a slot's standard appearance, by player level
inline constexpr uint32_t kStandardLevels = 6;     // a slot's standard player levels
inline constexpr uint32_t kPreferredChances = 5;   // a slot's preferred appear chances
inline constexpr uint32_t kPeekLevels = 10;        // the levels a peek weighs
inline constexpr uint32_t kPeekNameChars = 24;     // the wide characters of a remembered animal's name

// The time control flag a species' calendar sets while it may not visit (stage 1 reads it as the species staying off
// the calendar).
inline constexpr uint32_t kTimeCtrlFlagNoVisit = 0;

// generator2ActivationResidentData_s (8 bytes): requirement memories a species keeps for a resident.
struct generator2ActivationResidentData_s {
  Ptr<requirements::requirementsMemoryUnit_s> memory;
  uint16_t usedByUniqueId;  // the avatar whose memories these are, 0 once let go
  uint8_t unknown_06[2];
};

// generator2ActivationData_s (132 bytes): what the generator knows of one species.
struct generator2ActivationData_s {
  int32_t tag;                      // +0x00 supportPinataTag_e
  uint32_t isUsable;                // +0x04
  int32_t preActiveWait;            // +0x08 a countdown, though the serialiser saves it as a bool
  uint32_t isActivated;             // +0x0C
  uint32_t isAppearancePending;     // +0x10
  uint32_t hasAppeared;             // +0x14
  uint32_t isBlocked;               // +0x18
  uint32_t hasPassedObstacle;       // +0x1C
  uint32_t hasVisited;              // +0x20
  uint32_t hasBeenResident;         // +0x24
  uint32_t hasStartedResidencyReqs; // +0x28
  uint32_t reqsMetEnter;            // +0x2C
  uint32_t visitQuick;              // +0x30
  float beenEatenTimer;             // +0x34
  float diedPenaltyTimer;           // +0x38
  float soldPenaltyTimer;           // +0x3C
  int32_t numResident;              // +0x40
  int32_t numNonResident;           // +0x44
  int32_t animalLevel;              // +0x48 -1 for a species not usable
  int32_t numFailedAttemptsToday;   // +0x4C
  generator2ActivationResidentData_s residentReqData[kResidentSlots];  // +0x50
  support::supportPinataTimeCtrl_s timeCtrl;                           // +0x60 over the species' calendar
};

// generator2ActiveListRuntime_s.
struct generator2ActiveListRuntime_s {
  int32_t checkIdx;  // the species updated next
  int32_t timeCtrlUpdate;
};

// generator2ActiveList_s (21932 bytes on the guest, whose 166 species entries came first in place): every species,
// then the list's own state. Natively the entries are an array of tags::SpeciesCount() made with the list.
struct generator2ActiveList_s {
  Ptr<generator2ActivationData_s> activeData;  // by species index (tags::SpeciesOf), generator2ActiveSpecies walks them
  generator2ActiveListRuntime_s runtime;
  float eatenBoostTime;    // seconds a species' eaten timer gains when one is eaten
  float diedPenaltyTime;   // seconds a species waits after one died
  int32_t totalNonVisitors;  // the animals in the garden not living there that count towards the visitor limit
};

// generator2SlotPlayerLevelChances_s: a chance for each player level.
struct generator2SlotPlayerLevelChances_s {
  int32_t chance[kPlayerLevels];
};

// generator2Slot_s (324 bytes): how a visitor slot picks its visitor.
struct generator2Slot_s {
  float preferredLimit;    // the preferred share of a slot
  float increasedLimit;    // the preferred and increased shares together
  float minAwakeTimeLeft;  // days
  float preferredAppearChances[kPreferredChances];
  float increasedAppearChance;
  int32_t standardPlayerLevels[kStandardLevels];
  generator2SlotPlayerLevelChances_s standardAppearChances[kStandardLevels];
};

// One standard player level of the slot settings.
struct generator2SlotSettingsStandard_s {
  int32_t playerLevel;
  generator2SlotPlayerLevelChances_s chances;
};

// generator2SlotSettings_s: what generator2SlotCreate builds a slot from (names proposed).
struct generator2SlotSettings_s {
  float preferredShare;
  float increasedShare;
  float standardShare;     // only counts towards the total
  int32_t minAwakeMinutes;
  float chances[6];        // the five preferred appear chances and the increased one
  generator2SlotSettingsStandard_s standard[kStandardLevels];
};

// generator2VisitRuntime_s.
struct generator2VisitRuntime_s {
  float timeToNextSlot;
  int32_t currVisitSlot;
};

// generator2Visit_s (32 bytes): when the next visit comes.
struct generator2Visit_s {
  int32_t emptyMeanSlotTime;  // minutes
  int32_t fullMeanSlotTime;   // minutes
  int32_t fullNumAnimals;
  float timeRandomFactor;
  float nightSlotTimeScale;
  float minAwakeTimeLeft;     // days
  generator2VisitRuntime_s runtime;
};

// generator2VisitSettings_s: what generator2GeneratorCreate builds a visit from; as the visit, with the minimum awake
// time in minutes (names proposed).
struct generator2VisitSettings_s {
  int32_t emptyMeanSlotTime;
  int32_t fullMeanSlotTime;
  int32_t fullNumAnimals;
  float timeRandomFactor;
  float nightSlotTimeScale;
  int32_t minAwakeMinutes;
};

// generator2Peek_s (44 bytes): the chance a slot also creates an animal by level, and the weight of each level. The
// generator copies it from its settings.
struct generator2Peek_s {
  float peekChance;
  int32_t levelChances[kPeekLevels];
};

// generator2PeekAnimalInfo_s (60 bytes): an animal that left, remembered so it can come back.
struct generator2PeekAnimalInfo_s {
  float timestampPlayedSecs;  // the played seconds it left at, -1 for a free entry
  char16_t userDefinedName[kPeekNameChars];
  float creationPlayedTime;
  uint8_t wildcard;           // bit 7 isWildcard, bits 0 to 6 wildcardSwitchId (the high byte of a guest half word)
  int8_t variantColour;       // negative for none
  uint8_t unknown_3A[2];
};

// generator2History_s (36 bytes, the original's "previousResident"): the animals that left, maxEntriesPerAnimalClass
// entries for each species in a row.
struct generator2History_s {
  ds::dsList2_s animalInfoList;  // of generator2PeekAnimalInfo_s
  int32_t maxEntriesPerAnimalClass;
  float fullClassReplacementProbability;  // the chance an animal still gets remembered when its entries are full
  float returningAnimalProbability;       // the chance a new visitor is one remembered
  float timeDelayPlayedSecs;              // the played seconds an entry must be old to come back
};

// generator2HistorySettings_s: what generator2PeekCreate builds a history from (names proposed).
struct generator2HistorySettings_s {
  float returningAnimalProbability;
  int32_t maxEntriesPerAnimalClass;  // scaled by the scene's peek entry scale
  float fullClassReplacementProbability;
  int32_t days;
  int32_t hours;
};

// A create list block (20 bytes): a visitor waiting for its bundles (names proposed).
struct generator2CreateListUnit_s {
  uint8_t unknown_00[4];
  int32_t tag;
  uint32_t kind;  // 0 a plain visitor, 1 walking on, 2 peeking, 4 a starting animal (dropped in)
  uint8_t unknown_0C[4];
  Ptr<asset::assetDbPackageManagerLoadUnit_s> loadUnit;
};

// generator2GeneratorRuntime_s.
struct generator2GeneratorRuntime_s {
  int32_t slotsUsedToday;
  float timeToNextSlot;
  int32_t tickRequirementsThisFrame;  // -1 for all species every frame, else 1 on the frames that tick them all
  float tutorialTimeToNextWorm;
  float tutorialTimeToNextSlot;
  float tutorialTimeToResidentCheck;  // also the 20 seconds a visit sets
};

// generator2Generator_s (96 bytes).
struct generator2Generator_s {
  int32_t sceneId;  // appSceneId_e; 33 and 34 are the tutorial's scenes
  Ptr<generator2ActiveList_s> activeList;
  Ptr<generator2Slot_s> slotMan;
  Ptr<generator2Peek_s> peekMan;
  Ptr<generator2Visit_s> visitMan;
  Ptr<generator2History_s> historyMan;
  int32_t startingAnimalsSlots;  // slots that open at once
  int32_t startingAnimalsCreate;
  int32_t maximumStartingAnimals;
  int32_t animalsWaitingForBundle;
  int32_t maxSlotsPerDay;
  int32_t emptyMeanSlotTime;  // minutes
  int32_t fullMeanSlotTime;   // minutes
  int32_t fullNumAnimals;
  float timeRandomFactor;
  float nightSlotTimeScale;
  float tutorialWormSlotTime;
  generator2GeneratorRuntime_s runtime;
  Ptr<ds::dsList_s> createList;  // of generator2CreateListUnit_s
};

// generator2GeneratorSettings_s: what generator2GeneratorCreate builds a generator from (names proposed).
struct generator2GeneratorSettings_s {
  int32_t startingAnimals;  // the tutorial's
  int32_t maxSlotsPerDay;
  int32_t emptyMeanSlotTime;
  int32_t fullMeanSlotTime;
  int32_t fullNumAnimals;
  float timeRandomFactor;
  float nightSlotTimeScale;
  int32_t eatenBoostMinutes;
  int32_t diedPenaltyMinutes;
  float tutorialWormSlotTime;
};

// The two word query messages the generator sends (objMsg_s of ids 646 and 659, 12 bytes by the message table at
// 0x820EA0FC): the id, what is asked about, and the answer the handler fills in.
struct generator2QueryMsg_s {
  obj::objMsg_s header;
  uint32_t subject;
  uint32_t answer;
};

static_assert(sizeof(support::supportPinataTimeCtrlSetFlagEvent_s) == 28);
static_assert(sizeof(generator2SlotPlayerLevelChances_s) == 44 && sizeof(generator2Slot_s) == 324 && sizeof(generator2SlotSettingsStandard_s) == 48);
static_assert(sizeof(generator2SlotSettings_s) == 328 && sizeof(generator2Visit_s) == 32 && sizeof(generator2VisitSettings_s) == 24);
static_assert(sizeof(generator2Peek_s) == 44 && sizeof(generator2PeekAnimalInfo_s) == 60 && sizeof(generator2HistorySettings_s) == 20);
static_assert(sizeof(generator2GeneratorRuntime_s) == 24 && sizeof(generator2GeneratorSettings_s) == 40 && sizeof(generator2QueryMsg_s) == 12);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(support::supportPinataTimeCtrl_s) == 36 && sizeof(generator2ActivationResidentData_s) == 8);
// The active list is the guest's (21932 bytes, runtime at 21912, totalNonVisitors at 21928) with its 166 species
// entries in place (21912 bytes) made a pointer to the entries.
inline constexpr size_t kGuestActiveEntriesBytes = 166 * sizeof(generator2ActivationData_s);
static_assert(sizeof(generator2ActivationData_s) == 132 && kGuestActiveEntriesBytes == 21912 && sizeof(generator2ActiveList_s) == 21932 - kGuestActiveEntriesBytes + 4);
static_assert(offsetof(generator2ActiveList_s, runtime) == 21912 - kGuestActiveEntriesBytes + 4 && offsetof(generator2ActiveList_s, totalNonVisitors) == 21928 - kGuestActiveEntriesBytes + 4);
static_assert(sizeof(generator2History_s) == 36 && sizeof(generator2CreateListUnit_s) == 20 && sizeof(generator2Generator_s) == 96);
static_assert(offsetof(generator2Generator_s, runtime) == 68 && offsetof(generator2Generator_s, createList) == 92);
#endif

}  // namespace detip::native::generator2
