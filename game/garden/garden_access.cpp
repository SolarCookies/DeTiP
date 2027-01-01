// garden, native: the garden's fields the other native modules read inline (garden_access.h). Native only: the
// original reads each in place, so none is marked.

#include "game/budget/budget.h"
#include "game/garden/garden_access.h"

#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_types.h"
#include "game/tags/tags.h"

namespace detip::native::garden {

namespace {

// The costs table's classes the inlined checks read: the life sweet's (21), the store crate's (10) and the burrowing
// pest's (25).
constexpr uint32_t kClassItem = 21;
constexpr uint32_t kClassStoreCrate = 10;
constexpr uint32_t kClassBurrow = 25;

// The single tags whose budget words the inlined checks read: the store crate's (173, budgetData +692 and tagCounts
// +764) and the burrowing pest's hole (699, budgetData +2796 and tagCounts +2868).
constexpr int32_t kTagStoreCrate = 173;
constexpr int32_t kTagBurrowHole = 699;

// The scene exceptions' tag for none (as garden_budget.cpp keeps it).
constexpr int32_t kNoTag = 1;

// The tag whose count in the tag table cache is the jukebox loops a garden allows (+23360).
constexpr int32_t kTagJukeboxLoops = 848;

// The first evolve type the butterfly tables cover, and the journal option it is (the tables' entries by option).
constexpr int32_t kFirstEvolveType = 5;
constexpr uint32_t kFirstEvolveOption = 13;

const gardenBudgetWorkspace_s* Budget() {
  return gardenBudgetGet();
}

// A scene's exception tag. Retail quirk: the original indexes the table with any id; one past it (49) reaches
// budgetOff. Natively such an id has no exception (as garden_budget.cpp treats it); the shipped scene ids stay below 49.
int32_t ExceptionTag(const gardenBudgetWorkspace_s* budget, uint32_t sceneId) {
  return sceneId < kBudgetSceneIds ? budget->exceptions[sceneId].tag : kNoTag;
}

const gardenBudgetCost_s* Costs(const gardenBudgetLimits_s* limits) {
  // The limits are the budget's costs table (gardenBudgetCostTable_s, an entry a class).
  return reinterpret_cast<const gardenBudgetCostTable_s*>(limits)->classes.data();
}

const gardenHubMarker_s* HubMarker(const gardenMain_s* garden, int32_t index) {
  return garden->wayPoints.hubList[index].markerUnit;
}

const gardenButterflyEvolve_s* ButterflyEntry(const gardenMain_s* garden, int32_t evolveType) {
  return &garden->butterfly.table->evolutions[static_cast<size_t>(evolveType - kFirstEvolveType)];
}

const requirements::reqAnimal_Structure_s* RequirementTable(const gardenMain_s* garden, uint32_t index) {
  // The butterfly tables' nine assets are requirement tables.
  return static_cast<const requirements::reqAnimal_Structure_s*>(garden->butterfly.tables[index].get());
}

// The global effects' start and end functions (the table at 0x820E6528): the happy meter event for effect 0, a forced
// weather for 5 to 9. The original calls each with the garden and the effect; the happy meter functions take the
// garden only.
void HappyMeterEventStart(gardenMain_s* garden, uint32_t effect) {
  static_cast<void>(effect);
  gardenFeatureHappyMeterEventStart(garden);
}

void HappyMeterEventEnd(gardenMain_s* garden, uint32_t effect) {
  static_cast<void>(effect);
  gardenFeatureHappyMeterEventEnd(garden);
}

void ForceWeather(gardenMain_s* garden, uint32_t effect) {
  gardenGlobalEffects_meForceWeather(garden, effect);
}

void ReleaseForcedWeather(gardenMain_s* garden, uint32_t effect) {
  gardenGlobalEffects_meReleaseForcedWeather(garden, effect);
}

struct GlobalEffectFuncs {
  gardenGlobalEffectFunc start;
  gardenGlobalEffectFunc end;
};

constexpr GlobalEffectFuncs kGlobalEffectFuncs[kGlobalEffectUnits] = {
    {HappyMeterEventStart, HappyMeterEventEnd},
    {nullptr, nullptr},
    {nullptr, nullptr},
    {nullptr, nullptr},
    {nullptr, nullptr},
    {ForceWeather, ReleaseForcedWeather},
    {ForceWeather, ReleaseForcedWeather},
    {ForceWeather, ReleaseForcedWeather},
    {ForceWeather, ReleaseForcedWeather},
    {ForceWeather, ReleaseForcedWeather},
};

}  // namespace

// The garden budget's fields, read without a budget argument.

uint32_t gardenBudgetGetSizeUsed() {
  return Budget()->totalCosts;
}

uint32_t gardenBudgetGetCountUsed() {
  return Budget()->totalTagCost;
}

uint32_t gardenBudgetGetCountLimit() {
  return Budget()->memoryLimit;
}

uint32_t gardenBudgetGetMemoryReserved() {
  return Budget()->memoryInUse;
}

uint32_t gardenBudgetGetMemoryUsed() {
  return Budget()->audioInUse;
}

uint32_t gardenBudgetGetTagCountOf(int32_t tag) {
  return Budget()->budgetData->costs[tag];
}

uint32_t gardenBudgetGetBudgetsObjectCount() {
  return Budget()->budgetData->costs[kTagBurrowHole];
}

uint32_t gardenBudgetIsTagLoaded(int32_t tag) {
  return budget::PerTag().counts[tag];
}

uint32_t gardenBudgetGetPackageLoaded() {
  return budget::PerTag().counts[kTagBurrowHole];
}

uint32_t gardenBudgetGetItemLimit() {
  return Budget()->costs->classes[kClassItem].limit;
}

uint32_t gardenBudgetGetItemMemoryOverhead() {
  return Budget()->costs->classes[kClassItem].cost;
}

uint32_t gardenBudgetGetItemMemory() {
  return Budget()->costs->classes[kClassItem].memory;
}

uint32_t gardenBudgetGetLimitMax() {
  return Budget()->costs->classes[kClassBurrow].limit;
}

uint32_t gardenBudgetGetLimitSizeA() {
  return Budget()->costs->classes[kClassBurrow].cost;
}

uint32_t gardenBudgetGetLimitSizeB() {
  return Budget()->costs->classes[kClassBurrow].memory;
}

uint32_t gardenBudgetGetItemCount() {
  return Budget()->typeCounts[kClassItem];
}

uint32_t gardenBudgetGetLimitedCount() {
  return Budget()->typeCounts[kClassBurrow];
}

uint32_t gardenBudgetGetTagCount() {
  return Budget()->tagLimitUnits;
}

uint32_t gardenBudgetGetLimitedTagCount() {
  return Budget()->tagLimitUnits;
}

uint32_t gardenBudgetGetGateCount() {
  return Budget()->gateCount;
}

// The special tags' counters in their order in the budget (+27564 to +27580); slot 4 is the last.
uint32_t gardenBudgetGetSpecialTagCount(uint32_t slot) {
  const gardenBudgetWorkspace_s* budget = Budget();
  switch (slot) {
    case 0:
      return budget->tag757Count;
    case 1:
      return budget->lampTagCount;
    case 2:
      return budget->tag767Count;
    case 3:
      return budget->tag2221Count;
    default:
      return budget->tag798Count;
  }
}

uint32_t gardenBudgetGetProduceCount() {
  return Budget()->countedCount;
}

int32_t gardenBudgetGetPlayerTag(uint32_t sceneId) {
  return ExceptionTag(Budget(), sceneId);
}

int32_t gardenBudgetGetSceneException(uint32_t sceneId) {
  return ExceptionTag(Budget(), sceneId);
}

int32_t gardenBudgetGetOff() {
  return Budget()->budgetOff;
}

int32_t gardenBudgetGetUnlimited() {
  return Budget()->budgetOff;
}

uint32_t* gardenBudgetGetIgnoreAccessories() {
  // budgetOff is a signed word; the caller sets and clears it as an unsigned one.
  return reinterpret_cast<uint32_t*>(&gardenBudgetGet()->budgetOff);
}

uint32_t gardenBudgetGetRefusedReason() {
  return Budget()->refusedMessage;
}

int32_t gardenBudgetGetOccupancyStale() {
  return static_cast<int32_t>(Budget()->occupancyDirty);
}

float gardenBudgetGetFullness() {
  return Budget()->occupancyLevel;
}

float gardenBudgetGetOccupancy() {
  return Budget()->occupancyLevel;
}

int32_t gardenBudgetRefuse(int32_t tag, uint32_t kind, uint32_t reason) {
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  budget->refusedTag = static_cast<uint32_t>(tag);
  budget->refusedMessage = reason;
  budget->refusedType = kind;
  return static_cast<int32_t>(reason);
}

void gardenBudgetAccept(int32_t tag, uint32_t kind) {
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  budget->acceptedTag = static_cast<uint32_t>(tag);
  budget->acceptedClass = kind;
  budget->refusedMessage = 0;
}

// The garden budget's fields, read through the budget.

uint32_t gardenBudgetGetLoadedMemory(const gardenBudget_s* budget) {
  return budget->totalCosts;
}

uint32_t gardenBudgetGetItemCount(const gardenBudget_s* budget) {
  return budget->totalTagCost;
}

uint32_t gardenBudgetGetItemLimit(const gardenBudget_s* budget) {
  return budget->memoryLimit;
}

uint32_t gardenBudgetGetMemoryUsed(const gardenBudget_s* budget) {
  return budget->memoryInUse;
}

uint32_t gardenBudgetGetMemoryReserved(const gardenBudget_s* budget) {
  return budget->audioInUse;
}

void* gardenBudgetGetItems(gardenBudget_s* budget) {
  return budget->budgetData.get();
}

uint32_t gardenBudgetItemsGetCount(const void* items) {
  // items is the budget asset (budgetData, its record gardenBudgetData_s): a word a tag.
  return static_cast<const gardenBudgetData_s*>(items)->costs[kTagStoreCrate];
}

uint32_t gardenBudgetGetTagItems(const gardenBudget_s* budget, int32_t tag) {
  return budget->budgetData->costs[tag];
}

uint32_t gardenBudgetGetStatsKnown(const gardenBudget_s* budget, int32_t tag) {
  return budget::PerTag().counts[tag];
}

uint32_t gardenBudgetGetMemoryKnown(const gardenBudget_s* budget) {
  return budget::PerTag().counts[kTagStoreCrate];
}

gardenBudgetLimits_s* gardenBudgetGetLimits(gardenBudget_s* budget) {
  // The limits are the costs table (gardenBudgetCostTable_s).
  return reinterpret_cast<gardenBudgetLimits_s*>(budget->costs.get());
}

uint32_t gardenBudgetGetClassCount(const gardenBudget_s* budget, uint32_t tagClass) {
  return budget->typeCounts[tagClass];
}

uint32_t gardenBudgetGetObjectCount(const gardenBudget_s* budget) {
  return budget->typeCounts[kClassStoreCrate];
}

uint32_t gardenBudgetGetKindCount(const gardenBudget_s* budget) {
  return budget->tagLimitUnits;
}

uint32_t gardenBudgetGetGateCount(const gardenBudget_s* budget) {
  return budget->gateCount;
}

uint32_t gardenBudgetGetTag757Count(const gardenBudget_s* budget) {
  return budget->tag757Count;
}

uint32_t gardenBudgetGetLampCount(const gardenBudget_s* budget) {
  return budget->lampTagCount;
}

uint32_t gardenBudgetGetTag767Count(const gardenBudget_s* budget) {
  return budget->tag767Count;
}

uint32_t gardenBudgetGetTag2221Count(const gardenBudget_s* budget) {
  return budget->tag2221Count;
}

uint32_t gardenBudgetGetTag798Count(const gardenBudget_s* budget) {
  return budget->tag798Count;
}

int32_t gardenBudgetGetSceneEntry(const gardenBudget_s* budget, uint32_t sceneId) {
  return ExceptionTag(budget, sceneId);
}

int32_t gardenBudgetGetExceptionState(const gardenBudget_s* budget) {
  return budget->budgetOff;
}

void gardenBudgetSetExceptionState(gardenBudget_s* budget, int32_t state) {
  budget->budgetOff = state;
}

float gardenBudgetGetFullShare(const gardenBudget_s* budget) {
  return budget->occupancyLevel;
}

void gardenBudgetSetRefusal(gardenBudget_s* budget, int32_t tag, uint32_t kind, uint32_t reason) {
  budget->refusedTag = static_cast<uint32_t>(tag);
  budget->refusedType = kind;
  budget->refusedMessage = reason;
}

void gardenBudgetClearRefusalReason(gardenBudget_s* budget) {
  budget->refusedMessage = 0;
}

void gardenBudgetSetPending(gardenBudget_s* budget, int32_t tag, uint32_t kind) {
  budget->acceptedTag = static_cast<uint32_t>(tag);
  budget->acceptedClass = kind;
}

// The budget's costs table.

uint32_t gardenBudgetLimitsGetClassMost(const gardenBudgetLimits_s* limits, uint32_t tagClass) {
  return Costs(limits)[tagClass].limit;
}

uint32_t gardenBudgetLimitsGetClassSize(const gardenBudgetLimits_s* limits, uint32_t tagClass) {
  return Costs(limits)[tagClass].cost;
}

uint32_t gardenBudgetLimitsGetClassMemory(const gardenBudgetLimits_s* limits, uint32_t tagClass) {
  return Costs(limits)[tagClass].memory;
}

uint32_t gardenBudgetLimitsGetMostObjects(const gardenBudgetLimits_s* limits) {
  return Costs(limits)[kClassStoreCrate].limit;
}

uint32_t gardenBudgetLimitsGetReserved(const gardenBudgetLimits_s* limits) {
  return Costs(limits)[kClassStoreCrate].cost;
}

uint32_t gardenBudgetLimitsGetNeeded(const gardenBudgetLimits_s* limits) {
  return Costs(limits)[kClassStoreCrate].memory;
}

// The garden's scene and sizes.

app::appScene_s* gardenMainGetScene(const gardenMain_s* garden) {
  return garden->scene;
}

app::appScene_s* gardenMainGetScene(gardenMain_s* garden) {
  return garden->scene;
}

void gardenMainSetScene(gardenMain_s* garden, app::appScene_s* scene) {
  garden->scene = scene;
}

int32_t gardenMainGetSize(const gardenMain_s* garden) {
  return garden->gardenWidth;
}

int32_t gardenMainGetHalfSize(const gardenMain_s* garden) {
  return garden->gardenHalfWidth;
}

int32_t gardenMainGetHalfWidth(const gardenMain_s* garden) {
  return garden->gardenHalfWidth;
}

int32_t gardenMainGetCursorLimitHalfWidth(const gardenMain_s* garden) {
  return garden->cursorLimitHalfWidth;
}

int32_t gardenMainGetAStarHalfSize(const gardenMain_s* garden) {
  return garden->perimeterFixedHalfWidth;
}

int32_t gardenMainGetPerimeterFixedHalfWidth(const gardenMain_s* garden) {
  return garden->perimeterFixedHalfWidth;
}

int32_t gardenMainGetMaxSize(const gardenMain_s* garden) {
  return garden->gardenMaxWidth;
}

int32_t gardenMainGetReach(gardenMain_s* garden) {
  return garden->gardenMaxWidth;
}

int32_t gardenMainGetMaxHalfSize(const gardenMain_s* garden) {
  return garden->gardenMaxHalfWidth;
}

int32_t gardenMainGetMaxHalfWidth(const gardenMain_s* garden) {
  return garden->gardenMaxHalfWidth;
}

int32_t gardenMainGetExtent(const gardenMain_s* garden) {
  return garden->gardenMaxHalfWidth;
}

// The original reads the garden's scene's first background (its node at +1644, 2400 into the avatar) and takes its
// diggable ground (+3712) when that avatar is of the diggable surface class (23).
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden) {
  constexpr uint32_t kSurfaceAvatarClass = 23;
  if (garden == nullptr || garden->scene == nullptr) {
    return nullptr;
  }
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden->scene);
  if (background == nullptr || background->objectInstance.defId != kSurfaceAvatarClass) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The fields the construct sets and the play tick clears.

