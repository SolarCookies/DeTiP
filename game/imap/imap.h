#pragma once

// imap, the influence maps, native: the maps' cell formats, influences, cells and items, their combination and
// analysis, the flood fill that spreads a source's influence, the update policies that refresh a map, and the imap
// system and thread that refresh them away from the main thread.
//
// The five imap classes plug into the native obj module: each ClassFuncGet fills a function table of host functions on
// its first call, and imapClassFuncGetInstall hands the getters to the class table. The class functions whose
// parameters are the class's own types reach their table's obj slots through adapters of the slot's type.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/imap/imap_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::imap {

// imap_analysis.cpp
uint32_t imapAnalysisFindNearestList(const imapInst_s* map, const imapCoord_s* from, const imapCoord_s* to, app::appScene_s* scene, ds::dsList2_s* list);
uint32_t imapAnalysisFindWithinRangeInclusive(const imapInst_s* map, uint32_t flags, uint32_t regionMode, float low, float high, app::appScene_s* scene, ds::dsList2_s* list);
uint32_t imapAnalysisFindAboutThreshold(const imapInst_s* map, uint32_t flags, uint32_t regionMode, app::appScene_s* scene, float threshold, ds::dsList2_s* list);
uint32_t imapAnalysisFindNearestRandom(const imapInst_s* map, const imapCoord_s* from, const imapCoord_s* to, app::appScene_s* scene, imapCoord_s* out);

// imap_cellformat.cpp, imap_cellformat/imap_cellformat_params.cpp
obj::objFunc_s* imapCellFormatClassFuncGet();
void imapCellFormatClassFuncInit(imapCellFormatFunc_s* funcs);
void imapCellFormatParamsInit(imapCellFormatParams_s* params);
int32_t imapCellFormat_meInstConstruct(imapCellFormatInst_s* inst, const imapCellFormatParams_s* params);
void imapCellFormat_meInstDestruct(imapCellFormatInst_s* inst);
void imapCellFormatInstCopy(imapCellFormatInst_s* inst, const imapCellFormatInst_s* source);
imapCellFormatInst_s* imapCellFormatInstCopyConstruct(const imapCellFormatInst_s* source);
void imapCellFormatInstAddInfluence(imapCellFormatInst_s* inst, const imapInfluenceCommon_s* influence);
void imapCellFormat_meClearInfluenceList(imapCellFormatInst_s* inst);
int32_t imapCellFormatInst_Serialise(serialise::serialiseStream_s* stream, imapCellFormatInst_s* inst);

// imap_cellitem.cpp, imap_cellitem/imap_cellitem_source.cpp
void imapCellItemIndexAddItem(const imapData_s* data, imapCellItemIndex_s* index, imapCellItem_s* item);
void imapCellItemSourceDestroy(imapData_s* data, const imapCellItem_s* item);
int32_t imapCellItemIndex_Serialise(serialise::serialiseStream_s* stream, imapCellItemIndex_s* index);
int32_t imapCellItem_Serialise(serialise::serialiseStream_s* stream, imapCellItem_s* item);

// imap_combine.cpp, imap_combine/imap_combine_cellformat.cpp
void imapCombineCreateMapFromMultiMapInfluenceWeightedSum(const imapInst_s* result, const Ptr<imapInst_s>* maps, uint32_t numMaps, const imapCombineInfluenceWeight_s* weights, uint32_t numWeights);
imapInst_s* imapCombineCreateMapFromFreshness(const imapInst_s* source, float staleFull, float freshFull, float threshold);
imapInst_s* meCreateResultsMap(app::appScene_s* scene, const imapData_s* sourceMapData, uint32_t numCellsX, uint32_t numCellsZ);
void imapCombineCellFormat_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* imapCombineCellFormatClassFuncGet();
void imapCombineCellFormatParamsInit(imapCellFormatParams_s* params);
int32_t imapCombineCellFormat_meInstConstruct(imapCellFormatInst_s* inst, const imapCellFormatParams_s* params);
imapCellFormatInst_s* imapCombineCellFormat_meCopyConstruct(const imapCellFormatInst_s* source);
int32_t imapCombineInfluenceWeight_Serialise(serialise::serialiseStream_s* stream, imapCombineInfluenceWeight_s* weight);

