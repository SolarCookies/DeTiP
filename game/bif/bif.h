#pragma once

// bif, native: the functions of the built in flora (the plants, their parts, heads, branches, extremities, specs and
// handlers) that have native versions, by the source file they mirror. Each is marked with its guest symbol where it
// is defined.
//
// The part classes plug into the native obj module: each ClassFuncGet fills a function table of host functions on its
// first call, and bifClassFuncGetInstall hands the nine getters to the class table (it has to run once before the
// first plant part is made, as the guest's table has its getters from the start). A slot whose guest function belongs
// to another module and has no native version (the net sync create sets) is left null; bif_support.h says which.
//
// Not native, and why:
// - The serialisers (bifAnim_Serialise, bifColourDisp_Serialise, bifFactory_Serialise, bifLifespan_Serialise,
//   bifVolume_Serialise, bifWatermeter_Serialise, bifPartInst_Serialise, bifPartGroupBranchInst_Serialise,
//   bifPartGroupBranchEmitter_Serialise, bifPartGroupBranchExtremity_Serialise, bifPartGroupBudInst_Serialise,
//   bifPartHeadInst_Serialise, bifPartProdPointInst_Serialise, bifPartVegBoostInst_Serialise,
//   bifPartVegetableInst_Serialise): they go native on the native serialise stream with the other modules' serialisers.
// - The lifespan's net sync packers (bif_lifespan/: the live, version 1 and version 2 CompressTo and CompressFrom) and
//   the watering's send and handler (bif_watermeter/bif_watermeter_netsync.cpp): they pack and unpack guest network
//   bits through the net pack tables and the live session outbox.
// - pinataavatarInstSetMature and pinataavatarInstSendPackedValue (bif_part.cpp): they pack an avatar's id and a value
//   into guest network bits for the live session.

#include <cstdint>

#include "game/bif/bif_types.h"

