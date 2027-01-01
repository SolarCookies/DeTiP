#pragma once

// requirements, native: the functions of the requirements module that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined.
//
// A requirement is evaluated entry by entry: the evaluator (_requirementsMet) runs each entry's test from the test
// table by its type, handing it the result so far. A test steps the cursor past its entry and returns the new result;
// it reads the evaluator's stack arguments (the actor, where to report what it tested, the repeat counter) from a
// requirementsTestStack_s. The logical and section tests evaluate the entries after them as a nested requirement.
//
// Not native, and why:
// - requirementsManagerPackMemories, requirementsManagerUnpackMemories and requirementsManagerGetPackedMemoriesSize
//   pack an object's memories into guest bits through netPack.
// - requirementsManagerSendEvent, requirementsMemorySendEvent and requirementsMemoryHandleEventMsg pack, send and
//   unpack live messages to the session's boxes.

#include <cstdint>

#include "game/requirements/requirements_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace, the object a requirement is evaluated for

}  // namespace detip::native::garden

namespace detip::native::support {

struct supportPinataTagGroup_Unit_s;  // an opened tag group asset (requirements_pending.h)

}  // namespace detip::native::support

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::requirements {

// The evaluator's stack arguments a test reads (the original's evaluator keeps them in its frame at +84, +92 and +100):
// the actor it runs for (null for none), where a test reports what it tested (null for nowhere), and the repeat
// counter (null for none; while it is above zero a test only counts it down and passes).
struct requirementsTestStack_s {
  avatar::avatarInst_s* actor;
  uint32_t* tested;
  int32_t* repeat;
};

// A test: test(self, result, cursor, percent, depth, section, target, mode) with the evaluator's stack arguments.
using requirementsTestFunc = int32_t (*)(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);

// The filter scenePinataCount_meCountSceneObjects counts by (12 bytes): its flags and where to look (1 forest, 2
// perimeter, 4 garden).
struct requirementsCountFilter_s {
  uint32_t flags;
  uint32_t where;
  uint32_t unknown_08;
};

// requirements_manager.cpp
requirementsWorkspace_s* requirementsGetWorkspace();
void requirementsManagerInit();
requirementsManagerUnit_s* requirementsManagerOpen(int32_t tag);
const reqAnimal_Structure_s* requirementsManagerLookUp(const requirementsManagerUnit_s* unit, uint32_t index);
void requirementsManagerRelease();
int32_t requirementsManagerGetReqAid(uint8_t* aid, int32_t tag, uint32_t req, uint32_t justForFun);
void requirementsManagerOpenAhead(int32_t tag);
void requirementsManagerAddMemories(avatar::avatarInst_s* obj, const requirementsMemory_s* memories, uint32_t count);

// requirements_memory.cpp
void requirementsMemoryRememberEvent18(avatar::avatarInst_s* actor, uint32_t unused, avatar::avatarInst_s* obj);
void requirementsMemoryAdd(requirementsMemoryUnit_s* unit, int32_t eventId, int32_t tag, int32_t value, int32_t level, int32_t size, int32_t state, int32_t extra, uint32_t thisVisit, uint32_t count);
void requirementsMemoryCopyMemories(const requirementsMemoryUnit_s* src, requirementsMemoryUnit_s* dst, const reqAnimal_Structure_s* requirement);
int32_t requirementsMemoryGetMemoryCount(const requirementsMemoryUnit_s* unit, int32_t eventId, const support::supportPinataTagGroup_Unit_s* group, int32_t tag, int32_t tagClass, int32_t minValue, int32_t minValue2, int32_t minSize, int32_t state, int32_t extra, uint32_t useThisVisit);
int32_t requirementsMemoryShouldRememberEvent(uint32_t event, avatar::avatarInst_s* obj, int32_t tag);
void requirementsMemoryRememberEvent(uint32_t event, avatar::avatarInst_s* obj, avatar::avatarInst_s* actor, uint32_t a);
void meGetEventCount(const requirementsMemory_s* memory, int32_t* count);
int32_t meFindSameMemory(const requirementsMemory_s* memory, const requirementsMemorySearch_s* search);
int32_t meCheckOneMemory(const requirementsMemory_s* memory, const support::supportPinataTagGroup_Unit_s* group, int32_t tag, int32_t tagClass, int32_t minValue, int32_t minValue2, int32_t minSize, int32_t state, int32_t extra, uint32_t useThisVisit);
int32_t requirementsMemoryUnit_Serialise(serialise::serialiseStream_s* stream, requirementsMemoryUnit_s* unit);
int32_t requirementsMetTargetIsOfType(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetLogicalAnd(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetLogicalOr(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetLogicalNot(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetSectionBegin(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetSectionEnd(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMemoryCheckMemory(avatar::avatarInst_s* obj);

// requirements_met.cpp
int32_t& requirementsMetFromTagTag();
const char* requirementsGetLoctextKey(uint32_t type);
int32_t requirementsMet(garden::gardenMain_s* self, const reqAnimal_Structure_s* requirement, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, int32_t* repeat);
int32_t requirementsExist(int32_t tag, uint32_t index);
int32_t requirementsMetFromTag(garden::gardenMain_s* self, int32_t tag, uint32_t index, avatar::avatarInst_s* target, avatar::avatarInst_s* actor);
int32_t meIsReqValidForRecording(uint32_t type);
int32_t requirementsMetEntry(garden::gardenMain_s* self, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, uint32_t* testedOut, int32_t* repeat);
int32_t _requirementsMet(garden::gardenMain_s* self, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, uint32_t* testedOut, int32_t* repeat);
int32_t requirementsCompare(garden::gardenMain_s* self, const reqAnimal_Structure_s* const* other, const reqAnimal_Structure_s* const* program, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor);
int32_t requirementsGetIsEventRequirement(const reqAnimal_Structure_s* requirement, int32_t eventId, int32_t tag);
int32_t requirementGetIsItemATargetOf(const reqAnimal_Structure_s* requirement, int32_t tag, uint32_t skipSmall);
avatar::avatarInst_s* requirementsMetGetClosestInGarden(avatar::avatarInst_s* obj);
void requirementsMetResetMemory(avatar::avatarInst_s* obj, uint32_t index);
int32_t meCountNumObjectsUpToLimit(const reqAnimal_GardenContainsTagGroup_s* entry, requirementsCountFilter_s filter, const ds::dsList2_s* tags, int32_t count, int32_t limit);
int32_t meCountNumObjectsOnAvatar(const reqAnimal_GardenContainsTagGroup_s* entry, requirementsCountFilter_s filter, const ds::dsList2_s* tags, uint32_t count);

// requirements_met.cpp: the tests, each a requirementsTestFunc.
int32_t meDoesNotJustComeIn(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t mePlayerPoints(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meLocalPlayerPoints(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t mePlayerHasCredits(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meTimeIsBetween(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t mePlayerHasAttainedLevel(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meActorHasEatenRequiredAmountOfAvatars(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meGardenHasEnoughSpace(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meInsertRequirementAsset(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meAnimalHasAccessory(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meGamePlayTimeReached(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetTargetIsOfClass(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetTargetIsOfTagGroup(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetTargetIsLogicallySmaller(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t requirementsMetTargetIsLogicallyLarger(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t mePlayerHasAward(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t mePlayerHasAwardFilter(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meLocalPlayerHasCredits(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meGardenContainsTagGroup(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meLocalPlayerHasAttainedLevel(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meAnimalCheckEvents(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meGameTimeReached(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t meLocalGamePlayTimeReached(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);
int32_t OnlineGamePlayTimeReached(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack);

}  // namespace detip::native::requirements
