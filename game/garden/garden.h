#pragma once

// garden, native (stage 2): the garden's functions (stage 1 game/garden): its dimensions and regions, the budget, the
// A* boundary, the perimeter of stones and its box, the way point hubs and entry points, the paving and obstacles,
// the hidden items, the global effects, the shop, the totem pole, the mate records and the saves of all of them.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/garden/garden_types.h"
#include "game/serialise/serialise_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)
struct cursorArea_s;  // the area a cursor tool covers

}  // namespace detip::native::cursor

namespace detip::native::live {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveMsgAddress_s;  // where a member's box is

}  // namespace detip::native::platform::online

namespace detip::native::ui {

struct uiXuiScene_s;  // an XUI scene object (game/ui)

}  // namespace detip::native::ui

namespace detip::native::scene {

struct sceneRegion_s;  // a region of the scene's regions

}  // namespace detip::native::scene

namespace detip::native::garden {

struct gardenShopBorder_s;   // the shop's border, a ShopBorder XUI scene (stage 1 game/ui)
struct gardenTabScene_s;     // an avatar info scene with tab entries (stage 1 game/ui)
struct gardenAvatarInfoTab_s;  // a tab of the avatar info scene (stage 1 game/ui)
struct gardenEntryPointAsset_s;  // an entry point asset (garden_entrypoint_types.h)

// The lists the perimeter's stones hang off: a sentinel node, the stones after it through their nodes.
using gardenPerimeterList_s = ds::dsLinkedListNode_s;

// What gardenAStarForEachRingPosition hands each position of its rings to (meSetAStarBoundaryNode,
// meResetAStarBoundaryNode).
using gardenRingCallback = void (*)(const gardenMain_s* garden, astar::aStarData_s* aStarData, const ml::mlVec* pos);

// The global garden budget (the guest's gardenBudgetWorkspace_s at 0x83A5A8A8): a native allocation made on first
// use. Native only, unmarked: the original reads the global in place.
gardenBudgetWorkspace_s* gardenBudgetGet();

// The garden's side tables sized by the tag registry (docs/native_tags.md 3.3), native only: the bouncer board's flags
// by species index and the tag table cache by tag id, each made on first use (sized tags::SpeciesCount() and
// tags::End(), cleared) and freed by gardenMainDestruct.
gardenSpeciesFlags_s& gardenBouncerBoardFlags(gardenBouncerBoardWorkspace_s* board);
const gardenSpeciesFlags_s& gardenBouncerBoardFlags(const gardenBouncerBoardWorkspace_s* board);
gardenTagTableCache_s& gardenMainTagTableCache(gardenMain_s* garden);
const gardenTagTableCache_s& gardenMainTagTableCache(const gardenMain_s* garden);

// garden_astar.cpp
int32_t gardenAStarIsBoundaryNode(gardenMain_s* garden, int32_t node);
void meCreateConfinedArea(const gardenMain_s* garden, astar::aStarData_s* aStarData);
void meSetAStarBoundaryNode(const gardenMain_s* garden, astar::aStarData_s* aStarData, const ml::mlVec* pos);
void meResetAStarBoundaryNode(const gardenMain_s* garden, astar::aStarData_s* aStarData, const ml::mlVec* pos);
void meHandleSpeciesUnlockedMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void gardenBudgetSendSpeciesUnlocked(int32_t tag, uint32_t flags);
void gardenAStarSendSpeciesState(void* target);
void meHandleSpeciesStateMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void gardenAStarForEachRingPosition(const gardenMain_s* garden, astar::aStarData_s* aStarData, float radius, gardenRingCallback callback);

// garden_budget.cpp
void gardenBudgetSetSpeciesAllowed(gardenMain_s* garden, int32_t tag, uint32_t allowed);
void gardenBudgetUnlockSpecies(gardenMain_s* garden, int32_t species, uint32_t a);
void gardenBudgetSetException(int32_t tag, int32_t value);
int32_t gardenBudgetIsSubGardenOrLangstonShowing();
int32_t gardenBudgetIsInSubGardenOrLangston();
int32_t gardenBudget_meIsCountedType(uint32_t type);
int32_t gardenBudgetIsStarterTag(int32_t tag);
int32_t gardenBouncerBoardWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenBouncerBoardWorkspace_s* workspace);
void gardenBudgetTick();
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);
void gardenBudgetSetAvatar(gardenMain_s* garden, avatar::avatarInst_s* avatar);
void gardenBudgetConstruct();
uint32_t gardenBudgetCanUnlockSpecies(int32_t tag);
void gardenBudgetAddTag(int32_t tag, int32_t tagClass);
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass);
void meUpdateOccupancyLevels();
float gardenBudgetGetTagShare(int32_t tag);
int32_t gardenBudgetGetIsItemAvailable(int32_t item, int32_t* refusedTag);
int32_t gardenBudgetGetIsTagAvailableEx(int32_t tag, int32_t* limitTag);

