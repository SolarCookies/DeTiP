#pragma once

// garden, native: the garden's fields the other native modules read inline, as the functions their pending headers
// declare (native only and unmarked: the original reads each field in place, so there is no guest function). Each
// comment gives the retail offset the original reads, of the garden (gardenMainWorkspace_s), of the garden budget (the
// guest's global at 0x83A5A8A8, gardenBudgetGet()) or of a record the garden points at. The signatures are the
// callers' own, word for word, so their declarations link against these definitions.
//
// Several callers name a field differently from the garden's own structures (garden_types.h); where the field read is
// the same datum the accessor is defined under the caller's name and the comment names the field.

#include <cstdint>

#include "game/garden/garden.h"
#include "game/garden/garden_types.h"

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataBuilderInst_s;        // the builder's scene control (stage 1 game/entity)
struct entitySceneControlPinataChallengesRuntime_s;  // the challenges' runtime
struct entitySceneControlPinataDedosInst_s;          // Dedos' scene control
struct entitySceneControlPinataDoctorInst_s;         // the doctor's scene control
struct entitySceneControlPinataHunterInst_s;         // the hunter's scene control
struct entitySceneControlPinataStorkInst_s;          // Storkos' scene control
struct entitySceneControlPinataStoreInst_s;          // the store's scene control
struct entitySceneControlPinataTinkerInst_s;         // the tinker's scene control

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement entry (stage 1 game/requirements)

}  // namespace detip::native::requirements