int32_t* gardenMainGetCachedValue(gardenMain_s* garden) {
  return &garden->cachedGardenValue;
}

int32_t& gardenMainUnknown34(gardenMain_s* garden) {
  return garden->cachedGardenValue;
}

uint32_t* gardenMainGetCachedValueTick(gardenMain_s* garden) {
  return &garden->cachedGardenValueTick;
}

int32_t& gardenMainUnknown38(gardenMain_s* garden) {
  // The tick is an unsigned word; the construct sets it to -1 as a signed one.
  return reinterpret_cast<int32_t&>(garden->cachedGardenValueTick);
}

int32_t& gardenMainWidthResetFlag(gardenMain_s* garden) {
  return garden->gardenWidthReset;
}

uint32_t* gardenMainGetWayPointsBusy(gardenMain_s* garden) {
  // gardenWidthReset, also read as the way points being busy, a signed word read as an unsigned one.
  return reinterpret_cast<uint32_t*>(&garden->gardenWidthReset);
}

int32_t& gardenMainActiveForSave(gardenMain_s* garden) {
  return garden->activeForSave;
}

// The script's settings of the garden.

uint8_t* gardenMainGetTimeSplineAid(gardenMain_s* garden) {
  return garden->timeSplineAid;
}

int32_t* gardenMainGetHaveDiggableSurface(gardenMain_s* garden) {
  return &garden->haveDiggableSurface;
}