// imap_coord.cpp
int32_t imapCoord_Serialise(serialise::serialiseStream_s* stream, imapCoord_s* coord);

// imap_coord/imap_coord_list.cpp
imapCoordListCallbackContext_s* imapCoordListGetCallbackContext();
int32_t meCompareCellsAscending(const void* a, const void* b);
int32_t meCompareCellsDescending(const void* a, const void* b);

// imap_data.cpp
void imapDataCopyItems(const imapData_s* source, imapData_s* target);
void imapDataClearInfluenceValues(const imapData_s* data, float value);
int32_t imapData_Serialise(serialise::serialiseStream_s* stream, imapData_s* data);
imapData_s* imapDataCreate(app::appScene_s* scene, imapCellFormatInst_s* cellFormat, const mlVec* centre, uint32_t width, uint32_t depth, uint32_t ownsCellFormat, uint32_t withItems);
void imapDataDestroy(imapData_s* data);

// imap_data/imap_data_cell.cpp
void imapDataCellSetInfluenceValue(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex, float value);
void imapDataCellAddToInfluenceValue(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex, float delta);
void imapDataCellAddInfluenceSource(imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex, float value, const mlVec* wp, void* representedInstance);
void meRemoveItemLinks(imapData_s* data, const imapCellItem_s* item, uint32_t cellIndex);
imapCellItem_s* imapDataCellItemCreate(imapData_s* data, uint32_t type, const mlVec* wp);
float imapDataCellGetInfluenceValue(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex);
int32_t imapDataCellGetIMapCoordsFromWp(const imapData_s* data, const mlVec* wp, imapCoord_s* coord);
void imapDataCellGetMinMaxWp(const imapData_s* data, mlVec* min, mlVec* max, const imapCoord_s* coord);

// imap_data/imap_data_cell/imap_data_cell_passability.cpp
void imapDataCellPassability_meGetStartEndNodes(astar::aStarNodeList_s** start, astar::aStarNodeList_s** end, const mlVec* min, const mlVec* max, uint32_t side, astar::aStarData_s* aStar);
void imapDataCellPassability_meGrabPermissableEntryAStarNodes(astar::aStarNodeList_s** out, mlVec* min, mlVec* max, const imapData_s* cellData, const imapCoord_s* coords, const mlVec* centre, uint32_t side, float margin, app::appScene_s* scene);
void mePreserveNodesInList(Ptr<ds::dsList_s>* preserved, const astar::aStarNodeList_s* nodes, const astar::aStarData_s* aStar);
void meRestoreNodesInList(const ds::dsList_s* preserved, const astar::aStarData_s* aStar);
void meMeEnsureStartNodesAreUnrestricted(const astar::aStarData_s* aStarData, const astar::aStarNodeList_s* nodes, uint32_t side);
float meCalculateCheapestPathCost(uint32_t* outTried, uint32_t* outFailed, float* outTotal, astar::aStarInst_s* inst, const astar::aStarNodeList_s* start, const astar::aStarNodeList_s* end, int32_t startCount, int32_t endCount, float worstPerNode, float cheapest, const mlVec* point, app::appScene_s* scene);
void imapDataCellPassability_meGrabBoundaryAStarNodes(astar::aStarNodeList_s** listHolder, mlVec* outMin, mlVec* outMax, const mlVec* min, const mlVec* max, astar::aStarData_s* aStarData);
int32_t imapDataCellPassability_meDeterminePassibilitiesFromPermissableNodesBox(float* out, astar::aStarNodeList_s** nodesHolder, const mlVec* min, const mlVec* max, const imapData_s* cellData, const imapCoord_s* coords, astar::aStarInst_s* inst, const mlVec* point, uint32_t side, astar::aStarData_s* aStarData, uint32_t preserve, app::appScene_s* scene);
void imapDataCellPassabilityCalculate(const imapData_s* cellData, const imapCoord_s* coords, float* entry, float* crossing, astar::aStarInst_s* inst, app::appScene_s* scene);