namespace detip::native::garden {

// The names other modules gave records of the garden, kept opaque as they declare them.
struct gardenBudgetLimits_s;  // the budget's costs table (gardenBudgetCost_s[45], the pointer at +27192)
struct gardenCameraPoint_s;   // a way point hub's marker as the show reads it (entity_scenecontrol_pinata_show_pending.h)
struct gardenEntryPoint_s;    // a way point hub's marker (gardenHubMarker_s) as generator2 reads it
struct gardenShopItems_s;     // a shop's item list (gardenShopUnit_s.items)
struct gardenWayPointsHub_s;  // a way point hub's marker (gardenHubMarker_s) as the strategies read it

// A global effect's start or end function, called with the garden and the effect. (As in
// entity_avatar_pinata_prop_pending.h.)
using gardenGlobalEffectFunc = void (*)(gardenMain_s* garden, uint32_t effect);

// The garden budget's fields, read without a budget argument (gardenBudgetGet()'s budget).
uint32_t gardenBudgetGetSizeUsed();                       // +8 totalCosts
uint32_t gardenBudgetGetCountUsed();                      // +12 totalTagCost
uint32_t gardenBudgetGetCountLimit();                     // +32 memoryLimit
uint32_t gardenBudgetGetMemoryReserved();                 // +36 memoryInUse
uint32_t gardenBudgetGetMemoryUsed();                     // +40 audioInUse
uint32_t gardenBudgetGetTagCountOf(int32_t tag);          // +68 budgetData[tag]
uint32_t gardenBudgetGetBudgetsObjectCount();             // +68's +2796, budgetData[699]
uint32_t gardenBudgetIsTagLoaded(int32_t tag);            // +72 tagCounts[tag]
uint32_t gardenBudgetGetPackageLoaded();                  // +2868 tagCounts[699]
uint32_t gardenBudgetGetItemLimit();                      // +27192's +252 costs[21].limit
uint32_t gardenBudgetGetItemMemoryOverhead();             // +27192's +256 costs[21].cost
uint32_t gardenBudgetGetItemMemory();                     // +27192's +260 costs[21].memory
uint32_t gardenBudgetGetLimitMax();                       // +27192's +300 costs[25].limit
uint32_t gardenBudgetGetLimitSizeA();                     // +27192's +304 costs[25].cost
uint32_t gardenBudgetGetLimitSizeB();                     // +27192's +308 costs[25].memory
uint32_t gardenBudgetGetItemCount();                      // +27280 typeCounts[21]
uint32_t gardenBudgetGetLimitedCount();                   // +27296 typeCounts[25]
uint32_t gardenBudgetGetTagCount();                       // +27556 tagLimitUnits
uint32_t gardenBudgetGetLimitedTagCount();                // +27556 tagLimitUnits
uint32_t gardenBudgetGetGateCount();                      // +27560 gateCount
uint32_t gardenBudgetGetSpecialTagCount(uint32_t slot);   // +27564 + slot * 4: tag757Count, lampTagCount, tag767Count, tag2221Count, tag798Count
uint32_t gardenBudgetGetProduceCount();                   // +27588 countedCount
int32_t gardenBudgetGetPlayerTag(uint32_t sceneId);       // +27604 + sceneId * 8 exceptions[sceneId].tag
int32_t gardenBudgetGetSceneException(uint32_t sceneId);  // +27604 + sceneId * 8 exceptions[sceneId].tag
int32_t gardenBudgetGetOff();                             // +27996 budgetOff
int32_t gardenBudgetGetUnlimited();                       // +27996 budgetOff
uint32_t* gardenBudgetGetIgnoreAccessories();             // +27996 budgetOff
uint32_t gardenBudgetGetRefusedReason();                  // +28008 refusedMessage
int32_t gardenBudgetGetOccupancyStale();                  // +28012 occupancyDirty
float gardenBudgetGetFullness();                          // +28028 occupancyLevel
float gardenBudgetGetOccupancy();                         // +28028 occupancyLevel

// A refusal recorded (+28000 refusedTag, +28004 refusedType the kind, +28008 refusedMessage the reason), returning the
// reason; and a tag let through (+27596 acceptedTag, +27600 acceptedClass the kind, the reason cleared).
int32_t gardenBudgetRefuse(int32_t tag, uint32_t kind, uint32_t reason);
void gardenBudgetAccept(int32_t tag, uint32_t kind);

// The garden budget's fields, read through the budget (the crate's and the store's checks).
uint32_t gardenBudgetGetLoadedMemory(const gardenBudget_s* budget);                          // +8 totalCosts
uint32_t gardenBudgetGetItemCount(const gardenBudget_s* budget);                             // +12 totalTagCost
uint32_t gardenBudgetGetItemLimit(const gardenBudget_s* budget);                             // +32 memoryLimit
uint32_t gardenBudgetGetMemoryUsed(const gardenBudget_s* budget);                            // +36 memoryInUse
uint32_t gardenBudgetGetMemoryReserved(const gardenBudget_s* budget);                        // +40 audioInUse
void* gardenBudgetGetItems(gardenBudget_s* budget);                                          // +68 budgetData
uint32_t gardenBudgetItemsGetCount(const void* items);                                       // +692 of budgetData, tag 173's word
uint32_t gardenBudgetGetTagItems(const gardenBudget_s* budget, int32_t tag);                 // +68 budgetData[tag]
uint32_t gardenBudgetGetStatsKnown(const gardenBudget_s* budget, int32_t tag);               // +72 tagCounts[tag]
uint32_t gardenBudgetGetMemoryKnown(const gardenBudget_s* budget);                           // +764 tagCounts[173]
gardenBudgetLimits_s* gardenBudgetGetLimits(gardenBudget_s* budget);                         // +27192 costs
uint32_t gardenBudgetGetClassCount(const gardenBudget_s* budget, uint32_t tagClass);         // +27196 typeCounts[tagClass]
uint32_t gardenBudgetGetObjectCount(const gardenBudget_s* budget);                           // +27236 typeCounts[10]
uint32_t gardenBudgetGetKindCount(const gardenBudget_s* budget);                             // +27556 tagLimitUnits
uint32_t gardenBudgetGetGateCount(const gardenBudget_s* budget);                             // +27560 gateCount
uint32_t gardenBudgetGetTag757Count(const gardenBudget_s* budget);                           // +27564 tag757Count
uint32_t gardenBudgetGetLampCount(const gardenBudget_s* budget);                             // +27568 lampTagCount
uint32_t gardenBudgetGetTag767Count(const gardenBudget_s* budget);                           // +27572 tag767Count
uint32_t gardenBudgetGetTag2221Count(const gardenBudget_s* budget);                          // +27576 tag2221Count
uint32_t gardenBudgetGetTag798Count(const gardenBudget_s* budget);                           // +27580 tag798Count
int32_t gardenBudgetGetSceneEntry(const gardenBudget_s* budget, uint32_t sceneId);           // +27604 + sceneId * 8 exceptions[sceneId].tag
int32_t gardenBudgetGetExceptionState(const gardenBudget_s* budget);                         // +27996 budgetOff
void gardenBudgetSetExceptionState(gardenBudget_s* budget, int32_t state);                   // +27996 budgetOff
float gardenBudgetGetFullShare(const gardenBudget_s* budget);                                // +28028 occupancyLevel
void gardenBudgetSetRefusal(gardenBudget_s* budget, int32_t tag, uint32_t kind, uint32_t reason);  // +28000, +28004, +28008
void gardenBudgetClearRefusalReason(gardenBudget_s* budget);                                 // +28008 refusedMessage
void gardenBudgetSetPending(gardenBudget_s* budget, int32_t tag, uint32_t kind);             // +27596 acceptedTag, +27600 acceptedClass

// The budget's costs table, a class's 12 bytes (gardenBudgetCost_s).
uint32_t gardenBudgetLimitsGetClassMost(const gardenBudgetLimits_s* limits, uint32_t tagClass);    // +0 limit
uint32_t gardenBudgetLimitsGetClassSize(const gardenBudgetLimits_s* limits, uint32_t tagClass);    // +4 cost
uint32_t gardenBudgetLimitsGetClassMemory(const gardenBudgetLimits_s* limits, uint32_t tagClass);  // +8 memory
uint32_t gardenBudgetLimitsGetMostObjects(const gardenBudgetLimits_s* limits);                     // +120 costs[10].limit
uint32_t gardenBudgetLimitsGetReserved(const gardenBudgetLimits_s* limits);                        // +124 costs[10].cost
uint32_t gardenBudgetLimitsGetNeeded(const gardenBudgetLimits_s* limits);                          // +128 costs[10].memory

// The garden's scene and sizes.
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);                 // +0 scene
app::appScene_s* gardenMainGetScene(gardenMain_s* garden);                       // +0 scene
void gardenMainSetScene(gardenMain_s* garden, app::appScene_s* scene);           // +0 scene
int32_t gardenMainGetSize(const gardenMain_s* garden);                           // +4 gardenWidth
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);                       // +8 gardenHalfWidth
int32_t gardenMainGetHalfWidth(const gardenMain_s* garden);                      // +8 gardenHalfWidth
int32_t gardenMainGetCursorLimitHalfWidth(const gardenMain_s* garden);           // +20 cursorLimitHalfWidth
int32_t gardenMainGetAStarHalfSize(const gardenMain_s* garden);                  // +28 perimeterFixedHalfWidth
int32_t gardenMainGetPerimeterFixedHalfWidth(const gardenMain_s* garden);        // +28 perimeterFixedHalfWidth
int32_t gardenMainGetMaxSize(const gardenMain_s* garden);                        // +32 gardenMaxWidth
int32_t gardenMainGetReach(gardenMain_s* garden);                                // +32 gardenMaxWidth
int32_t gardenMainGetMaxHalfSize(const gardenMain_s* garden);                    // +36 gardenMaxHalfWidth
int32_t gardenMainGetMaxHalfWidth(const gardenMain_s* garden);                   // +36 gardenMaxHalfWidth
int32_t gardenMainGetExtent(const gardenMain_s* garden);                         // +36 gardenMaxHalfWidth