int32_t* gardenMainGetUnlockAll(gardenMain_s* garden) {
  return &garden->unlockStuff;
}

uint32_t* gardenMainUnlockOnBegin(gardenMain_s* garden) {
  // unlockStuff, a signed word read and cleared as an unsigned one.
  return reinterpret_cast<uint32_t*>(&garden->unlockStuff);
}

int32_t* gardenMainGetUnlockBasics(gardenMain_s* garden) {
  return &garden->unlockBasics;
}

uint32_t* gardenMainResetPlayerOnBegin(gardenMain_s* garden) {
  // unlockBasics, a signed word read and cleared as an unsigned one.
  return reinterpret_cast<uint32_t*>(&garden->unlockBasics);
}

int32_t* gardenMainGetHaveTables(gardenMain_s* garden) {
  return &garden->haveTables;
}

uint32_t gardenMainGetTablesSetUp(const gardenMain_s* garden) {
  return static_cast<uint32_t>(garden->haveTables);
}

int32_t* gardenMainGetGrowthAnims(gardenMain_s* garden) {
  return &garden->growthAnims;
}

float* gardenMainGetTimeOfDay(gardenMain_s* garden) {
  return &garden->timeStart;
}

float& gardenMainTimeStart(gardenMain_s* garden) {
  return garden->timeStart;
}