namespace detip::native::bif {

// What bifPartGroup_meEchoMsgToChildren passes each child through: 0 stops the walk.
using bifPartEchoCallback = int32_t (*)(bifPartInst_s* child, obj::objMsg_s* msg);

// bif_anim.cpp
void bifAnimStart(bifAnim_s* anim);
void bifAnimStop(bifAnim_s* anim);
void bifAnimUnPause(bifAnim_s* anim);
void bifAnimSetAnimSpeed(bifAnim_s* anim, float speed);
void bifAnimSetAnimAid(bifAnim_s* anim, const uint8_t* aid, const uint8_t* eventAid);
uint32_t bifAnimIsStarted(const bifAnim_s* anim);
uint32_t bifAnimIsPaused(const bifAnim_s* anim);
uint32_t bifAnimIsComplete(const bifAnim_s* anim);
const char* bifAnimGetVariantPartOfAid(const uint8_t* aid, const char* stem, const char* prefix);
float bifAnimGetNormalisedProgress(const bifAnim_s* anim);
void bifAnim_meInitStreamParamsHardCoded(anim::animMixerStreamParams_s* params, const bifAnim_s* anim);
float& bifAnimStreamWeight();

// bif_anim/bif_anim_state.cpp
void bifAnimStateDump(bifAnim_s* anim, bifAnimState_s* state, uint32_t force);
void bifAnimStateRestore(bifAnim_s* anim, const bifAnimState_s* state, avatar::avatarInst_s* owner, uint32_t keepRunning, uint32_t setAids);

// bif_colourdisp.cpp
bifColourDisp_s* bifColourDispCreate(avatar::avatarInst_s* owner, const bifColourDispSpec_s* spec, uint32_t origin, uint32_t target);
void bifColourDispInit(bifColourDisp_s* disp, avatar::avatarInst_s* owner, const bifColourDispSpec_s* spec);
// The same from a stats record's colour displacement (game/stats/stats_types.h), which the part copies as its spec.
bifColourDispSpec_s bifColourDispSpecOf(const stats::bifColourDispStats_s& stats);
bifColourDisp_s* bifColourDispCreate(avatar::avatarInst_s* owner, const stats::bifColourDispStats_s& stats, uint32_t origin, uint32_t target);
void bifColourDispInit(bifColourDisp_s* disp, avatar::avatarInst_s* owner, const stats::bifColourDispStats_s& stats);
void bifColourDispTick(bifColourDisp_s* disp);
void bifColourDispTickBasedOnWatermeter(bifColourDisp_s* disp, const bifWatermeter_s* watermeter, int32_t mode);
void meTickBasedOnWatermeter(bifColourDisp_s* disp, const bifWatermeter_s* watermeter, float* blend);

// bif_factory.cpp
bifPartInst_s* bifFactoryCreatePart(bifFactory_s* factory, bifPartParams_s* params);
void bifFactoryDestroyPart(bifFactory_s* factory, bifPartInst_s* part);

// bif_lifespan.cpp
void bifLifespanTick(bifLifespan_s* lifespan);
void bifLifespanSetMode(bifLifespan_s* lifespan, int32_t mode);

// bif_spec.cpp
void bifSpecInstReset(bifSpecInst_s* spec);
bifPartInst_s* bifSpecInstCreateBifCollaboration(bifSpecInst_s* spec, const dbBifSpecItem_s* items, avatar::avatarInst_s* owner, bifFactory_s* factory, bifSpecAnimCounter_s* counter, const char* animAidStem, bifSpecInstCollaborationEntry_s* out, int32_t count);
int32_t bifSpecGetPartCatalystGrowthStage(bifSpecInst_s* spec, const dbBifSpecItem_s* items, uint32_t catalyst);
int32_t bifSpecCatalystBranch(bifSpecInst_s* spec, const dbBifSpecItem_s* item, int32_t* stage, const uint32_t* catalyst, uint32_t* count);
int32_t bifSpecCatalystBud(bifSpecInst_s* spec, const dbBifSpecItem_s* item, int32_t* stage, const uint32_t* catalyst, uint32_t* count);
int32_t bifSpecCatalystVegBoost(bifSpecInst_s* spec, const dbBifSpecItem_s* item, int32_t* stage, const uint32_t* catalyst, uint32_t* count);

// bif_spec/bif_spec_handler.cpp
void meHandleItemChildSectionBegin(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemChildSectionEnd(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemBranchTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemBudTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemFruitPointTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemHeadTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemPerchPath(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemVegBoostTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemVegetableTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemVegetable(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meMakeBifAnimParams(bifSpecInst_s* spec, bifAnimParams_s* out, const uint8_t* aid, const uint8_t* eventAid, float speed, const ml::mlVec2* variation, uint32_t onDemand);
bifPartInst_s* meCreateAndConnectPart(bifSpecInst_s* spec, bifPartParams_s* params);
void meHandleItemBud(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemVegBoost(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemHead(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemBranch(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);
void meHandleItemFruitPoint(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);

// bif_watermeter.cpp
void Game_Free(void* p);
void bifWatermeterCreate(bifWatermeter_s* watermeter, const bifWatermeterSpec_s* spec, avatar::avatarInst_s* owner);
// The same from a stats record's water meter (game/stats/stats_types.h), which the watermeter copies as its spec.
bifWatermeterSpec_s bifWatermeterSpecOf(const stats::bifWatermeterStats_s& stats);
void bifWatermeterCreate(bifWatermeter_s* watermeter, const stats::bifWatermeterStats_s& stats, avatar::avatarInst_s* owner);
void bifWatermeterTick(bifWatermeter_s* watermeter);
void bifWatermeterAddWater(bifWatermeter_s* watermeter);

// bif_part.cpp
void bifPart_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartClassFuncGet();
void bifPartClassFuncInit(bifPartFunc_s* funcs);
void bifPartParamsInit(bifPartParams_s* params);
int32_t bifPart_meInstConstruct(bifPartInst_s* part, const bifPartParams_s* params, int32_t fromStream);
void bifPartInstMessage(bifPartInst_s* part, obj::objMsg_s* msg);
void _bifPartInstNotifyOwnerIsFullyGrown(bifPartInst_s* part);
void _bifPartInstNotifyOwnerIsStunted(bifPartInst_s* part);
void bifClassFuncGetInstall();

// The empty slots of the part's table (shared functions of other modules on the guest; unmarked here).
void bifPartNullTick(bifPartInst_s* part);
bifPartInst_s* bifPartNullGetFirstChild(bifPartInst_s* group, uint32_t list);
bifPartInst_s* bifPartNullGetNextChild(bifPartInst_s* group, bifPartInst_s* child);
void bifPartNullAddChild(bifPartInst_s* group, bifPartInst_s* child, uint32_t list);
void bifPartNullRemoveChild(bifPartInst_s* child);
float bifPartNullCalculateProgress(bifPartInst_s* part);

// bif_part/bif_part_state.cpp
void _bifPartInstStateRestore(bifPartInst_s* part, const bifPartState_s* state);
bifPartState_s* _bifPartInstStateDump(bifPartInst_s* part);

// bif_part/bif_part_group.cpp
void bifPartGroup_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartGroupClassFuncGet();
void bifPartGroupClassFuncInit(bifPartGroupFunc_s* funcs);
int32_t bifPartGroup_meInstConstruct(bifPartGroupInst_s* group, const bifPartParams_s* params, int32_t fromStream);
void bifPartGroup_meInstDestruct(bifPartGroupInst_s* group);
void bifPartGroupInstTick(bifPartInst_s* group);
void bifPartGroupInstMessage(bifPartInst_s* group, obj::objMsg_s* msg);
void bifPartGroupSendStuntedMsg(bifPartInst_s* group);
bifPartInst_s* bifPartGroup_meGetFirstChild(bifPartInst_s* group, uint32_t list);
bifPartInst_s* bifPartGroup_meGetNextChild(bifPartInst_s* group, bifPartInst_s* child);
void bifPartGroup_meAddChild(bifPartInst_s* group, bifPartInst_s* child, uint32_t list);
void bifPartGroup_meRemoveChild(bifPartInst_s* child);
void bifPartGroup_meTickChildren(bifPartInst_s* group);
void bifPartGroup_meEchoBifMsgToChildren(bifPartInst_s* group, uint32_t unused, obj::objMsg_s* msg);
void bifPartGroup_meEchoMsgToChildren(bifPartInst_s* group, bifPartEchoCallback callback, obj::objMsg_s* msg);
int32_t bifPartGroup_meImpactCallback(bifPartInst_s* child, obj::objMsg_s* msg);
int32_t bifPartGroup_meProjectileCallback(bifPartInst_s* child, obj::objMsg_s* msg);

// bif_part/bif_part_group/bif_part_group_params.cpp
void bifPartGroupParamsInit(bifPartParams_s* params);

// bif_part/bif_part_group/bif_part_group_state.cpp
bifPartState_s* _bifPartGroupInstStateDump(bifPartInst_s* group);

// bif_part/bif_part_group/bif_part_group_branch.cpp
void _bifPartGroupBranchInstDestruct(bifPartGroupBranchInst_s* branch);
float _bifPartGroupBranchInstCalculateProgress(bifPartInst_s* part);
void _bifPartGroupBranchInstTickExtremitiesByInterval(bifPartGroupBranchInst_s* branch);
void _bifPartGroupBranchInstSetMode(bifPartGroupBranchInst_s* branch, int32_t mode);
int32_t _bifPartGroupBranchInstConstruct(bifPartGroupBranchInst_s* branch, const bifPartGroupBranchParams_s* params, int32_t fromStream);

// bif_part/bif_part_group/bif_part_group_branch/bif_part_group_branch_class.cpp
void bifPartGroupBranch_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartGroupBranchClassFuncGet();
void bifPartGroupBranchClassFuncInit();

// bif_part/bif_part_group/bif_part_group_branch/bif_part_group_branch_emitter.cpp
void bifPartGroupBranchEmitterRelease(bifPartGroupBranchEmitter_s* emitter);
void meSetFxEmitterReleaseRate(bifPartGroupBranchEmitter_s* emitter, float rate);

// bif_part/bif_part_group/bif_part_group_branch/bif_part_group_branch_extremity.cpp
void bifPartGroupBranchExtremityTick(bifPartGroupBranchExtremity_s* extremity, avatar::avatarInst_s* avatar);

// bif_part/bif_part_group/bif_part_group_branch/bif_part_group_branch_message.cpp
void _bifPartGroupBranchMessageHandler(bifPartInst_s* part, obj::objMsg_s* msg);

// bif_part/bif_part_group/bif_part_group_branch/bif_part_group_branch_state.cpp
void _bifPartGroupBranchInstStateRestore(bifPartInst_s* part, const bifPartState_s* state);
bifPartState_s* _bifPartGroupBranchInstStateDump(bifPartInst_s* part);

// bif_part/bif_part_group/bif_part_group_branch/bif_part_group_branch_tick.cpp
void _bifPartGroupBranchInstTickChildren(bifPartInst_s* part);
int32_t bifPartGroupBranchInstTickCalculateProgressStage(bifPartGroupBranchInst_s* branch);
uint32_t bifPartGroupBranch_meCheckIfOtherBranchesAreCatchingUp(bifPartGroupBranchInst_s* branch);
void bifPartGroupBranch_meTickUpdateBranchProgressStage(bifPartGroupBranchInst_s* branch);
void bifPartGroupBranch_meTickWaterFX(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner);
void _bifPartGroupBranchInstTick(bifPartInst_s* part);

// bif_part/bif_part_group/bif_part_group_bud.cpp
void bifPartGroupBud_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartGroupBudClassFuncGet();
void bifPartGroupBudClassFuncInit();
int32_t bifPartGroupBud_meInstConstruct(bifPartGroupBudInst_s* bud, const bifPartGroupBudParams_s* params, int32_t fromStream);
void bifPartGroupBud_meInstDestruct(bifPartGroupBudInst_s* bud);
void bifPartGroupBud_meInstTick(bifPartInst_s* part);
void _bifPartGroupBudInstCreateBudAvatar(bifPartGroupBudInst_s* bud, app::appScene_s* scene, uint32_t setMode);
void bifPartGroupBud_meDestroyBudAvatar(bifPartGroupBudInst_s* bud);
void bifPartGroupBud_meTickChildren(bifPartInst_s* part);
void bifPartGroupBudInstSetMode(bifPartGroupBudInst_s* bud, int32_t mode);
void bifPartGroupBud_meInstMessage(bifPartInst_s* part, obj::objMsg_s* msg);

// bif_part/bif_part_group/bif_part_group_bud/bif_part_group_bud_state.cpp
void _bifPartGroupBudInstStateRestore(bifPartInst_s* part, const bifPartState_s* state);
bifPartState_s* _bifPartGroupBudInstStateDump(bifPartInst_s* part);
void bifPartGroupBudInstPatchUpBudAvatarCallback(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* bud);

// bif_part/bif_part_head.cpp
void bifPartHead_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartHeadClassFuncGet();
void bifPartHeadClassFuncInit();
int32_t bifPartHead_meInstConstruct(bifPartHeadInst_s* head, const bifPartHeadParams_s* params, int32_t fromStream);
void bifPartHead_meInstDestruct(bifPartHeadInst_s* head);
void bifPartHeadToggleModelSwitches(avatar::avatarInst_s* avatar, int32_t modelSwitch);
uint32_t bifPartHead_meIsTimePeriodWhenFlowerClosed(const bifPartHeadInst_s* head);
void bifPartHead_meUpdateFoodSourcePosition(bifPartHeadInst_s* head);
void bifPartHead_meLoadAttractBundles(const bifPartHeadInst_s* head, avatar::avatarInst_s* owner);
void bifPartHeadInstSetMode(bifPartHeadInst_s* head, int32_t mode);
void bifPartHead_meInstTick(bifPartInst_s* part);
void bifPartHead_meInstMessage(bifPartInst_s* part, obj::objMsg_s* msg);
uint32_t bifPartHead_meGenerateFlowerHead(bifPartHeadInst_s* head, uint32_t setFadeTimer, uint32_t generateSeed, int32_t numSeeds, int32_t numFlowerHeads, uint32_t byLocalPlayer);

// bif_part/bif_part_head/bif_part_head_state.cpp
void _bifPartHeadInstStateRestore(bifPartInst_s* part, const bifPartState_s* state);
bifPartState_s* _bifPartHeadInstStateDump(bifPartInst_s* part);

// bif_part/bif_part_perchpath.cpp
void bifPartPerchPath_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartPerchPathClassFuncGet();
int32_t bifPartPerchPath_meInstConstruct(bifPartPerchPathInst_s* part, const bifPartPerchPathParams_s* params, int32_t fromStream);

// bif_part/bif_part_prodpoint.cpp
void bifPartProdPoint_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartProdPointClassFuncGet();
void bifPartProdPointClassFuncInit();
int32_t bifPartProdPoint_meInstConstruct(bifPartProdPointInst_s* part, const bifPartProdPointParams_s* params, int32_t fromStream);
void bifPartProdPoint_meInstDestruct(bifPartProdPointInst_s* part);
void bifPartProdPoint_meInstTick(bifPartInst_s* part);
void bifPartProdPoint_meInstMessage(bifPartInst_s* part, obj::objMsg_s* msg);
void bifPartProdPointSetMode(bifPartProdPointInst_s* part, int32_t mode);

// bif_part/bif_part_prodpoint/bif_part_prodpoint_state.cpp
void _bifPartProdPointInstStateRestore(bifPartInst_s* part, const bifPartState_s* state);
bifPartState_s* _bifPartProdPointInstStateDump(bifPartInst_s* part);

// bif_part/bif_part_vegboost.cpp
void bifPartVegBoost_meGetSize(obj::objSizeInfo_s* size);
obj::objFunc_s* bifPartVegBoostClassFuncGet();
void bifPartVegBoostClassFuncInit();
int32_t bifPartVegBoost_meInstConstruct(bifPartVegBoostInst_s* part, const bifPartVegBoostParams_s* params, int32_t fromStream);
void bifPartVegBoost_meInstDestruct(bifPartVegBoostInst_s* part);
void bifPartVegBoost_meInstMessage(bifPartInst_s* part, obj::objMsg_s* msg);

// bif_part/bif_part_vegetable.cpp
obj::objFunc_s* bifPartVegetableClassFuncGet();
void bifPartVegetableClassFuncInit();
int32_t bifPartVegetable_meInstConstruct(bifPartVegetableInst_s* part, const bifPartVegetableParams_s* params, int32_t fromStream);
void bifPartVegetable_meInstMessage(bifPartInst_s* part, obj::objMsg_s* msg);
void bifPartVegetable_meGrowVegetable(bifPartVegetableInst_s* part);

}  // namespace detip::native::bif