// The garden's diggable ground: the one of its scene's first background when that is the diggable surface avatar,
// else null (the original's inlined read of the scene's +1644).
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// The fields the construct sets and the play tick clears.
int32_t* gardenMainGetCachedValue(gardenMain_s* garden);                         // +52 cachedGardenValue
int32_t& gardenMainUnknown34(gardenMain_s* garden);                              // +52 cachedGardenValue
uint32_t* gardenMainGetCachedValueTick(gardenMain_s* garden);                    // +56 cachedGardenValueTick
int32_t& gardenMainUnknown38(gardenMain_s* garden);                              // +56 cachedGardenValueTick
int32_t& gardenMainWidthResetFlag(gardenMain_s* garden);                         // +64 gardenWidthReset
uint32_t* gardenMainGetWayPointsBusy(gardenMain_s* garden);                      // +64 gardenWidthReset
int32_t& gardenMainActiveForSave(gardenMain_s* garden);                          // +68 activeForSave

// The script's settings of the garden (named by the beta's setters).
uint8_t* gardenMainGetTimeSplineAid(gardenMain_s* garden);                       // +72 timeSplineAid
int32_t* gardenMainGetHaveDiggableSurface(gardenMain_s* garden);                 // +80 haveDiggableSurface
int32_t* gardenMainGetUnlockAll(gardenMain_s* garden);                           // +84 unlockStuff
uint32_t* gardenMainUnlockOnBegin(gardenMain_s* garden);                         // +84 unlockStuff
int32_t* gardenMainGetUnlockBasics(gardenMain_s* garden);                        // +88 unlockBasics
uint32_t* gardenMainResetPlayerOnBegin(gardenMain_s* garden);                    // +88 unlockBasics
int32_t* gardenMainGetHaveTables(gardenMain_s* garden);                          // +92 haveTables
uint32_t gardenMainGetTablesSetUp(const gardenMain_s* garden);                   // +92 haveTables
int32_t* gardenMainGetGrowthAnims(gardenMain_s* garden);                         // +96 growthAnims
float* gardenMainGetTimeOfDay(gardenMain_s* garden);                             // +100 timeStart
float& gardenMainTimeStart(gardenMain_s* garden);                                // +100 timeStart