// The perimeter.

gardenPerimeterList_s* gardenMainGetPerimeterList(gardenMain_s* garden, uint32_t side) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  switch (side) {
    case 0:
      return &perimeter.topSentinel;
    case 1:
      return &perimeter.bottomSentinel;
    case 2:
      return &perimeter.leftSentinel;
    default:
      return &perimeter.rightSentinel;
  }
}

uint32_t* gardenMainGetPropsLanding(gardenMain_s* garden) {
  // numStonesWorking, a signed word the landing stones count down as an unsigned one.
  return reinterpret_cast<uint32_t*>(&garden->perimeter.numStonesWorking);
}

// The way point hubs and their markers.

int32_t gardenWayPointsGetCount(const gardenMain_s* garden) {
  return garden->wayPoints.hubCount;
}

int32_t gardenMainGetEntryPointCount(const gardenMain_s* garden) {
  return garden->wayPoints.hubCount;
}

int32_t gardenMainGetCameraPointCount(const gardenMain_s* garden) {
  return garden->wayPoints.hubCount;
}

gardenEntryPoint_s* gardenMainGetEntryPoint(const gardenMain_s* garden, int32_t index) {
  // The hub's marker (gardenHubMarker_s).
  return reinterpret_cast<gardenEntryPoint_s*>(garden->wayPoints.hubList[index].markerUnit.get());
}