// garden_entrypoint.cpp
void gardenBudgetSendTagWontFitEvent(int32_t tag, int32_t tagClass);
uint32_t gardenEntryPointGetUnusedEntryPoint(gardenMain_s* garden, int32_t tag, int32_t mode, int32_t firstFlag, ml::mlVec* outPos, int32_t* outHub, uint32_t type, Ptr<ds::dsHandleUnit_s>* found, int32_t secondFlag);
int32_t gardenEntryPointGetPeekWalkthroughMarkers(int32_t tag, int32_t* peekMarker, int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker);
int32_t meGetPeekWalkthroughMarkers(const gardenEntryPointAsset_s* asset, int32_t* peekMarker, int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker);
void meFindEntryPointAsset(uint8_t* entryAsset, int32_t tag);

// garden_feature.cpp
gardenFeatureInst_s* gardenFeatureInstAlloc(const char* aid);
void gardenFeatureInstFree(gardenFeatureInst_s* features);
void gardenFeatureHappyMeterEventStart(gardenMain_s* garden);
void gardenFeatureHappyMeterEventEnd(gardenMain_s* garden);

// garden_globaleffects.cpp
void gardenGlobalEffects_meForceWeather(const gardenMain_s* garden, uint32_t type);
void gardenGlobalEffects_meReleaseForcedWeather(const gardenMain_s* garden, uint32_t type);
int32_t gardenGlobalEffectsUnit_Serialise(serialise::serialiseStream_s* stream, gardenGlobalEffectsUnit_s* unit);
int32_t gardenGlobalEffectsWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenGlobalEffectsWorkspace_s* workspace);
void gardenGlobalEffectsNetSyncSendActive(void* address);
void gardenGlobalEffectsNetSyncHandleActive(live::liveMsg_s* msg, uint32_t offset);
void gardenGlobalEffectsNetSyncSendEffect(uint32_t type, uint32_t active);
void gardenGlobalEffectsNetSyncHandleEffect(live::liveMsg_s* msg, uint32_t offset);
uint32_t gardenGlobalEffectsIsSyncedEffectActive(const gardenMain_s* garden, int32_t type);

// garden_hiddenitems.cpp
void gardenHiddenItemsGenerateNewBatchOfItems(gardenMain_s* garden);
void gardenHiddenItemsConstruct(gardenMain_s* garden);
void gardenHiddenItemsTryDigNearest(gardenMain_s* garden, const ml::mlVec* pos, float radius, cursor::cursorInst_s* cursor);
int32_t meGetNearestHiddenItemIndex(const gardenHiddenItemsWorkspace_s* hidden, const ml::mlVec* pos, float radius, float* distance);
int32_t gardenHiddenItemsItem_Serialise(serialise::serialiseStream_s* stream, gardenHiddenItemsItem_s* item);
void gardenHiddenItemsDigInArea(gardenMain_s* garden, cursor::cursorInst_s* cursor, cursor::cursorArea_s* area);
void gardenHiddenItemsNotifyDig(app::appScene_s* scene, gardenHiddenItemsWorkspace_s* hidden, gardenHiddenItemsItem_s* item, cursor::cursorInst_s* cursor, float radius);
int32_t gardenHiddenItemsWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenHiddenItemsWorkspace_s* hidden);

// garden_hiddenitems/garden_hiddenitems_netsync.cpp
int32_t gardenHarvestMenuWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenHarvestMenuWorkspace_s* workspace);
void gardenHiddenItemsNetSyncSendBatchOfItems(const platform::online::liveMsgAddress_s* address, gardenHiddenItems_s* items, uint32_t reset);
void gardenHiddenItemsNetSyncHandleBatchOfItems(live::liveMsg_s* msg, uint32_t offset);
void gardenHiddenItemsNetSyncSendItemRemoved(const ml::mlVec* pos);
void gardenHiddenItemsNetSyncHandleItemRemoved(live::liveMsg_s* msg, uint32_t offset);

