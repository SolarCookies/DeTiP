// pinatascript_opcodes, native: the script commands' sizes and handlers by opcode (0x82BBBA08 and 0x82BBBC18).

#include "game/pinatascript/pinatascript_opcodes.h"

#include "game/pinatascript/pinatascript_callback.h"
#include "game/pinatascript/pinatascript_inst.h"

namespace detip::native::pinatascript {

namespace {

// Opcode 0 ends a script and opcode 72 is a condition that never holds: the original points them at two shared return
// a constant functions (0x82523D10 answers 5, 0x82523D18 answers 4, both also AwardListPlant's row and column counts).
uint32_t OpcodeEnd(pinatascriptOp_s*, pinatascriptInst_s*) {
  return kOpResultEnd;
}

uint32_t OpcodeFalse(pinatascriptOp_s*, pinatascriptInst_s*) {
  return kOpResultNotYet;
}

struct Opcode {
  uint32_t size;
  pinatascriptOpFunc handler;
};

constexpr Opcode kOpcodes[kPinataScriptOpcodes] = {
    {8, OpcodeEnd},                                                            // 0 the end
    {40, pinatascriptCallback_Alert_CheckGuideDone},                           // 1
    {40, pinatascriptCallback_Alert_CheckOpened},                              // 2
    {40, pinatascriptCallback_Alert_CheckClosed},                              // 3
    {40, pinatascriptCallback_Alert_CheckViewed},                              // 4
    {48, pinatascriptCallback_Alert_ShowGuide},                                // 5
    {152, pinatascriptCallback_Alert_TriggerCharacter},                        // 6
    {8, pinatascriptCallback_Actor_ActivateSeedos},                            // 7
    {48, pinatascriptCallback_Actor_AddLabelForDedos},                         // 8
    {248, pinatascriptCallback_Actor_AddPhrase},                               // 9
    {48, pinatascriptCallback_Actor_CheckBodyFlag},                            // 10
    {48, pinatascriptCallback_Actor_ClearSpeechbank},                          // 11
    {48, pinatascriptCallback_Actor_EnableRandomGossip},                       // 12
    {48, pinatascriptCallback_Actor_ModifyAbility},                            // 13
    {40, pinatascriptCallback_Actor_ResetSpeechEvents},                        // 14
    {104, pinatascriptCallback_Actor_SetStrategy},                             // 15
    {48, pinatascriptCallback_Actor_SetClearBodyFlag},                         // 16
    {104, pinatascriptCallback_Actor_SetNextStrategy},                         // 17
    {16, pinatascriptCallback_Actor_SetHelperGivePropStrategyProp},            // 18
    {248, pinatascriptCallback_Actor_TalkToPlayer},                            // 19
    {24, pinatascriptCallback_Search_CheckTargetInGroup1083},                  // 20
    {32, pinatascriptCallback_Search_CheckTargetInGroup1105},                  // 21
    {8, pinatascriptCallback_Tag_CheckTag73Unusable},                          // 22
    {144, pinatascriptCallback_Audio_PlayOneShot},                             // 23
    {16, pinatascriptCallback_Audio_SetAmbient},                               // 24
    {40, pinatascriptCallback_Avatar_CheckExists},                             // 25
    {80, pinatascriptCallback_Avatar_Place},                                   // 26
    {56, pinatascriptCallback_Avatar_SetPosition},                             // 27
    {48, pinatascriptCallback_Avatar_SetSaveRef},                              // 28
    {8, pinatascriptCallback_Builder_CheckOnCall},                             // 29
    {40, pinatascriptCallback_Builder_NotifyHouseBlock},                       // 30
    {8, pinatascriptCallback_Bundles_ReleaseLoadUnit},                         // 31
    {16, pinatascriptCallback_Cursor_SendCrate},                               // 32
    {24, pinatascriptCallback_Cursor_CheckCarrying},                           // 33
    {8, pinatascriptCallback_Cursor_CheckBusy},                                // 34
    {8, pinatascriptCallback_Cursor_CheckCameraBlending},                      // 35
    {40, pinatascriptCallback_Cursor_CheckHeld},                               // 36
    {48, pinatascriptCallback_Cursor_CheckTarget},                             // 37
    {16, pinatascriptCallback_Cursor_CheckTool},                               // 38
    {16, pinatascriptCallback_Cursor_CheckToolVariant},                        // 39
    {40, pinatascriptCallback_Cursor_CheckPickedUp},                           // 40
    {8, pinatascriptCallback_Cursor_ClearAllLocks},                            // 41
    {16, pinatascriptCallback_Cursor_HotSwapTool},                             // 42
    {16, pinatascriptCallback_Cursor_OpenTool},                                // 43
    {48, pinatascriptCallback_Cursor_PickupAvatar},                            // 44
    {8, pinatascriptCallback_Cursor_PopLocks},                                 // 45
    {8, pinatascriptCallback_Cursor_PushLocks},                                // 46
    {8, pinatascriptCallback_Cursor_ResetSimpleCamera},                        // 47
    {40, pinatascriptCallback_Cursor_SetCameraParams},                         // 48
    {16, pinatascriptCallback_Cursor_SetClearLocks},                           // 49
    {24, pinatascriptCallback_Cursor_SetPosition},                             // 50
    {8, pinatascriptCallback_Cursor_CheckCursorInGarden},                      // 51
    {16, pinatascriptCallback_Cutscene_AddAnimals},                            // 52
    {8, pinatascriptCallback_Cutscene_CheckIsComplete},                        // 53
    {152, pinatascriptCallback_Cutscene_Play},                                 // 54
    {16, pinatascriptCallback_Cutscene_RemoveAnimals},                         // 55
    {272, pinatascriptInstOpcodeNone},                                         // 56
    {16, pinatascriptInstOpcodeNone},                                          // 57
    {48, pinatascriptCallback_Flagging_SetAvatarFlagged},                      // 58
    {8, pinatascriptCallback_Flagging_ClearAllFlags},                          // 59
    {16, pinatascriptCallback_FlowControl_CallSubroutine},                     // 60
    {56, pinatascriptCallback_FlowControl_IfEnd},                              // 61
    {8, pinatascriptCallback_FlowControl_IfStart},                             // 62
    {40, pinatascriptCallback_FlowControl_Goto},                               // 63
    {40, pinatascriptInstOpcodeNone},                                          // 64 a label
    {16, pinatascriptCallback_FlowControl_NestScript},                         // 65
    {16, pinatascriptCallback_FlowControl_Sleep},                              // 66
    {8, pinatascriptInstOpcodeNone},                                           // 67 the end of a wait
    {8, pinatascriptCallback_FlowControl_WaitOneTick},                         // 68
    {16, pinatascriptCallback_FlowControl_WaitStart},                          // 69
    {16, pinatascriptCallback_Garden_AddBackgroundProps},                      // 70
    {8, pinatascriptCallback_Garden_AddMarkerList},                            // 71
    {32, OpcodeFalse},                                                         // 72
    {48, pinatascriptCallback_Garden_CheckTagClassCount},                      // 73
    {56, pinatascriptCallback_Garden_CheckTagCount},                           // 74
    {56, pinatascriptCallback_Garden_CheckTagGroupCount},                      // 75
    {16, pinatascriptCallback_Scene_CheckCondition},                           // 76
    {16, pinatascriptCallback_Garden_SetWidth},                                // 77
    {8, pinatascriptInstOpcodeNone},                                           // 78 or
    {8, pinatascriptInstOpcodeNone},                                           // 79 and
    {8, pinatascriptInstOpcodeNone},                                           // 80 not
    {16, pinatascriptCallback_Player_CheckActivity},                           // 81
    {8, pinatascriptCallback_Player_CheckJustForFun},                          // 82
    {16, pinatascriptCallback_Player_CheckStatMask},                           // 83
    {24, pinatascriptCallback_Player_CheckStatValue},                          // 84
    {16, pinatascriptCallback_Player_CopyStatValue},                           // 85
    {16, pinatascriptCallback_Player_GiveCredits},                             // 86
    {24, pinatascriptCallback_Player_GenerateRandomStatValue},                 // 87
    {24, pinatascriptCallback_Player_MaskStatValue},                           // 88
    {16, pinatascriptCallback_Player_ModifyExperiencePoints},                  // 89
    {24, pinatascriptCallback_Player_ModifyStatValue},                         // 90
    {16, pinatascriptCallback_Player_SetPointsValid},                          // 91
    {8, pinatascriptCallback_Player_WipeProfile},                              // 92
    {8, pinatascriptCallback_Save_Autosave},                                   // 93
    {40, pinatascriptCallback_Save_Checkpoint},                                // 94 a checkpoint
    {16, pinatascriptCallback_Scene_CheckActiveSceneId},                       // 95
    {8, pinatascriptCallback_Scene_GoToFrontend},                              // 96
    {16, pinatascriptCallback_Time_CheckDaysPassed},                           // 97
    {32, pinatascriptCallback_Time_CheckTime},                                 // 98
    {16, pinatascriptCallback_Time_EnableRealTime},                            // 99
    {24, pinatascriptCallback_Time_ForceTime},                                 // 100
    {16, pinatascriptCallback_Time_SetScale},                                  // 101
    {16, pinatascriptCallback_Timer_Set},                                      // 102
    {8, pinatascriptCallback_Timer_CheckExpired},                              // 103
    {40, pinatascriptCallback_Tinker_MarkForTinkering},                        // 104
    {8, pinatascriptCallback_UI_CheckVideoFinished},                           // 105
    {8, pinatascriptCallback_UI_ClearAllButtonFlashes},                        // 106
    {8, pinatascriptCallback_UI_CloseScene},                                   // 107
    {16, pinatascriptCallback_UI_MakeButtonFlash},                             // 108
    {16, pinatascriptCallback_UI_EnableStarMenuItemCloud},                     // 109
    {144, pinatascriptCallback_UI_PlayLocVideo},                               // 110
    {136, pinatascriptCallback_UI_PlayVideo},                                  // 111
    {40, pinatascriptCallback_UI_SetGuideText},                                // 112
    {24, pinatascriptCallback_UI_SetInterface},                                // 113
    {16, pinatascriptCallback_UI_SetStarMenuCloudsEnabled},                    // 114
    {40, pinatascriptCallback_UI_ShowClosestPinataInfo},                       // 115
    {280, pinatascriptCallback_UI_ShowCutsceneRemoteCamera},                   // 116
    {32, pinatascriptCallback_UI_ShowPip},                                     // 117
    {16, pinatascriptCallback_UI_StopButtonFlash},                             // 118
};

}  // namespace

uint32_t pinatascriptOpcodeGetSize(uint32_t code) {
  return kOpcodes[code].size;
}

pinatascriptOpFunc pinatascriptOpcodeGetHandler(uint32_t code) {
  return kOpcodes[code].handler;
}

}  // namespace detip::native::pinatascript