const gardenCameraPoint_s* gardenMainGetCameraPoint(const gardenMain_s* garden, int32_t index) {
  // The hub's marker (gardenHubMarker_s): its position at +8, its pyr at +20 and its spawnPoint at +44.
  return reinterpret_cast<const gardenCameraPoint_s*>(HubMarker(garden, index));
}

gardenWayPointsHub_s* gardenMainGetHub(gardenMain_s* garden, int32_t index) {
  // The hub's marker (gardenHubMarker_s).
  return reinterpret_cast<gardenWayPointsHub_s*>(garden->wayPoints.hubList[index].markerUnit.get());
}

uint32_t gardenMainGetEntryPointInUse(const gardenMain_s* garden, int32_t index) {
  return static_cast<uint32_t>(garden->wayPoints.hubList[index].inUse);
}

int32_t gardenMainGetEntryPointMarker(const gardenMain_s* garden, int32_t index) {
  return HubMarker(garden, index)->spawnPoint;
}

int32_t gardenWayPointsGetMarker(const gardenMain_s* garden, int32_t index) {
  return HubMarker(garden, index)->spawnPoint;
}

float gardenEntryPointGetFacing(const gardenEntryPoint_s* point) {
  // An entry point is a hub's marker (gardenHubMarker_s).
  return reinterpret_cast<const gardenHubMarker_s*>(point)->common.pyr.y;
}

uint16_t gardenEntryPointGetMarker(const gardenEntryPoint_s* point) {
  return reinterpret_cast<const gardenHubMarker_s*>(point)->spawnPoint;
}

uint32_t gardenEntryPointGetArrival(const gardenEntryPoint_s* point) {
  return reinterpret_cast<const gardenHubMarker_s*>(point)->kind;
}

const ml::mlVec* gardenWayPointsHubGetPosition(const gardenWayPointsHub_s* hub) {
  // The strategies' hub is a hub's marker (gardenHubMarker_s).
  return &reinterpret_cast<const gardenHubMarker_s*>(hub)->common.pos;
}

int32_t gardenWayPointsHubGetKind(const gardenWayPointsHub_s* hub) {
  return static_cast<int32_t>(reinterpret_cast<const gardenHubMarker_s*>(hub)->kind);
}

// The bouncer board's species flags.

// The flags of a species tag (the guest indexes its arrays by tag - 3 unchecked; natively a tag that is no species
// reads 0).
int32_t gardenMainGetSpeciesUnlocked(const gardenMain_s* garden, int32_t species) {
  const int32_t index = tags::SpeciesOf(species);
  return index < 0 ? 0 : static_cast<int32_t>(gardenBouncerBoardFlags(&garden->bouncerBoard).unlocked[static_cast<size_t>(index)]);
}

int32_t gardenMainGetSpeciesBarred(const gardenMain_s* garden, int32_t tag) {
  const int32_t index = tags::SpeciesOf(tag);
  return index < 0 ? 0 : static_cast<int32_t>(gardenBouncerBoardFlags(&garden->bouncerBoard).allowed[static_cast<size_t>(index)]);
}

// The hidden items.

gardenHiddenItems_s* gardenMainGetHiddenItems(gardenMain_s* garden) {
  return &garden->hiddenItems;
}

const gardenHiddenItemsItem_s* gardenHiddenItemsGetItems(const gardenHiddenItems_s* hidden) {
  return hidden->items;
}