// The perimeter: its four edge lists from +104 (side 0 the top, then the bottom, the left and the right), and its
// stones still moving (+160), which each landing stone counts down.
gardenPerimeterList_s* gardenMainGetPerimeterList(gardenMain_s* garden, uint32_t side);  // +104 + side * 8
uint32_t* gardenMainGetPropsLanding(gardenMain_s* garden);                       // +160 perimeter.numStonesWorking

// The way point hubs (+196 hubCount, +200 hubList: 32 bytes a hub, its marker first, the markers taken at +4). The
// callers read a hub's marker (gardenHubMarker_s) as an entry point, a camera point or "the hub": its position (+8),
// its facing (+24, the yaw of its pyr), its id (+44 spawnPoint) and its kind (+52).
int32_t gardenWayPointsGetCount(const gardenMain_s* garden);                                 // +196 hubCount
int32_t gardenMainGetEntryPointCount(const gardenMain_s* garden);                            // +196 hubCount
int32_t gardenMainGetCameraPointCount(const gardenMain_s* garden);                           // +196 hubCount
gardenEntryPoint_s* gardenMainGetEntryPoint(const gardenMain_s* garden, int32_t index);      // +200 hubList[index].markerUnit
const gardenCameraPoint_s* gardenMainGetCameraPoint(const gardenMain_s* garden, int32_t index);  // +200 hubList[index].markerUnit
gardenWayPointsHub_s* gardenMainGetHub(gardenMain_s* garden, int32_t index);                 // +200 hubList[index].markerUnit
uint32_t gardenMainGetEntryPointInUse(const gardenMain_s* garden, int32_t index);            // +200 hubList[index].inUse
int32_t gardenMainGetEntryPointMarker(const gardenMain_s* garden, int32_t index);            // +200 hubList[index].markerUnit->spawnPoint
int32_t gardenWayPointsGetMarker(const gardenMain_s* garden, int32_t index);                 // +200 hubList[index].markerUnit->spawnPoint
float gardenEntryPointGetFacing(const gardenEntryPoint_s* point);                            // +24 common.pyr.y
uint16_t gardenEntryPointGetMarker(const gardenEntryPoint_s* point);                         // +44 spawnPoint
uint32_t gardenEntryPointGetArrival(const gardenEntryPoint_s* point);                        // +52 kind
const ml::mlVec* gardenWayPointsHubGetPosition(const gardenWayPointsHub_s* hub);             // +8 common.pos
int32_t gardenWayPointsHubGetKind(const gardenWayPointsHub_s* hub);                          // +52 kind

