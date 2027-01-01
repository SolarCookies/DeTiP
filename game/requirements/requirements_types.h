#pragma once

// requirements, native (stage 2): the structures of the requirements module (the structs stage 1 declares at the top
// of stage 1 game/requirements/requirements_manager.cpp and requirements_memory.cpp) on host data: what an object
// remembers, the requirement assets of a tag, the module's workspace and the requirement record itself.
//
// The memories, the manager and the workspace keep the guest structures' names, fields and order (beta PDB names,
// retail sizes), little endian, with every guest address a Ptr, so in 32 bit pointer mode their sizes and offsets are
// the guest's (checked below).
//
// A requirement asset (type reqspinata, docs/native_install.md 10.4) is a program: tests and the logic between them,
// evaluated in order. Its native record is its entries, one reqAnimal_Structure_s each, in order and in one block
// (the data assetManOpen gives is the first entry), the last one the End entry (type 0) that ends the program, as on
// the console. An entry is its test and that test's operands as named fields: the beta PDB's
// reqAnimal_<Test>_Structure_s members, laid out for the host (a tag is its 32 bit number, an asset id the eight bytes
// native modules keep). The reqspinata loader fills them by name from content/reqspinata/<name>.json, and the readers
// step through the entries one record at a time; nothing reads a requirement by guest offset.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "core/native_ptr.h"