float gardenHiddenItemsGetDigRadius(const gardenHiddenItems_s* hidden) {
  return hidden->itemRadius;
}

const ml::mlVec* gardenHiddenItemsItemGetPos(const gardenHiddenItemsItem_s* items, int32_t index) {
  return &items[index].pos;
}

// The paving grid.

Ptr<avatar::avatarInst_s>* gardenMainGetPavingSquare(gardenMain_s* garden, int32_t column, int32_t row) {
  return &garden->paving.grid[column * kPavingCells + row].avatar;
}

avatar::avatarInst_s* gardenMainGetPavingSlab(const gardenMain_s* garden, uint32_t x, uint32_t z) {
  return garden->paving.grid[x * static_cast<uint32_t>(kPavingCells) + z].avatar;
}

uint32_t* gardenMainGetPavingColumnCount(gardenMain_s* garden, int32_t column) {
  return &garden->paving.columnCounts[column];
}

uint32_t* gardenMainGetPavingRowCount(gardenMain_s* garden, int32_t row) {
  return &garden->paving.rowCounts[row];
}

uint32_t* gardenMainGetGramophonesPlaying(gardenMain_s* garden) {
  // numTurntables, a signed word the gramophones count as an unsigned one.
  return reinterpret_cast<uint32_t*>(&garden->paving.numTurntables);
}

// The global effects.

uint32_t* gardenMainGetGlobalEffectCount(gardenMain_s* garden, uint32_t effect) {
  // refCount, a signed word the props count as an unsigned one.
  return reinterpret_cast<uint32_t*>(&garden->globalEffects.types[effect].refCount);
}

int32_t gardenMainGetResidentHappyBoost(const gardenMain_s* garden) {
  return garden->globalEffects.types[0].refCount;
}

int32_t gardenMainGetDrainModifierCount(const gardenMain_s* garden) {
  return garden->globalEffects.types[1].refCount;
}

float gardenMainGetDrainFactor(const gardenMain_s* garden) {
  return garden->globalEffects.types[1].value;
}

int32_t gardenMainGetMoneyMultiplierOn(const gardenMain_s* garden) {
  return garden->globalEffects.types[2].refCount;
}

float gardenMainGetMoneyMultiplier(const gardenMain_s* garden) {
  return garden->globalEffects.types[2].value;
}

int32_t gardenMainGetAggressionScaled(const gardenMain_s* garden) {
  return garden->globalEffects.types[3].refCount;
}

float gardenMainGetAggressionScale(const gardenMain_s* garden) {
  return garden->globalEffects.types[3].value;
}

int32_t gardenMainGetSickDelayCount(const gardenMain_s* garden) {
  return garden->globalEffects.types[4].refCount;
}

float gardenMainGetSickDelayScale(const gardenMain_s* garden) {
  return garden->globalEffects.types[4].value;
}

// Past the ten effects the original reads beyond its table; natively there is no function.
gardenGlobalEffectFunc gardenGlobalEffectGetStart(uint32_t effect) {
  return effect < kGlobalEffectUnits ? kGlobalEffectFuncs[effect].start : nullptr;
}

gardenGlobalEffectFunc gardenGlobalEffectGetEnd(uint32_t effect) {
  return effect < kGlobalEffectUnits ? kGlobalEffectFuncs[effect].end : nullptr;
}

// The modules made after the background.

scene::scenePinataFencePanels_s* gardenMainGetFencePanels(const gardenMain_s* garden) {
  return garden->fence->panels;
}

scene::scenePinataFencePosts_s* gardenMainGetFencePosts(const gardenMain_s* garden) {
  return garden->fence->posts;
}

scene::scenePinataFenceGatesWorkspace_s* gardenMainGetFenceGates(const gardenMain_s* garden) {
  return garden->fence->gates;
}

scene::scenePinataTriggerWorkspace_s* gardenMainGetTriggers(const gardenMain_s* garden) {
  return garden->trigger;
}

const pinata::pinataClockState_s* gardenMainGetClock(const gardenMain_s* garden) {
  return garden->time;
}

pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden) {
  return garden->time;
}

float gardenMainGetTimeSecs(const gardenMain_s* garden) {
  return garden->time->time;
}

float gardenMainGetTimeScale(const gardenMain_s* garden) {
  return garden->time->timeScale;
}

float gardenMainGetHuntRate(const gardenMain_s* garden) {
  return garden->time->timeScale;
}

support::supportPinataLabelWorkspace_s* gardenMainGetLabels(const gardenMain_s* garden) {
  return garden->label;
}

support::supportPinataLabelWorkspace_s* gardenMainGetLabelWorkspace(const gardenMain_s* garden) {
  return garden->label;
}

support::supportPinataLabelWorkspace_s* gardenMainGetLabelWorkspace(gardenMain_s* garden) {
  return garden->label;
}

