#pragma once

// pinatascript_opcode_names, native: the pinata script commands' names by opcode, as the installed scripts give them
// (content/scriptpinata/<name>.json, docs/native_install.md 10.4, Scriptpinata): each its handler's name
// (pinatascript_opcodes.cpp), "End" for opcode 0, the conditions' combiners as Condition_Or, _And and _Not, and Op_<n>
// for the three opcodes without a handler of their own. The installer's pinata script converter and the game's loader share them.

#include <cstdint>
#include <string_view>

namespace detip::native::pinatascript {

inline constexpr std::string_view kPinataScriptOpcodeNames[] = {
    "End",  // 0
    "Alert_CheckGuideDone",  // 1
    "Alert_CheckOpened",  // 2
    "Alert_CheckClosed",  // 3
    "Alert_CheckViewed",  // 4
    "Alert_ShowGuide",  // 5
    "Alert_TriggerCharacter",  // 6
    "Actor_ActivateSeedos",  // 7
    "Actor_AddLabelForDedos",  // 8
    "Actor_AddPhrase",  // 9
    "Actor_CheckBodyFlag",  // 10
    "Actor_ClearSpeechbank",  // 11
    "Actor_EnableRandomGossip",  // 12
    "Actor_ModifyAbility",  // 13
    "Actor_ResetSpeechEvents",  // 14
    "Actor_SetStrategy",  // 15
    "Actor_SetClearBodyFlag",  // 16
    "Actor_SetNextStrategy",  // 17
    "Actor_SetHelperGivePropStrategyProp",  // 18
    "Actor_TalkToPlayer",  // 19
    "Search_CheckTargetInGroup1083",  // 20
    "Search_CheckTargetInGroup1105",  // 21
    "Tag_CheckTag73Unusable",  // 22
    "Audio_PlayOneShot",  // 23
    "Audio_SetAmbient",  // 24
    "Avatar_CheckExists",  // 25
    "Avatar_Place",  // 26
    "Avatar_SetPosition",  // 27
    "Avatar_SetSaveRef",  // 28
    "Builder_CheckOnCall",  // 29
    "Builder_NotifyHouseBlock",  // 30
    "Bundles_ReleaseLoadUnit",  // 31
    "Cursor_SendCrate",  // 32
    "Cursor_CheckCarrying",  // 33
    "Cursor_CheckBusy",  // 34
    "Cursor_CheckCameraBlending",  // 35
    "Cursor_CheckHeld",  // 36
    "Cursor_CheckTarget",  // 37
    "Cursor_CheckTool",  // 38
    "Cursor_CheckToolVariant",  // 39
    "Cursor_CheckPickedUp",  // 40
    "Cursor_ClearAllLocks",  // 41
    "Cursor_HotSwapTool",  // 42
    "Cursor_OpenTool",  // 43
    "Cursor_PickupAvatar",  // 44
    "Cursor_PopLocks",  // 45
    "Cursor_PushLocks",  // 46
    "Cursor_ResetSimpleCamera",  // 47
    "Cursor_SetCameraParams",  // 48
    "Cursor_SetClearLocks",  // 49
    "Cursor_SetPosition",  // 50
    "Cursor_CheckCursorInGarden",  // 51
    "Cutscene_AddAnimals",  // 52
    "Cutscene_CheckIsComplete",  // 53
    "Cutscene_Play",  // 54
    "Cutscene_RemoveAnimals",  // 55
    "Op_56",  // 56
    "Op_57",  // 57
    "Flagging_SetAvatarFlagged",  // 58
    "Flagging_ClearAllFlags",  // 59
    "FlowControl_CallSubroutine",  // 60
    "FlowControl_IfEnd",  // 61
    "FlowControl_IfStart",  // 62
    "FlowControl_Goto",  // 63
    "FlowControl_Label",  // 64
    "FlowControl_NestScript",  // 65
    "FlowControl_Sleep",  // 66
    "FlowControl_WaitEnd",  // 67
    "FlowControl_WaitOneTick",  // 68
    "FlowControl_WaitStart",  // 69
    "Garden_AddBackgroundProps",  // 70
    "Garden_AddMarkerList",  // 71
    "Op_72",  // 72
    "Garden_CheckTagClassCount",  // 73
    "Garden_CheckTagCount",  // 74
    "Garden_CheckTagGroupCount",  // 75
    "Scene_CheckCondition",  // 76
    "Garden_SetWidth",  // 77
    "Condition_Or",  // 78
    "Condition_And",  // 79
    "Condition_Not",  // 80
    "Player_CheckActivity",  // 81
    "Player_CheckJustForFun",  // 82
    "Player_CheckStatMask",  // 83
    "Player_CheckStatValue",  // 84
    "Player_CopyStatValue",  // 85
    "Player_GiveCredits",  // 86
    "Player_GenerateRandomStatValue",  // 87
    "Player_MaskStatValue",  // 88
    "Player_ModifyExperiencePoints",  // 89
    "Player_ModifyStatValue",  // 90
    "Player_SetPointsValid",  // 91
    "Player_WipeProfile",  // 92
    "Save_Autosave",  // 93
    "Save_Checkpoint",  // 94
    "Scene_CheckActiveSceneId",  // 95
    "Scene_GoToFrontend",  // 96
    "Time_CheckDaysPassed",  // 97
    "Time_CheckTime",  // 98
    "Time_EnableRealTime",  // 99
    "Time_ForceTime",  // 100
    "Time_SetScale",  // 101
    "Timer_Set",  // 102
    "Timer_CheckExpired",  // 103
    "Tinker_MarkForTinkering",  // 104
    "UI_CheckVideoFinished",  // 105
    "UI_ClearAllButtonFlashes",  // 106
    "UI_CloseScene",  // 107
    "UI_MakeButtonFlash",  // 108
    "UI_EnableStarMenuItemCloud",  // 109
    "UI_PlayLocVideo",  // 110
    "UI_PlayVideo",  // 111
    "UI_SetGuideText",  // 112
    "UI_SetInterface",  // 113
    "UI_SetStarMenuCloudsEnabled",  // 114
    "UI_ShowClosestPinataInfo",  // 115
    "UI_ShowCutsceneRemoteCamera",  // 116
    "UI_ShowPip",  // 117
    "UI_StopButtonFlash",  // 118
};

}  // namespace detip::native::pinatascript