// The bouncer board's species flags, by tag less 3.
int32_t gardenMainGetSpeciesUnlocked(const gardenMain_s* garden, int32_t species);   // +908 + (species - 3) * 4 bouncerBoard.unlocked
int32_t gardenMainGetSpeciesBarred(const gardenMain_s* garden, int32_t tag);         // +1572 + (tag - 3) * 4 bouncerBoard.allowed (saved as "banned")

// The hidden items.
gardenHiddenItems_s* gardenMainGetHiddenItems(gardenMain_s* garden);                             // +2280 hiddenItems
const gardenHiddenItemsItem_s* gardenHiddenItemsGetItems(const gardenHiddenItems_s* hidden);     // +12 items
float gardenHiddenItemsGetDigRadius(const gardenHiddenItems_s* hidden);                          // +16 itemRadius
const ml::mlVec* gardenHiddenItemsItemGetPos(const gardenHiddenItemsItem_s* items, int32_t index);  // items[index].pos

// The paving grid (32 by 32 cells of 16 bytes from +2472, cell column * 32 + row) and its counts.
Ptr<avatar::avatarInst_s>* gardenMainGetPavingSquare(gardenMain_s* garden, int32_t column, int32_t row);  // +2472 grid[].avatar
avatar::avatarInst_s* gardenMainGetPavingSlab(const gardenMain_s* garden, uint32_t x, uint32_t z);         // +2472 grid[].avatar
uint32_t* gardenMainGetPavingColumnCount(gardenMain_s* garden, int32_t column);                           // +18856 columnCounts
uint32_t* gardenMainGetPavingRowCount(gardenMain_s* garden, int32_t row);                                 // +18984 rowCounts
uint32_t* gardenMainGetGramophonesPlaying(gardenMain_s* garden);                                          // +19112 numTurntables

// The global effects (+19116, 8 bytes an effect: how many hold it, then its value).
uint32_t* gardenMainGetGlobalEffectCount(gardenMain_s* garden, uint32_t effect);  // +19116 + effect * 8 refCount
int32_t gardenMainGetResidentHappyBoost(const gardenMain_s* garden);              // +19116 types[0].refCount
int32_t gardenMainGetDrainModifierCount(const gardenMain_s* garden);              // +19124 types[1].refCount
float gardenMainGetDrainFactor(const gardenMain_s* garden);                       // +19128 types[1].value
int32_t gardenMainGetMoneyMultiplierOn(const gardenMain_s* garden);               // +19132 types[2].refCount
float gardenMainGetMoneyMultiplier(const gardenMain_s* garden);                   // +19136 types[2].value
int32_t gardenMainGetAggressionScaled(const gardenMain_s* garden);                // +19140 types[3].refCount
float gardenMainGetAggressionScale(const gardenMain_s* garden);                   // +19144 types[3].value
int32_t gardenMainGetSickDelayCount(const gardenMain_s* garden);                  // +19148 types[4].refCount
float gardenMainGetSickDelayScale(const gardenMain_s* garden);                    // +19152 types[4].value

// A global effect's start and end functions (the garden's table at 0x820E6528, 8 bytes an effect: the happy meter
// event for effect 0, a forced weather for 5 to 9, none for the others).
gardenGlobalEffectFunc gardenGlobalEffectGetStart(uint32_t effect);
gardenGlobalEffectFunc gardenGlobalEffectGetEnd(uint32_t effect);