// imap_influence.cpp, imap_influence/imap_influence_falloff.cpp
extern const imapInfluenceType_s kInfluenceTypes[2];
extern const imapInfluenceStorageType_s kInfluenceStorageTypes[2];
imapInfluenceCommon_s* imapInfluenceCreate(uint32_t type, imapInfluenceFalloffFunc falloffFn, imapInfluencePerceptionFunc perceptionFn, imapInfluenceEvaluateFunc evaluateFn, uint32_t candidateSourceSceneList, float falloffConstant);
int32_t imapInfluenceCommon_Serialise(serialise::serialiseStream_s* stream, imapInfluenceCommon_s* influence);
int32_t imapInfluenceF32_Serialise(serialise::serialiseStream_s* stream, imapInfluenceCommon_s* influence);
float imapInfluenceStorageF32Get(const void* storage, const imapInfluenceCommon_s* influence);
float imapInfluenceStorageU16Get(const void* storage, const imapInfluenceCommon_s* influence);
void imapInfluenceStorageF32Set(void* storage, const imapInfluenceCommon_s* influence, float value);
void imapInfluenceStorageU16Set(void* storage, const imapInfluenceCommon_s* influence, float value);
float imapInfluenceFalloffLinear(float value, float power, float range);

// imap_inst.cpp
void imapInstDestroy(imapInst_s* inst);
void imapInstUpdateMapItems(imapInst_s* inst, imapData_s* target, app::appScene_s* scene);
void imapDataUpdateTrapped(imapData_s* data);

// imap_propagate.cpp
void imapPropagateAStarFloodFillNoInhibitInit(const imapData_s* data, void** scratchPtr);
void imapPropagateAStarFloodFillNoInhibitRelease(void** scratchPtr);
int32_t imapPropagateAStarFillIsNodeIncludedCB(int32_t node, int32_t from, uint32_t depth, void* context);
int32_t imapPropagateAStarFillActionCB(int32_t node, int32_t from, uint32_t depth, void* context);
uint32_t meCalcImapFillDepth(imapData_s* data, const astar::aStarData_s* aStarData, int32_t from, const mlVec* wp);
void imapPropagateAStarFloodFillNoInhibit(imapData_s* data, void** scratchPtr, const imapCellItem_Source_s* source, const imapCoord_s* coord, float cutoff);

// imap_system.cpp
void imapClassFuncGetInstall();
imapSystem_s* imapSystemGetWorkspace();
void imapSystemInitialise();
void imapSystemRelease();
int32_t imapSystemCreateIMap(app::appScene_s* scene, const imapCellFormatParams_s* cellFormatParams, imapUpdatePolicyInst_s* policy, const mlVec* centre, uint32_t width, uint32_t depth);
void meUpdateImapItems(app::appScene_s* scene);
void imapSystemDestroyIMap(uint32_t index);
void meSwapCompletedImaps();
void meOutputImapFinishedWithAStarClone(imapThreadOutputMap_s* map);
int32_t mapRef_Serialise(serialise::serialiseStream_s* stream, imapSystemMapEntry_s* ref);

// imap_thread.cpp
imapThread_s* imapThreadGetWorkspace();
uint32_t imapThreadGetStopStatus();
void imapThreadUpdateLoop();
int32_t meUpdateOutputImaps();
void imapThreadCheckPostbox(app::appScene_s* scene);

// imap_updatepolicy.cpp, imap_updatepolicy/imap_updatepolicy_params.cpp
void imapUpdatePolicy_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* imapUpdatePolicyClassFuncGet();
void imapUpdatePolicyClassFuncInit(imapUpdatePolicyFunc_s* funcs);
void imapUpdatePolicyParamsInit(imapUpdatePolicyParams_s* params);
int32_t imapUpdatePolicy_meInstConstruct(imapUpdatePolicyInst_s* inst, const imapUpdatePolicyParams_s* params);
void imapUpdatePolicy_meInstDestruct(imapUpdatePolicyInst_s* inst);
imapUpdatePolicyInst_s* imapUpdatePolicyInstCopyConstruct(const imapUpdatePolicyInst_s* source);