support::supportPinataLabelWorkspace_s* gardenMainGetMainLabels(const gardenMain_s* garden) {
  return garden->mainLabel;
}

generator2::generator2Generator_s* gardenMainGetGenerator(const gardenMain_s* garden) {
  return garden->gen;
}

void gardenMainSetGenerator(gardenMain_s* garden, generator2::generator2Generator_s* generator) {
  garden->gen = generator;
}

// The helpers' scene controls. The garden keeps each as its scene control base (Ptr<scene::sceneControlObjInst_s>);
// the slots the controllers register in are those fields, typed as the controllers' own structs, each of which starts
// with that base.

Ptr<entity::scenecontrol::entitySceneControlPinataStorkInst_s>* gardenMainGetStorkController(gardenMain_s* garden) {
  return reinterpret_cast<Ptr<entity::scenecontrol::entitySceneControlPinataStorkInst_s>*>(&garden->stork);
}

scene::sceneControlObjInst_s* gardenMainGetSeedosController(const gardenMain_s* garden) {
  return garden->seedos;
}

void gardenMainSetSeedosController(gardenMain_s* garden, scene::sceneControl_s* controller) {
  garden->seedos = controller;
}

entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden) {
  return &garden->dastardos;
}

entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden) {
  return &garden->ruffians;
}

entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffianLists(gardenMain_s* garden) {
  return &garden->ruffians;
}

scene::sceneControlObjInst_s* gardenMainGetRuffians(const gardenMain_s* garden) {
  entity::entitySceneControlPinataRuffiansInst_s* controller = garden->ruffians.ruffiansControllerInst;
  return controller != nullptr ? &controller->base : nullptr;
}

Ptr<entity::scenecontrol::entitySceneControlPinataDedosInst_s>* gardenMainGetDedosController(gardenMain_s* garden) {
  return reinterpret_cast<Ptr<entity::scenecontrol::entitySceneControlPinataDedosInst_s>*>(&garden->dedos);
}

Ptr<void>& gardenMainChallenges(gardenMain_s* garden) {
  return garden->challenges;
}

entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s* gardenMainGetChallengesRuntime(const gardenMain_s* garden) {
  return static_cast<entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(garden->challenges.get());
}

void gardenMainSetChallenges(gardenMain_s* garden, entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s* challenges) {
  garden->challenges = challenges;
}

scene::sceneControl_s* gardenMainGetHelpersController(const gardenMain_s* garden) {
  return garden->helpers;
}

void gardenMainSetHelpersController(gardenMain_s* garden, scene::sceneControl_s* controller) {
  garden->helpers = controller;
}

scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden) {
  return garden->doctor;
}

Ptr<entity::scenecontrol::entitySceneControlPinataDoctorInst_s>* gardenMainGetDoctorController(gardenMain_s* garden) {
  return reinterpret_cast<Ptr<entity::scenecontrol::entitySceneControlPinataDoctorInst_s>*>(&garden->doctor);
}

entity::scenecontrol::entitySceneControlPinataDoctorInst_s* gardenMainGetDoctorControl(gardenMain_s* garden) {
  // The doctor's scene control starts with its base.
  return reinterpret_cast<entity::scenecontrol::entitySceneControlPinataDoctorInst_s*>(garden->doctor.get());
}

Ptr<entity::scenecontrol::entitySceneControlPinataBuilderInst_s>* gardenMainGetBuilderController(gardenMain_s* garden) {
  return reinterpret_cast<Ptr<entity::scenecontrol::entitySceneControlPinataBuilderInst_s>*>(&garden->builder);
}

scene::sceneControl_s* gardenMainGetTinkerController(const gardenMain_s* garden) {
  return garden->tinker;
}

scene::sceneControlObjInst_s* gardenMainGetTinkerSceneControl(const gardenMain_s* garden) {
  return garden->tinker;
}

Ptr<entity::scenecontrol::entitySceneControlPinataTinkerInst_s>* gardenMainGetTinkerController(gardenMain_s* garden) {
  return reinterpret_cast<Ptr<entity::scenecontrol::entitySceneControlPinataTinkerInst_s>*>(&garden->tinker);
}

entity::scenecontrol::entitySceneControlPinataTinkerInst_s* gardenMainGetTinkerControl(gardenMain_s* garden) {
  // The tinker's scene control starts with its base.
  return reinterpret_cast<entity::scenecontrol::entitySceneControlPinataTinkerInst_s*>(garden->tinker.get());
}

Ptr<entity::scenecontrol::entitySceneControlPinataHunterInst_s>* gardenMainGetHunterController(gardenMain_s* garden) {
  return reinterpret_cast<Ptr<entity::scenecontrol::entitySceneControlPinataHunterInst_s>*>(&garden->hunter);
}

