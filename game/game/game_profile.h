#pragma once

// game_profile, native: the player's game profile on a storage device (stage 1 game/game_profile.cpp): the list of
// the device's saves that belong to the player, the profile's dialogs, and the online stats handles the profile keeps.
// meGameProfileSetMode (sub_824DA050), which enters each mode, is native in game/ui/ui_game.cpp.

#include <cstdint>

namespace detip::native::game {

// The workspace (gameProfileWorkspace_s) and the online stats (gameProfileOnlineStats_s) are laid out in
// game_profile_types.h, which this module and meGameProfileSetMode (game/ui/ui_game.cpp) include. app_scene_pending.h
// still carries a copy of the online stats, so a file can not see both. (The ui's copy of the workspace, which laid the
// save list out in words and so only held in 32 bit pointer mode, is gone: in 64 bit mode it put the profile's popup
// handles on other words, and the popups opened without their button menu.)
struct gameProfileWorkspace_s;
struct gameProfileOnlineStats_s;

// The workspace and the online stats, made cleared on first use (native only).
gameProfileWorkspace_s* gameProfileGetWorkspace();
gameProfileOnlineStats_s* gameProfileGetOnlineStats();

// The workspace's mode as other modules read it inline (native only, unmarked; the names are their callers').
int32_t gameProfileGetMode();
int32_t gameProfileGetSignedIn();
int32_t gameProfileGetActive();
int32_t gameProfileIsActive();

// game_profile.cpp
int32_t meGameProfileSetOnlineStatsMode(uint32_t mode);
uint32_t meGameProfileSetStatSaved();
void gameProfileInit();
void gameProfileTick();
void gameProfileActivate(uint32_t forceGuide, uint32_t allowSave);
int32_t gameProfileIsAvailableForSave();
void* meGameProfileBuildSaveData();
uint32_t meGameProfileCreateListOfValidProfiles();
void meGameProfileLoadSettings(uint32_t* loaded, uint32_t* failed);
void meGameProfileSetupPlayerProfile(uint32_t fromSettings);
void meGameProfileClearPlayerProfile();
void meGameProfileSelection(void* context);
void meGameProfileSelectionDone(void* context, uint32_t result, uint32_t choice);
void meGameProfileCreationConfirmation(void* context, uint32_t result, uint32_t choice);
void meGameProfileOverwriteConfirmation(void* context, uint32_t result, uint32_t choice);
void meGameProfileCreationWarnWrong(void* context);
int32_t meGameProfileSetupCheckDeviceValidityForProfileCheck();
uint32_t meGameProfileTickCheckDeviceValidityForProfileCheck();

}  // namespace detip::native::game