// imap_updatepolicy/imap_updatepolicy_scratch.cpp
void imapUpdatePolicyScratch_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* imapUpdatePolicyScratchClassFuncGet();
int32_t imapUpdatePolicyScratch_meInstConstruct(imapUpdatePolicyScratchInst_s* inst, const imapUpdatePolicyScratchParams_s* params);
imapUpdatePolicyInst_s* imapUpdatePolicyScratch_meCopyConstruct(const imapUpdatePolicyScratchInst_s* source);
void imapUpdatePolicyScratch_meUpdateMapItems(imapUpdatePolicyScratchInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene);
void imapUpdatePolicyScratch_meUpdateMapInfluences(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data);
void imapUpdatePolicyScratch_meRemoveVisibleSourcesInCell(const imapUpdatePolicyInst_s* policy, imapData_s* data, avatar::avatarInst_s* avatar, uint32_t cellIndex);
void meGenerateSourcesFromVisibleAvatar(imapData_s* data, avatar::avatarInst_s* actor, const imapCellFormatInst_s* cellFormat, avatar::avatarInst_s* itemAvatar, uint32_t numInfluences);
void meGenerateSourceFromListItem(const imapUpdatePolicyInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, const imapCellFormatInst_s* cellFormat, avatar::avatarInst_s* itemAvatar, uint32_t influenceIndex, void* representedInstance);
void imapUpdatePolicyScratch_meRefreshVisibleRange(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject);
void meGenerateInhibitorsFromCellPassability(const imapUpdatePolicyScratchInst_s* policy, app::appScene_s* scene, imapData_s* data, const imapCoord_s* coord, astar::aStarInst_s* aStarInst);
void imapUpdatePolicyScratch_meAddCellItemsFromEntitiesWithPartitions(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, app::appScene_s* scene);

// imap_updatepolicy/imap_updatepolicy_scratchastar.cpp
void imapUpdatePolicyScratchAStar_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* imapUpdatePolicyScratchAStarClassFuncGet();
void imapUpdatePolicyScratchAStarParamsInit(imapUpdatePolicyScratchAStarParams_s* params);
int32_t imapUpdatePolicyScratchAStar_meInstConstruct(imapUpdatePolicyScratchAStarInst_s* inst, const imapUpdatePolicyScratchAStarParams_s* params);
imapUpdatePolicyInst_s* imapUpdatePolicyScratchAStar_meCopyConstruct(const imapUpdatePolicyScratchAStarInst_s* source);
void imapUpdatePolicyScratchAStar_meUpdateMapItems(imapUpdatePolicyScratchAStarInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene);
void imapUpdatePolicyScratchAStar_meUpdateMapInfluences(const imapUpdatePolicyScratchAStarInst_s* policy, imapData_s* data);
void imapUpdatePolicyScratchAStar_meRemoveVisibleSourcesInCell(const imapUpdatePolicyInst_s* policy, imapData_s* data, avatar::avatarInst_s* avatar, uint32_t cellIndex, float rangeSqr);
void meGenerateInfluenceSourcesFromVisibleAvatar(imapData_s* data, avatar::avatarInst_s* actor, const imapCellFormatInst_s* cellFormat, avatar::avatarInst_s* itemAvatar, uint32_t numInfluences, uint32_t sceneListMask, void* representedInstance);
int32_t meIsVisible(avatar::avatarInst_s* avatar, const mlVec* pos, float rangeSqr);
void imapUpdatePolicyScratchAStar_meRefreshVisibleRange(const imapUpdatePolicyScratchAStarInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject);
void imapUpdatePolicyScratchAStar_meAddCellItemsFromEntitiesWithPartitions(const imapUpdatePolicyScratchAStarInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, app::appScene_s* scene);

}  // namespace detip::native::imap