// The modules made after the background: the fence, the triggers, the clock, the labels and the generator.
scene::scenePinataFencePanels_s* gardenMainGetFencePanels(const gardenMain_s* garden);        // +19196's +4 fence->panels
scene::scenePinataFencePosts_s* gardenMainGetFencePosts(const gardenMain_s* garden);          // +19196's +8 fence->posts
scene::scenePinataFenceGatesWorkspace_s* gardenMainGetFenceGates(const gardenMain_s* garden);  // +19196's +12 fence->gates
scene::scenePinataTriggerWorkspace_s* gardenMainGetTriggers(const gardenMain_s* garden);      // +19200 trigger
const pinata::pinataClockState_s* gardenMainGetClock(const gardenMain_s* garden);             // +19204 time
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);              // +19204 time
float gardenMainGetTimeSecs(const gardenMain_s* garden);                                      // +19204's +4 time->time
float gardenMainGetTimeScale(const gardenMain_s* garden);                                     // +19204's +16 time->timeScale
float gardenMainGetHuntRate(const gardenMain_s* garden);                                      // +19204's +16 time->timeScale
support::supportPinataLabelWorkspace_s* gardenMainGetLabels(const gardenMain_s* garden);        // +19208 label
support::supportPinataLabelWorkspace_s* gardenMainGetLabelWorkspace(const gardenMain_s* garden);  // +19208 label
support::supportPinataLabelWorkspace_s* gardenMainGetLabelWorkspace(gardenMain_s* garden);        // +19208 label
support::supportPinataLabelWorkspace_s* gardenMainGetMainLabels(const gardenMain_s* garden);      // +19212 mainLabel
generator2::generator2Generator_s* gardenMainGetGenerator(const gardenMain_s* garden);              // +19216 gen
void gardenMainSetGenerator(gardenMain_s* garden, generator2::generator2Generator_s* generator);    // +19216 gen

// The helpers' scene controls the garden holds, null for none. The Ptr slots are where each controller registers.
Ptr<entity::scenecontrol::entitySceneControlPinataStorkInst_s>* gardenMainGetStorkController(gardenMain_s* garden);    // +19220 stork
scene::sceneControlObjInst_s* gardenMainGetSeedosController(const gardenMain_s* garden);                                // +19224 seedos
void gardenMainSetSeedosController(gardenMain_s* garden, scene::sceneControl_s* controller);                            // +19224 seedos
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);  // +19228 dastardos
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);                            // +19368 ruffians
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffianLists(gardenMain_s* garden);                        // +19368 ruffians
scene::sceneControlObjInst_s* gardenMainGetRuffians(const gardenMain_s* garden);                                        // +19368 ruffians.ruffiansControllerInst
Ptr<entity::scenecontrol::entitySceneControlPinataDedosInst_s>* gardenMainGetDedosController(gardenMain_s* garden);    // +19396 dedos
Ptr<void>& gardenMainChallenges(gardenMain_s* garden);                                                                  // +19400 challenges
entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s* gardenMainGetChallengesRuntime(const gardenMain_s* garden);  // +19400 challenges
void gardenMainSetChallenges(gardenMain_s* garden, entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s* challenges);  // +19400 challenges
scene::sceneControl_s* gardenMainGetHelpersController(const gardenMain_s* garden);                                      // +19404 helpers
void gardenMainSetHelpersController(gardenMain_s* garden, scene::sceneControl_s* controller);                           // +19404 helpers
scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden);                                       // +19408 doctor
Ptr<entity::scenecontrol::entitySceneControlPinataDoctorInst_s>* gardenMainGetDoctorController(gardenMain_s* garden);  // +19408 doctor
entity::scenecontrol::entitySceneControlPinataDoctorInst_s* gardenMainGetDoctorControl(gardenMain_s* garden);           // +19408 doctor
Ptr<entity::scenecontrol::entitySceneControlPinataBuilderInst_s>* gardenMainGetBuilderController(gardenMain_s* garden);  // +19412 builder
scene::sceneControl_s* gardenMainGetTinkerController(const gardenMain_s* garden);                                       // +19416 tinker
scene::sceneControlObjInst_s* gardenMainGetTinkerSceneControl(const gardenMain_s* garden);                              // +19416 tinker
Ptr<entity::scenecontrol::entitySceneControlPinataTinkerInst_s>* gardenMainGetTinkerController(gardenMain_s* garden);  // +19416 tinker
entity::scenecontrol::entitySceneControlPinataTinkerInst_s* gardenMainGetTinkerControl(gardenMain_s* garden);           // +19416 tinker
Ptr<entity::scenecontrol::entitySceneControlPinataHunterInst_s>* gardenMainGetHunterController(gardenMain_s* garden);  // +19420 hunter
entity::scenecontrol::entitySceneControlPinataStoreInst_s* gardenMainGetStore(const gardenMain_s* garden);              // +19424 store
void gardenMainSetStore(gardenMain_s* garden, entity::scenecontrol::entitySceneControlPinataStoreInst_s* store);        // +19424 store