// garden_main.cpp
int32_t meCalculateForestHalfWidth(const gardenMain_s* garden);
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetTopMostGardenScene();
void meGardenMainUpdateDimensions(gardenMain_s* garden, int32_t width, int32_t widthReset, uint32_t keepReset);
int32_t meSetTabEntryValue(gardenTabScene_s* scene, uint32_t entry, int32_t value);
gardenMain_s* gardenMainGetTopMostGarden();
uint32_t AvatarInfoTab__CanBeSelected(const gardenAvatarInfoTab_s* tab);
void gardenMainSetParameters(gardenMain_s* garden, int32_t width, int32_t height, int32_t depth, uint32_t dimensions);
int32_t gardenMainUpdateGardenWidthFromProfile(gardenMain_s* garden);
void gardenMainUpdateGardenWidth(gardenMain_s* garden, int32_t width);
void j_XuiClass_Scene__CloseImmediately(ui::uiXuiScene_s* scene, uint32_t fromHandle);
void gardenMainPostBackgroundConstruct(gardenMain_s* garden, uint32_t fromSave);
void gardenMainResetIgnorePlayerPoints(gardenMain_s* garden);
void gardenMainUpdateGardenTagTableCache(gardenMain_s* garden);
int32_t gardenMainWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenMain_s* garden);
void gardenMainDestruct(gardenMain_s* garden, uint32_t last);

// garden_mate.cpp
void gardenMateLaunchMateMiniGame(gardenMain_s* garden, void* mating);
int32_t gardenMateRecord_Serialise(serialise::serialiseStream_s* stream, gardenMateRecord_s* record);

// garden_name.cpp
void gardenNameShowBorder(gardenMain_s* garden);
int32_t gardenNameWorkspace_Serialise(serialise::serialiseStream_s* stream, char* name);
void gardenObstacleSpawnFromMarkers(gardenMain_s* garden);

// garden_paving.cpp
void gardenObstacle_meSetIdleAnim(avatar::avatarInst_s* avatar);
void gardenObstacleRemoveForAvatar(gardenMain_s* garden, avatar::avatarInst_s* avatar);
void gardenObstacle_meRemovePassable(gardenMain_s* garden);
int32_t gardenObstacleWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenObstacleWorkspace_s* workspace);
void gardenPavingRegisterPavingtAtPos(gardenMain_s* garden, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t remove);
float gardenPavingGetPavingFactorAtPos(gardenMain_s* garden, const ml::mlVec* pos);
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos);
int32_t gardenPaving_meFindFirstUsedLine(gardenMain_s* garden, uint32_t axis, uint32_t direction);
void gardenPaving_meGetPavingArrayIndicesForPos(gardenMain_s* garden, const ml::mlVec* pos, int32_t* column, int32_t* row);
void gardenPaving_meFlattenGroundUnder(avatar::avatarInst_s* inst, const ml::mlVec* pos);

// garden_perimeter.cpp
void gardenPerimeterSetParameters(gardenMain_s* garden, int32_t length);
void meDeleteStones(gardenMain_s* garden, app::appScene_s* scene, uint32_t removeAvatars);
void meReleaseStoneMem(gardenPerimeterStone_s* stone, int32_t count, int32_t removeAvatars);
int32_t gardenPerimeterStaticWorkspace_Serialise(serialise::serialiseStream_s* stream, int32_t* workspace);
void gardenPerimeterRemoveLinkWithKey(gardenPerimeterList_s* list, avatar::avatarInst_s* avatar);
int32_t gardenPerimeterStone_Serialise(serialise::serialiseStream_s* stream, gardenPerimeterStone_s* stone);
void gardenPerimeterTick(gardenMain_s* garden);
int32_t meGetRepositioningEdgeOrCorner(const avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t halfDepth, int32_t halfWidth);
int32_t gardenPerimeterNumStones_Serialise(serialise::serialiseStream_s* stream, gardenPerimeterNumStones_s* counts);
void meUpdateStones(gardenMain_s* garden, app::appScene_s* scene);
void gardenPerimeterReturnStrayStones(gardenMain_s* garden);
void terrain_meUpdateWhiteLine(gardenMain_s* garden);
void meCreateStones(gardenMain_s* garden, app::appScene_s* scene);
void meAddStone(app::appScene_s* scene, gardenPerimeterList_s* list, ml::mlVec* pos, const ml::mlVec* target, int32_t snapToGround);
int32_t meFindUnOccupiedPos(ml::mlVec* pos, app::appScene_s* scene, avatar::avatarInst_s* avatar);
void meGetNewNonResidentPos(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t edge, int32_t halfWidth);
void meUpdateEdge(app::appScene_s* scene, gardenPerimeterList_s* list, ml::mlVec* corner, float spacing, float previousSpacing, int32_t previous, uint32_t axis, int32_t added);
void gardenPerimeterConstruct(gardenMain_s* garden, uint32_t serialising);
void gardenPerimeter_meSetMode(gardenMain_s* garden, gardenPerimeterWorkspace_s* perimeter, int32_t mode);
void meRepositionActorsAndProps(gardenMain_s* garden, app::appScene_s* scene);
int32_t gardenPerimeterWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenPerimeterWorkspace_s* perimeter);

