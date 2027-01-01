#pragma once

// pinatascript_callback, native: the commands a pinata script runs, one handler per command (stage 1
// game/pinatascript/pinatascript_callback.cpp). Each takes its command and the script and returns its status
// (kOpResult*: done, or true for a check; not yet, or false; wait to run again), and the search filters some commands
// hand to the scene's searches. The commands' records are in pinatascript_callback_types.h.

#include <cstdint>

#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::pinatascript {

uint32_t pinatascriptCallback_Garden_AddMarkerList(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Garden_AddBackgroundProps(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Garden_SetWidth(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Scene_CheckCondition(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Avatar_CheckExists(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Avatar_Place(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Avatar_SetSaveRef(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Avatar_SetPosition(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_SetClearBodyFlag(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_ModifyAbility(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_ResetSpeechEvents(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_ClearSpeechbank(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_EnableRandomGossip(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_SetStrategy(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_SetNextStrategy(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_SetHelperGivePropStrategyProp(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_CheckBodyFlag(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_TalkToPlayer(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Bundles_ReleaseLoadUnit(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Builder_CheckOnCall(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Builder_NotifyHouseBlock(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_SetGuideText(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_ClearAllButtonFlashes(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_CheckVideoFinished(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_PlayVideo(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_PlayLocVideo(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_MakeButtonFlash(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_StopButtonFlash(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_EnableStarMenuItemCloud(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_SetStarMenuCloudsEnabled(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_SetInterface(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_ShowPip(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_ShowClosestPinataInfo(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_CloseScene(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_UI_ShowCutsceneRemoteCamera(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_SetClearLocks(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_SetCameraParams(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_PushLocks(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_PopLocks(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_ResetSimpleCamera(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_SetPosition(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_OpenTool(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckTool(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckToolVariant(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_HotSwapTool(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cutscene_Play(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cutscene_CheckIsComplete(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckCursorInGarden(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_AddPhrase(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_AddLabelForDedos(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Actor_ActivateSeedos(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Alert_TriggerCharacter(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Alert_CheckOpened(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Alert_CheckViewed(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Alert_CheckClosed(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Alert_CheckGuideDone(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Alert_ShowGuide(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_CheckStatValue(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_CopyStatValue(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_GenerateRandomStatValue(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_ModifyStatValue(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_MaskStatValue(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_CheckStatMask(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_ModifyExperiencePoints(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_WipeProfile(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Flagging_SetAvatarFlagged(pinatascriptOp_s* op, pinatascriptInst_s* inst);
int32_t pinatascriptSearchFilter(void* filter, avatar::avatarInst_s* avatar);
int32_t meSearchFilterTargetInGroup1083(void* filter, avatar::avatarInst_s* avatar);
int32_t meSearchFilterTargetInGroup1105(void* filter, avatar::avatarInst_s* avatar);
uint32_t pinatascriptCallback_Flagging_ClearAllFlags(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_Goto(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_WaitStart(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_Sleep(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_IfStart(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_IfEnd(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_CheckActivity(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_CheckJustForFun(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_GiveCredits(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Player_SetPointsValid(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_WaitOneTick(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_NestScript(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_FlowControl_CallSubroutine(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckCameraBlending(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_PickupAvatar(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_ClearAllLocks(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_SendCrate(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckBusy(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Time_EnableRealTime(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Time_CheckTime(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Time_CheckDaysPassed(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Time_ForceTime(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Time_SetScale(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Timer_Set(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Timer_CheckExpired(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Tinker_MarkForTinkering(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Tag_CheckTag73Unusable(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Audio_PlayOneShot(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Audio_SetAmbient(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cutscene_AddAnimals(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cutscene_RemoveAnimals(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Save_Autosave(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Save_Checkpoint(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Search_CheckTargetInGroup1083(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Search_CheckTargetInGroup1105(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Scene_CheckActiveSceneId(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Scene_GoToFrontend(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckCarrying(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckPickedUp(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckHeld(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Cursor_CheckTarget(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Garden_CheckTagClassCount(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Garden_CheckTagCount(pinatascriptOp_s* op, pinatascriptInst_s* inst);
uint32_t pinatascriptCallback_Garden_CheckTagGroupCount(pinatascriptOp_s* op, pinatascriptInst_s* inst);
}  // namespace detip::native::pinatascript
