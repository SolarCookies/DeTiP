#pragma once

// desc, native: a save's description, its components added and executed back into the game (stage 1 game/desc).

#include <cstdint>

#include "game/desc/desc_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::ui {
struct uiGameShopUnlockableSaved_s;
}  // namespace detip::native::ui

namespace detip::native::desc {

// desc_com.
uint32_t desc_meCountEntries(const uint8_t* list, uint32_t* bytes);
uint8_t* descComAdd(descList_s* list, uint32_t type, uint32_t version);

// desc_add.
void descAddLabel(const descSaveUnit_s* unit, uint32_t unused, descList_s* desc);
void descAddPinatascriptAvatar(const void* object, uint32_t unused, descList_s* desc);
void descAddShopUnlockable(const ui::uiGameShopUnlockableSaved_s* saved, uint32_t unused, descList_s* desc);

// desc_execute: each takes the garden scene, the component and the load's flags (the ones without flags ignore them).
uint32_t descExecuteAudioCategoryVolumes(void* garden, uint8_t* desc, uint32_t flags);
int32_t descExecuteValidAudioCategoryVolumes(void* garden, const uint8_t* desc, uint32_t flags);
uint32_t descCreditsExecuteGetSoftwareVersion();
uint32_t descExecuteAwards(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecuteCredits(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecuteGardenSize(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecuteLabel(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecuteTime(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecutePlayerAlertFirstSighting(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecutePlayerAlert(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecutePlayerConversation(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecutePlayerHistory(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecutePlayerMVPEntry(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecuteGetSoftwareVersion15();
uint32_t descExecutePinatascriptAvatar(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecutePlayerProfile(void* garden, uint8_t* desc, uint32_t flags);
uint32_t descExecuteGetSoftwareVersion8();
uint32_t descExecutePoints(void* garden, uint8_t* desc, uint32_t flags);

// desc_type: the component types' function tables (types 1 to kDescTypeCount), as descComExecuteList calls them: the
// software version a component of the type is saved at, whether one can be executed, and its execute (given the last
// nonzero result of the executes before it and the list's keep going word).
inline constexpr uint32_t kDescTypeCount = 18;
uint32_t descTypeGetVersion(uint32_t type);
uint32_t descTypeCanExecute(uint32_t type, const void* desc);
uint32_t descTypeExecute(uint32_t type, const void* desc, uint32_t previous, uint32_t* keepGoing);

// The saved category volumes (the guest's four floats at 0x82BF73EC: +0 sound effects, +4 speech, +8 music, +12 a
// fourth), which the audio volumes component sets.
float* descAudioVolumesGet();

}  // namespace detip::native::desc