// The butterfly evolve tables: the table asset (+19428, 16 bytes an entry, the species tag at the entry's +8) and the
// nine requirement tables it names (+19432), by evolve type 5 to 13 (journal options 13 to 21).
int32_t gardenMainGetSpeciesTag(gardenMain_s* garden, int32_t evolveType);                                          // +19428's (evolveType - 5) * 16 + 8
int32_t gardenMainGetOptionAnimal(const gardenMain_s* garden, uint32_t option);                                     // +19428's (option - 13) * 16 + 8
const requirements::reqAnimal_Structure_s* gardenMainGetRequirement(const gardenMain_s* garden, uint32_t index);     // +19432 + index * 4
const requirements::reqAnimal_Structure_s* gardenMainGetSpeciesRequirement(const gardenMain_s* garden, int32_t index);  // +19432 + index * 4
const requirements::reqAnimal_Structure_s* gardenMainGetRequirementSet(const gardenMain_s* garden, uint32_t set);    // +19412 + set * 4, sets 5 to 13

// The shops (40 bytes a shop from +19468).
gardenShopItems_s* gardenMainGetShopItems(gardenMain_s* garden, int32_t shop);       // +19468 items
uint32_t gardenMainGetShopFlags(const gardenMain_s* garden, int32_t shop);           // +19492 flags
float gardenMainGetShopRate(const gardenMain_s* garden, int32_t shop);               // +19496 rate
float gardenMainGetShopSellRate(const gardenMain_s* garden, int32_t shop);           // +19500 sellRate
int32_t* gardenMainGetShopBudgetEntry(gardenMain_s* garden, int32_t shop);           // +19504 unknown_24

// The shop's ui and the seconds played.
int32_t& gardenMainShopBorderId(gardenMain_s* garden);                               // +19948 shopBorder
Ptr<avatar::avatarInst_s>* gardenMainGetSelectedAvatar(gardenMain_s* garden);       // +19956 menuTarget
int32_t gardenMainGetNameId(const gardenMain_s* garden);                             // +19960 uiSceneHandle
uint32_t gardenMainGetUiSceneHandle(const gardenMain_s* garden);                     // +19960 uiSceneHandle
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);                        // +19964 playedSecs
float& gardenMainPlayedSeconds(gardenMain_s* garden);                                // +19964 playedSecs

// The tag table cache and the crates on their way.
uint32_t gardenMainGetTagCached(const gardenMain_s* garden, int32_t tag);            // +19968 + tag * 4 tagTableCache[tag]
int32_t gardenMainGetLoopsAllowed(const gardenMain_s* garden);                       // +23360 tagTableCache[848]
int32_t& gardenMainTagCacheDirty(gardenMain_s* garden);                              // +29008 tagTableCacheDirtyFlag
uint32_t& gardenMainTagCacheNext(gardenMain_s* garden);                              // +29012 tagTableCacheTimeUntilNextUpdate
Ptr<ds::dsList2_s>& gardenMainPendingCrates(gardenMain_s* garden);                   // +29016 pendingCrates
const ds::dsList2_s* gardenMainGetPendingCrates(const gardenMain_s* garden);         // +29016 pendingCrates
ds::dsList2_s* gardenMainGetJoinAvatars(const gardenMain_s* garden);                 // +29016 pendingCrates

// The sizes the construct allocates by: the garden, and a crate on its way.
uint32_t gardenMainWorkspaceSize();
uint32_t gardenMainPendingCrateSize();

}  // namespace detip::native::garden