namespace detip::native::requirements {

// requirementsMemory_s: one remembered event (requirementsMemoryAdd, 82536490, fills 36 bytes; retail adds extra).
struct requirementsMemory_s {
  int32_t eventId;  // requirementsEvents_e
  int32_t tag;      // supportPinataTag_e
  int32_t value;
  int32_t level;
  int32_t size;
  int32_t count;
  int32_t thisVisit;
  int32_t state;  // supportPinataState_e
  int32_t extra;  // retail only (the variant)
};

// requirementsMemorySearch_s: what requirementsMemoryAdd looks for. A 0 state or extra matches any.
struct requirementsMemorySearch_s {
  int32_t eventId;
  int32_t tag;
  int32_t value;
  int32_t level;
  int32_t size;
  int32_t state;
  int32_t extra;
};

// requirementsMemoryUnit_s: an object's memories, a list of requirementsMemory_s blocks.
struct requirementsMemoryUnit_s {
  Ptr<ds::dsList_s> memory;
};

// ---------------------------------------------------------------------------------------------------------------------
// The requirement record
// ---------------------------------------------------------------------------------------------------------------------

// The tests an entry can be (requirementsAnimal_e, the index into the test tables). The beta's names; 40 to 43 are
// retail only (RequirementsIdStrings, 0x82BA6ED8, names them).
enum reqAnimalType : uint32_t {
  kEntryEnd = 0,  // reqAnimal_Null: ends the program
  kEntryTimeIsBetween = 1,
  kEntryDoesNotJustComeIn = 2,
  kEntrySectionBegin = 3,  // reqAnimal_BeginSection
  kEntrySectionEnd = 4,    // reqAnimal_EndSection
  kEntryLogicalAnd = 5,
  kEntryLogicalOr = 6,
  kEntryLogicalNot = 7,
  kEntryGardenSurfaceCoverMultipleTagGroup = 8,
  kEntryPlayerHasAttainedLevel = 9,
  kEntryTargetIsOfType = 10,
  kEntryTargetIsLogicallySmaller = 11,
  kEntryTargetIsLogicallyLarger = 12,
  kEntryTargetIsOfClass = 13,
  kEntryGardenContainsTagGroup = 14,
  kEntryPlayerPoints = 15,
  kEntryPlayerHasAward = 16,
  kEntryPlayerHasCredits = 17,
  kEntryActorHasEatenRequiredAmountOfAvatars = 18,
  kEntryGardenHasEnoughSpace = 19,
  kEntryInsertRequirementAsset = 20,
  kEntryAnimalHasAccessory = 21,
  kEntryAnimalCheckEvents = 22,
  kEntryGameTimeReached = 23,
  kEntryGamePlayTimeReached = 24,
  kEntryGardenSurfaceCoverSingle = 25,
  kEntryGardenValue = 26,
  kEntryGardenSurfaceCoverMultiple = 27,
  kEntryPlayerHasEvent = 28,
  kEntryTargetIsOfTagGroup = 29,
  kEntryPlayerHasAwardFilter = 30,
  kEntryPlayerHasStat = 31,
  kEntryAnimalGeneratorFlagSet = 32,
  kEntryLocalPlayerPoints = 33,
  kEntryLocalPlayerHasAttainedLevel = 34,
  kEntryPlayerIsClient = 35,
  kEntryLocalPlayerHasCredits = 36,
  kEntryLocalGamePlayTimeReached = 37,
  kEntryCurrentGardenIsOfType = 38,
  kEntryDummy = 39,
  kEntryOnlineGamePlayTimeReached = 40,
  kEntryCouchSocialGamePlayTimeReached = 41,
  kEntrySelfIsOfTag = 42,
  kEntryLearntTrick = 43,
  kEntryTypes = 44,  // also what the evaluator holds before a test ran
};

// The name of each test (RequirementsIdStrings, 0x82BA6ED8): the key of its lines in the requirement texts, and the
// "test" of an entry in the installed json.
inline constexpr const char* kRequirementTestNames[kEntryTypes] = {
    "Null", "TimeIsBetween", "DoesNotJustComeIn", "BeginSection", "EndSection", "And", "Or", "Not", "GardenSurfaceCoverMultipleTagGroup", "PlayerHasAttainedLevel",
    "TargetIsOfType", "TargetIsLogicallySmaller", "TargetIsLogicallyLarger", "TargetIsOfClass", "GardenContainsTagGroup", "PlayerPoints", "PlayerHasAward",
    "PlayerHasCredits", "ActorHasEatenRequiredAmountOfAvatars", "GardenHasEnoughSpace", "InsertRequirementAsset", "AnimalHasAccessory", "AnimalCheckEvents",
    "GameTimeReached", "GamePlayTimeReached", "GardenSurfaceCoverSingle", "GardenValue", "GardenSurfaceCoverMultiple", "PlayerHasEvent", "TargetIsOfTagGroup",
    "PlayerHasAwardFilter", "PlayerHasStat", "AnimalGeneratorFlagSet", "LocalPlayerPoints", "LocalPlayerHasAttainedLevel", "PlayerIsClient", "LocalPlayerHasCredits",
    "LocalGamePlayTimeReached", "CurrentGardenIsOfType", "Dummy", "OnlineGamePlayTimeReached", "CouchSocialGamePlayTimeReached", "SelfIsOfTag", "LearntTrick",
};

// The bytes of an asset id, a tag group's or a requirement's, as native modules keep one.
inline constexpr uint32_t kReqAidBytes = 8;
// The characters of the award filter's pattern (the beta's assetId_s text, kept as text by the retail build).
inline constexpr uint32_t kReqPatternChars = 128;

// The operands of each test. A member's comment gives the guest offset stage 1 reads it at (the entry's own, its test
// word at +0); "weight" is the beta's last member of every entry, which no reader reads. Members the beta does not have
// are named by what the retail readers do with them.

// TimeIsBetween: the hours of the day it lies between (later first for a span over midnight).
struct reqAnimal_TimeIsBetween_s {
  float after;     // +4
  float before;    // +8
  int32_t weight;  // +12
};

// EndSection.
struct reqAnimal_EndSection_s {
  int32_t weightLimit;  // +4
};

// GardenSurfaceCoverMultipleTagGroup: the cover of a surface tag group's tags together.
struct reqAnimal_GardenSurfaceCoverMultipleTagGroup_s {
  uint32_t area;                            // +4, tenths of a square pinometer
  uint32_t numberPatchesReq;                // +8
  uint32_t minimumPatchSize;                // +12
  int32_t unoccupied;                       // +16
  uint8_t surfaceTagGroup[kReqAidBytes];    // +24
};

// PlayerHasAttainedLevel and LocalPlayerHasAttainedLevel.
struct reqAnimal_PlayerHasAttainedLevel_s {
  int32_t level;  // +4
};

// TargetIsOfType: the target's tag, and the filters every target test has (each 0 for any).
struct reqAnimal_TargetIsOfType_s {
  int32_t residency;      // +4: the target's (residency 3 passes any)
  int32_t myResidency;    // +8: the actor's
  int32_t state;          // +12: the target's size class (2 below half size, else 1)
  uint32_t maturityMask;  // +16: bit 0 for any
  int32_t when;           // +20: requirementsInstWhen_e, the evaluator's mode
  int32_t tag;            // +24
  int32_t unknown28;      // +28: retail only, read by nothing (0 in every type test)
  int32_t maxEatenToday;  // +32: how often the actor may have eaten it, 0 for no limit
  int32_t variant;        // +36: retail only, the target's variant, 0 for any
};

// TargetIsOfClass: as TargetIsOfType with a tag class.
struct reqAnimal_TargetIsOfClass_s {
  int32_t residency;      // +4
  int32_t myResidency;    // +8
  int32_t state;          // +12
  uint32_t maturityMask;  // +16
  int32_t when;           // +20
  int32_t tagClass;       // +24
  int32_t unknown28;      // +28: retail only, read by nothing (5 and 2 in two pests' eat requirements)
  int32_t maxEatenToday;  // +32
  int32_t variant;        // +36: retail only, read by nothing for a class
};

// TargetIsLogicallySmaller.
struct reqAnimal_TargetIsLogicallySmaller_s {
  int32_t residency;      // +4
  int32_t state;          // +8
  uint32_t maturityMask;  // +12
  uint8_t smallerThan;    // +16: the logical size the target's is below
  int32_t weight;         // +20
};

// TargetIsLogicallyLarger.
struct reqAnimal_TargetIsLogicallyLarger_s {
  int32_t residency;      // +4
  int32_t state;          // +8
  uint32_t maturityMask;  // +12
  uint8_t largerThan;     // +16
  int32_t weight;         // +20
};

// GardenContainsTagGroup: how many objects of a tag group the garden holds, as filtered.
struct reqAnimal_GardenContainsTagGroup_s {
  int32_t inForest;                   // +4
  int32_t inPerimeter;                // +8
  int32_t inGarden;                   // +12
  int32_t number;                     // +16
  int32_t residency;                  // +20
  int32_t state;                      // +24
  uint32_t maturity;                  // +28 (4: grown)
  int32_t value;                      // +32
  int32_t level;                      // +36
  int32_t size;                       // +40
  uint8_t taggroup[kReqAidBytes];     // +48
  uint8_t altTaggroup[kReqAidBytes];  // +56: of what avatars carry, 0 for none
  int32_t owner;                      // +64
  int32_t countType;                  // +68: 0 adds, 1 counts the tags present, 2 keeps the largest
  int32_t accessoryTag;               // +72
  int32_t weight;                     // +76: counts by weight
};

// PlayerPoints and LocalPlayerPoints: operatorOption 0 passes below the points, 1 at or above them.
struct reqAnimal_PlayerPoints_s {
  int32_t operatorOption;  // +4
  uint32_t points;         // +8
  int32_t weight;          // +12
};

// PlayerHasAward: the award's requirement asset.
struct reqAnimal_PlayerHasAward_s {
  uint8_t aidRequirements[kReqAidBytes];  // +8
};

// PlayerHasCredits and LocalPlayerHasCredits: operatorOption 0 passes at or below the credits, 1 at or above them.
struct reqAnimal_PlayerHasCredits_s {
  int32_t operatorOption;  // +4
  uint32_t credits;        // +8
  int32_t weight;          // +12
};

// ActorHasEatenRequiredAmountOfAvatars (in no asset of the retail build).
struct reqAnimal_ActorHasEatenRequiredAmountOfAvatars_s {
  int32_t number;  // +4
  int32_t tag;     // +8
  int32_t weight;  // +12
};

// GardenHasEnoughSpace.
struct reqAnimal_GardenHasEnoughSpace_s {
  uint32_t number;  // +4
};

// InsertRequirementAsset: a requirement evaluated in place of the entry.
struct reqAnimal_InsertRequirementAsset_s {
  uint8_t reqAid[kReqAidBytes];  // +8
};

// AnimalHasAccessory.
struct reqAnimal_AnimalHasAccessory_s {
  int32_t tag;  // +4
};

// AnimalCheckEvents: how often the actor remembers an event of a tag group, as filtered.
struct reqAnimal_AnimalCheckEvents_s {
  uint32_t maturity;               // +4
  int32_t state;                   // +8
  int32_t eventId;                 // +12: requirementsEvents_e (9: has eaten)
  int32_t number;                  // +16
  uint8_t taggroup[kReqAidBytes];  // +24
  int32_t thisVisit;               // +32
  int32_t value;                   // +36
  int32_t level;                   // +40
  int32_t size;                    // +44
  int32_t variant;                 // +48: retail only, the memories' variant (requirementsMemory_s::extra), 0 for any
  int32_t weight;                  // +52
};

// GameTimeReached.
struct reqAnimal_GameTimeReached_s {
  uint32_t days;        // +4
  uint32_t weeks;       // +8
  uint32_t years;       // +12
  int32_t onlyAtNight;  // +16: outside the hours 6 to 18
  int32_t weight;       // +20
};

// GamePlayTimeReached, LocalGamePlayTimeReached and OnlineGamePlayTimeReached.
struct reqAnimal_GamePlayTimeReached_s {
  uint32_t minutes;  // +4
  uint32_t hours;    // +8
  int32_t weight;    // +12
};

// CouchSocialGamePlayTimeReached (retail only): its test counts the first word as seconds and the second as minutes.
struct reqAnimal_CouchSocialGamePlayTimeReached_s {
  uint32_t seconds;  // +4
  uint32_t minutes;  // +8
  int32_t weight;    // +12
};

// GardenSurfaceCoverSingle: the cover of one surface tag.
struct reqAnimal_GardenSurfaceCoverSingle_s {
  uint32_t area;       // +4
  int32_t unoccupied;  // +8
  int32_t tag;         // +12
};

// GardenValue.
struct reqAnimal_GardenValue_s {
  uint32_t value;  // +4
};

// GardenSurfaceCoverMultiple.
struct reqAnimal_GardenSurfaceCoverMultiple_s {
  uint32_t area;              // +4
  uint32_t numberPatchesReq;  // +8
  uint32_t minimumPatchSize;  // +12
  int32_t unoccupied;         // +16
  int32_t tag;                // +20
};

// PlayerHasEvent: how often the player's history has an event of a tag.
struct reqAnimal_PlayerHasEvent_s {
  int32_t eventId;  // +4: playerHistoryId_e
  uint32_t count;   // +8
  int32_t tag;      // +12
};

// TargetIsOfTagGroup: the target's tag in a tag group (or its other group), and the target filters.
struct reqAnimal_TargetIsOfTagGroup_s {
  int32_t residency;                  // +4
  int32_t myResidency;                // +8
  int32_t state;                      // +12
  uint32_t maturityMask;              // +16
  int32_t when;                       // +20
  uint8_t taggroup[kReqAidBytes];     // +24
  int32_t variant;                    // +32: retail only, the target's variant, 0 for any
  uint8_t altTaggroup[kReqAidBytes];  // +40: 0 for none
  int32_t unknown48;                  // +48: retail only, read by nothing (2 in the bear's eat requirement)
  int32_t maxEatenToday;              // +52
};

// PlayerHasAwardFilter: how many of the player's awards match a wildcard pattern of their requirement asset names.
struct reqAnimal_PlayerHasAwardFilter_s {
  int32_t count;                           // +4
  char aidRequirements[kReqPatternChars];  // +8
};

// PlayerHasStat.
struct reqAnimal_PlayerHasStat_s {
  int32_t stat;    // +4: the player stat's id
  uint32_t count;  // +8
  int32_t weight;  // +12
};

// AnimalGeneratorFlagSet.
struct reqAnimal_AnimalGeneratorFlagSet_s {
  int32_t tag;       // +4
  int32_t resident;  // +8: the generator's flag of the animal, else whether the species visited
  int32_t weight;    // +12
};

// PlayerIsClient.
struct reqAnimal_PlayerIsClient_s {
  int32_t weight;  // +4
};

// CurrentGardenIsOfType.
struct reqAnimal_CurrentGardenIsOfType_s {
  int32_t id;  // +4: appSceneId_e
};

// Dummy: an information line about a tag.
struct reqAnimal_Dummy_s {
  int32_t tag;  // +4
};

// SelfIsOfTag (retail only): the entries up to the section's end are for this species only.
struct reqAnimal_SelfIsOfTag_s {
  int32_t tag;  // +4
};

// LearntTrick (retail only).
struct reqAnimal_LearntTrick_s {
  int32_t tricks;  // +4: how many tricks the animal has learnt
};

// reqAnimal_Structure_s: one entry of a requirement, its test and that test's operands (the member of its test; the
// tests without operands, the End, the sections' begin and the logic entries, use none).
struct reqAnimal_Structure_s {
  uint32_t type;  // reqAnimalType
  union {
    reqAnimal_TimeIsBetween_s timeIsBetween;
    reqAnimal_EndSection_s endSection;
    reqAnimal_GardenSurfaceCoverMultipleTagGroup_s gardenSurfaceCoverMultipleTagGroup;
    reqAnimal_PlayerHasAttainedLevel_s playerHasAttainedLevel;  // and LocalPlayerHasAttainedLevel
    reqAnimal_TargetIsOfType_s targetIsOfType;
    reqAnimal_TargetIsLogicallySmaller_s targetIsLogicallySmaller;
    reqAnimal_TargetIsLogicallyLarger_s targetIsLogicallyLarger;
    reqAnimal_TargetIsOfClass_s targetIsOfClass;
    reqAnimal_GardenContainsTagGroup_s gardenContainsTagGroup;
    reqAnimal_PlayerPoints_s playerPoints;  // and LocalPlayerPoints
    reqAnimal_PlayerHasAward_s playerHasAward;
    reqAnimal_PlayerHasCredits_s playerHasCredits;  // and LocalPlayerHasCredits
    reqAnimal_ActorHasEatenRequiredAmountOfAvatars_s actorHasEatenRequiredAmountOfAvatars;
    reqAnimal_GardenHasEnoughSpace_s gardenHasEnoughSpace;
    reqAnimal_InsertRequirementAsset_s insertRequirementAsset;
    reqAnimal_AnimalHasAccessory_s animalHasAccessory;
    reqAnimal_AnimalCheckEvents_s animalCheckEvents;
    reqAnimal_GameTimeReached_s gameTimeReached;
    reqAnimal_GamePlayTimeReached_s gamePlayTimeReached;  // and the local and online play times
    reqAnimal_CouchSocialGamePlayTimeReached_s couchSocialGamePlayTimeReached;
    reqAnimal_GardenSurfaceCoverSingle_s gardenSurfaceCoverSingle;
    reqAnimal_GardenValue_s gardenValue;
    reqAnimal_GardenSurfaceCoverMultiple_s gardenSurfaceCoverMultiple;
    reqAnimal_PlayerHasEvent_s playerHasEvent;
    reqAnimal_TargetIsOfTagGroup_s targetIsOfTagGroup;
    reqAnimal_PlayerHasAwardFilter_s playerHasAwardFilter;
    reqAnimal_PlayerHasStat_s playerHasStat;
    reqAnimal_AnimalGeneratorFlagSet_s animalGeneratorFlagSet;
    reqAnimal_PlayerIsClient_s playerIsClient;
    reqAnimal_CurrentGardenIsOfType_s currentGardenIsOfType;
    reqAnimal_Dummy_s dummy;
    reqAnimal_SelfIsOfTag_s selfIsOfTag;
    reqAnimal_LearntTrick_s learntTrick;
  };
};

// ---------------------------------------------------------------------------------------------------------------------
// The manager and the workspace
// ---------------------------------------------------------------------------------------------------------------------

// The requirement indices of a tag (reqAnimalSet_e) a manager unit holds.
inline constexpr uint32_t kRequirementIndices = 26;

// requirementsManagerUnit_s: the requirement assets of one tag (requirementsManagerOpen, 825357B8, allocates 124 bytes;
// the beta's 25 requirements and no just for fun ones).
struct requirementsManagerUnit_s {
  Ptr<const reqAnimal_Structure_s> requirements[kRequirementIndices];  // the requirement assets' data, by index
  Ptr<const reqAnimal_Structure_s> justForFun5;   // the just for fun requirement for index 5
  Ptr<const reqAnimal_Structure_s> justForFun1;   // for indices 0 and 1 (the one of 5 when there is none)
  Ptr<const reqAnimal_Structure_s> justForFun10;  // for index 10
  int32_t tag;
  uint32_t refCount;
};

// The manager's lookup has a slot a tag id: tags::End() of them (2,260 on the guest, 9040 bytes of pointers), made at
// requirementsManagerInit (docs/native_tags.md 3.3).

// requirementsManager_s: the opened units, in a memory container and by tag.
struct requirementsManager_s {
  int32_t initialised;
  ds::dsMemoryContainer_s list;
  Ptr<Ptr<requirementsManagerUnit_s>> lookup;  // tags::End() units by tag
};

// The requirements module's workspace (0x83D1B8B0): the default requirement and the manager. Only the fields the
// native code touches are named.
struct requirementsWorkspace_s {
  uint8_t unknown_00[8];
  Ptr<const reqAnimal_Structure_s> defaultRequirement;  // "babyeatreq", requirement 2 of most objects
  uint8_t unknown_0C[104];
  uint32_t unknown_74;  // set to 1 by requirementsManagerInit
  uint32_t unknown_78;  // cleared by requirementsManagerInit
  requirementsManager_s manager;
};

static_assert(sizeof(requirementsMemory_s) == 0x24 && sizeof(requirementsMemorySearch_s) == 0x1C);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(requirementsMemoryUnit_s) == 0x4 && sizeof(requirementsManagerUnit_s) == 0x7C && offsetof(requirementsManagerUnit_s, tag) == 0x74);
static_assert(sizeof(requirementsManager_s) == 0x28 && sizeof(requirementsWorkspace_s) == 0xA4 && offsetof(requirementsWorkspace_s, manager) == 124);
#endif

}  // namespace detip::native::requirements