entity::scenecontrol::entitySceneControlPinataStoreInst_s* gardenMainGetStore(const gardenMain_s* garden) {
  // The store's scene control starts with its base.
  return reinterpret_cast<entity::scenecontrol::entitySceneControlPinataStoreInst_s*>(garden->store.get());
}

void gardenMainSetStore(gardenMain_s* garden, entity::scenecontrol::entitySceneControlPinataStoreInst_s* store) {
  garden->store = reinterpret_cast<scene::sceneControlObjInst_s*>(store);
}

// The butterfly evolve tables. Evolve types run 5 to 13 and journal options 13 to 21; the original reads any value at
// the same offsets.

int32_t gardenMainGetSpeciesTag(gardenMain_s* garden, int32_t evolveType) {
  return ButterflyEntry(garden, evolveType)->tag;
}

int32_t gardenMainGetOptionAnimal(const gardenMain_s* garden, uint32_t option) {
  return ButterflyEntry(garden, static_cast<int32_t>(option - kFirstEvolveOption) + kFirstEvolveType)->tag;
}

const requirements::reqAnimal_Structure_s* gardenMainGetRequirement(const gardenMain_s* garden, uint32_t index) {
  return RequirementTable(garden, index);
}

const requirements::reqAnimal_Structure_s* gardenMainGetSpeciesRequirement(const gardenMain_s* garden, int32_t index) {
  return RequirementTable(garden, static_cast<uint32_t>(index));
}

const requirements::reqAnimal_Structure_s* gardenMainGetRequirementSet(const gardenMain_s* garden, uint32_t set) {
  return RequirementTable(garden, set - static_cast<uint32_t>(kFirstEvolveType));
}

// The shops.

gardenShopItems_s* gardenMainGetShopItems(gardenMain_s* garden, int32_t shop) {
  // The shop's item list (ds::dsList2_s).
  return reinterpret_cast<gardenShopItems_s*>(&garden->shops[shop].items);
}

uint32_t gardenMainGetShopFlags(const gardenMain_s* garden, int32_t shop) {
  return garden->shops[shop].flags;
}

float gardenMainGetShopRate(const gardenMain_s* garden, int32_t shop) {
  return garden->shops[shop].rate;
}

float gardenMainGetShopSellRate(const gardenMain_s* garden, int32_t shop) {
  return garden->shops[shop].sellRate;
}

int32_t* gardenMainGetShopBudgetEntry(gardenMain_s* garden, int32_t shop) {
  return &garden->shops[shop].unknown_24;
}

// The shop's ui and the seconds played.

int32_t& gardenMainShopBorderId(gardenMain_s* garden) {
  return garden->shopBorder;
}

Ptr<avatar::avatarInst_s>* gardenMainGetSelectedAvatar(gardenMain_s* garden) {
  return &garden->menuTarget;
}

int32_t gardenMainGetNameId(const gardenMain_s* garden) {
  return static_cast<int32_t>(garden->uiSceneHandle);
}

uint32_t gardenMainGetUiSceneHandle(const gardenMain_s* garden) {
  return garden->uiSceneHandle;
}

float gardenMainGetPlayedSeconds(const gardenMain_s* garden) {
  return garden->playedSecs;
}

float& gardenMainPlayedSeconds(gardenMain_s* garden) {
  return garden->playedSecs;
}

// The tag table cache and the crates on their way.

uint32_t gardenMainGetTagCached(const gardenMain_s* garden, int32_t tag) {
  return static_cast<uint32_t>(gardenMainTagTableCache(garden).counts[static_cast<size_t>(tag)]);
}

int32_t gardenMainGetLoopsAllowed(const gardenMain_s* garden) {
  return gardenMainTagTableCache(garden).counts[kTagJukeboxLoops];
}

int32_t& gardenMainTagCacheDirty(gardenMain_s* garden) {
  return garden->tagTableCacheDirtyFlag;
}

uint32_t& gardenMainTagCacheNext(gardenMain_s* garden) {
  return garden->tagTableCacheTimeUntilNextUpdate;
}

Ptr<ds::dsList2_s>& gardenMainPendingCrates(gardenMain_s* garden) {
  return garden->pendingCrates;
}

const ds::dsList2_s* gardenMainGetPendingCrates(const gardenMain_s* garden) {
  return garden->pendingCrates;
}

ds::dsList2_s* gardenMainGetJoinAvatars(const gardenMain_s* garden) {
  // The crates on their way: the join messages add a block (the avatar's game id, then its base tag) for each avatar
  // that arrives from another box.
  return garden->pendingCrates;
}

// The sizes.

uint32_t gardenMainWorkspaceSize() {
  return static_cast<uint32_t>(sizeof(gardenMain_s));
}

uint32_t gardenMainPendingCrateSize() {
  return static_cast<uint32_t>(sizeof(gardenPendingCrate_s));
}

}  // namespace detip::native::garden