// garden_perimeterbox.cpp
int32_t gardenPerimeterBoxWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenPerimeterBoxWorkspace_s* workspace);
void gardenPerimeterBoxConstruct(gardenMain_s* garden);
int32_t gardenPerimeterBox_Serialise(serialise::serialiseStream_s* stream, gardenPerimeterBoxPosition_s* box);
const ml::mlVec* gardenPerimeterBoxGetNearest(gardenMain_s* garden, const ml::mlVec* pos);
void meAddCorners(gardenPerimeterBoxWorkspace_s* positions, float depth, float width, uint32_t sections);
void meAddSide(gardenPerimeterBoxPosition_s* out, ml::mlVec* cursor, const ml::mlVec* half, const ml::mlVec* step, int32_t count);
void meAddSides(gardenPerimeterBoxWorkspace_s* positions, float depth, float width, uint32_t sections);
int32_t gardenPerimeterBoxGetAStarPosWithinClose(gardenMain_s* garden, const ml::mlVec* box, ml::mlVec* out, float space);

// garden_region.cpp
int32_t gardenRegionContainsPosition(const scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);
int32_t gardenRegionGetClosestBoundaryPoint(scene::sceneRegionWorkspace_s* regions, uint32_t type, const ml::mlVec* pos, ml::mlVec* out, uint32_t a);
void gardenRegionConstruct(gardenMain_s* garden);
void gardenRegionSetExclusionRegion(gardenMain_s* garden, int32_t id, uint32_t exclude);
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);
scene::sceneRegion_s* gardenRegionGetSceneRegion(gardenMain_s* garden, int32_t id);
int32_t gardenRegionGetRandomPosInRegionExclusive(gardenMain_s* garden, int32_t region, ml::mlVec* pos);
int32_t gardenRegionGetClosestRegionId(gardenMain_s* garden, const ml::mlVec* pos);
int32_t gardenRegionContainsPositionNudged(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);

// garden_shop.cpp
gardenShopBorder_s* gardenShopGetShopBorder(gardenMain_s* garden);
void gardenShopTransToShop(gardenMain_s* garden);
void gardenShopInit(gardenMain_s* garden);
void gardenShopExitShopping(gardenMain_s* garden, cursor::cursorInst_s* cursor, uint32_t how, uint32_t a);
uint32_t gardenShopOpenShop(gardenMain_s* garden, cursor::cursorInst_s* cursor, int32_t kind, int32_t withTool, uint32_t sceneId, avatar::avatarInst_s* item);

// garden_totempole.cpp
void gardenTotemPoleConstruct(gardenMain_s* garden);
void gardenTotemPoleTryAddHeads(gardenMain_s* garden);
void gardenTotemPoleRemoveHead(gardenMain_s* garden, avatar::avatarInst_s* head);
avatar::avatarInst_s* gardenTotemPoleTryAddHead(gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* head, int32_t sayIt, int32_t setStat);
avatar::avatarInst_s* gardenTotemPoleGetHeadFromTag(gardenMain_s* garden, int32_t tag);
int32_t gardenTotemPoleWorkspace_Serialise(serialise::serialiseStream_s* stream, Ptr<avatar::avatarInst_s>* totemPole);

// garden_waypoint.cpp
void meGetMarkers(gardenWayPointWorkspace_s* wayPoints, app::appScene_s* scene);
void gardenWayPointDestruct(gardenMain_s* garden);
void gardenWayPointsSetHubInUse(gardenMain_s* garden, int32_t hub, uint32_t marker, uint32_t user);
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t marker);
int32_t gardenWayPointHub_Serialise(serialise::serialiseStream_s* stream, gardenWayPointHub_s* hub);
int32_t gardenWayPointWorkspace_Serialise(serialise::serialiseStream_s* stream, gardenWayPointWorkspace_s* wayPoints);
int32_t meIsWaypointSuitable(ds::dsHandleUnit_s* group, int32_t tag, const ml::mlVec* pos, uint32_t direction, Ptr<ds::dsHandleUnit_s>* found);
int32_t meFindSuitableWaypointInHubForTag(gardenMain_s* garden, int32_t hub, int32_t tag, uint32_t direction, ml::mlVec* out, Ptr<ds::dsHandleUnit_s>* found);
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t type, int32_t tag, Ptr<ds::dsHandleUnit_s>* found);

}  // namespace detip::native::garden
