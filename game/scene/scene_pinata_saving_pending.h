#pragma once

// scene, native: what the pinata game's saving (scene_pinata/scene_pinata_saving.cpp) calls that has no native version
// yet. Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated here word for word.
//
// A few are not guest functions but fields the original reads or writes inline in structures that have no native
// layout yet (the app's save file units, the save and load manager, the live users, the cursor). They are declared as
// accessors, with the guest address or offset the original uses; an accessor returning a reference is one the original
// writes through. support's save slots and the app's reserved devices are laid out here as far as the saving uses them.

#include <cstddef>
#include <cstdint>

#include "game/app/app_main_file_types.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_region.h"
#include "game/support/support_core_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker (stage 1 game/cursor/cursor_marker)

}  // namespace detip::native::cursor

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiXuiSystem_s;         // the XUI system the ui draws its scenes with
struct uiXuiFocusManager_s;   // the XUI system's focus manager (XuiFocusManager)

}  // namespace detip::native::ui

namespace detip::native::app {

inline constexpr int kAppMainFileReservedDevices = 8;
int32_t appMainFileGetEnableSaving();
appMainFileReservedDevice_s* appMainFileGetReservedDevices();

// appMainFileUnitInit(userIndex, driveName, data, creationFlags, cacheSize, maxFileSize, saveThumbnailContentData,
// saveThumbnailContentDataSize) (sub_821C6830): the package of a save content for the signed in user, one more user
// counted when it is open already.
appMainFileUnit_s* appMainFileUnitInit(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data, uint32_t creationFlags, uint32_t cacheSize, uint32_t maxFileSize, const void* saveThumbnailContentData, uint32_t saveThumbnailContentDataSize);

// appMainFileUnitRelease(unit) (sub_821C6B10) and appMainFileSubUnitRelease(subUnit) (sub_821C6DB8).
void appMainFileUnitRelease(appMainFileUnit_s* unit);
void appMainFileSubUnitRelease(appMainFileSubUnit_s* subUnit);

// appMainFileVerifyAndSaveOpenFile(unit, name, header, data, size, flags, fromSaveMemory) (sub_821C5D40): a file of the
// package written from one block behind a copy of the header; fromSaveMemory is 1 when the block is a save memory's.
appMainFileSubUnit_s* appMainFileVerifyAndSaveOpenFile(appMainFileUnit_s* unit, const char* name, const void* header, const void* data, uint32_t size, uint32_t flags, uint32_t fromSaveMemory);

// appMainFileVerifyAndSaveContainerOpenFile(unit, name, header, container, unused, flags) (sub_821C6248): a file of the
// package written from a save memory's units behind a copy of the header.
appMainFileSubUnit_s* appMainFileVerifyAndSaveContainerOpenFile(appMainFileUnit_s* unit, const char* name, const void* header, ds::dsMemoryContainer_s* container, uint32_t unused, uint32_t flags);

// A file unit's fields (appMainFileUnit_s, stage 1 game/app/app_main/app_main_file_types.h): its creation flags
// (+0x3B4), its mode (+0x3B8, 29 when the device is full), its sub units' sentinel (+0x3BC), its close flag (+0x3C4),
// its device removed flag (+0x3D0) and its users (+0x3D4). Read and written inline.
uint32_t appMainFileUnitGetCreationFlags(const appMainFileUnit_s* unit);
int32_t appMainFileUnitGetMode(const appMainFileUnit_s* unit);
ds::dsLinkedListNode_s* appMainFileUnitGetFileSentinel(appMainFileUnit_s* unit);
int32_t& appMainFileUnitFlagForClose(appMainFileUnit_s* unit);
int32_t& appMainFileUnitDeviceRemoved(appMainFileUnit_s* unit);
uint32_t& appMainFileUnitCounter(appMainFileUnit_s* unit);

// A sub unit's mode (appMainFileSubUnit_s +0x0C, 41 when the device is full) and close flag (+0x430). Read and written
// inline.
int32_t appMainFileSubUnitGetMode(const appMainFileSubUnit_s* subUnit);
int32_t& appMainFileSubUnitFlagForClose(appMainFileSubUnit_s* subUnit);

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene (the scene workspace's +0xC60 unit, its +4), null
// without one. (Also in cam_pending.h and scene_main_pending.h.)
appScene_s* appSceneGetActiveScene();

// The viewed unit's scene (the scene workspace 0x83D26F70, +0xC64 unit, its +4), null without one. Read inline. (Also
// in cam_pending.h.)
appScene_s* appSceneGetViewedScene();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// appSceneIsThreadId(scene, id) (sub_821CACD0): whether the scene's thread id is id. (Also in scene_misc_pending.h.)
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in other pending headers.)
float appGetDeltaTick();

// The cutscenes allocated (the guest word at 0x83D28CE4). (Also in pinatajuice_pending.h.)
uint32_t appGetAllocatedCutscenes();

}  // namespace detip::native::app

namespace detip::native::support {

// support's save slots (0x82BA4838, 60 bytes each; stage 1 game/support/support_pinata/support_pinata_savegame.cpp): 0
// the garden, 1 the profile, 2 the just for fun garden. The builders, names and sizes are constant; the thumbnail's
// fields are filled by supportPinataSaveGameLoadThumbnail. Laid out here as far as the saving uses them.
using supportPinataSaveGameBuildDataFunc = void* (*)();
using supportPinataSaveGameDataSizeFunc = uint32_t (*)(const void* data);
inline constexpr int kSupportPinataSaveGameSlots = 3;
supportPinataSaveGameSlot_s* supportPinataSaveGameGetSlots();

// supportPinataSaveGameLoadThumbnail(thumbnail) (native only, for the console's file open and read of the thumbnail,
// meSaveGameThumbnailOpenFileCompleteCB and meSaveGameThumbnailReadFileCompleteCB): the slot's thumbnail asset loaded
// into a buffer of the slot's own and marked read, or its error kept. thumbnail is a supportPinataSaveGameSlot_s.
void supportPinataSaveGameLoadThumbnail(void* thumbnail);

// supportPinataSaveGameCanSaveDataSafely(gardenOk, profileOk, gardenWait, profileWait) (sub_82591B70): whether the
// garden and the profile can be saved now, in the two flags; the reason when not.
uint32_t supportPinataSaveGameCanSaveDataSafely(uint32_t* gardenOk, uint32_t* profileOk, uint32_t* gardenWait, uint32_t* profileWait);

// supportPinataSaveGameAutoSaveToDefaultSpot(garden, profile, flags, force) (sub_825914D0): an auto save of the garden
// or the profile started when the game allows it now; 0 when it is not possible now.
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t garden, uint32_t profile, uint32_t flags, uint32_t force);

}  // namespace detip::native::support

namespace detip::native::serialise {

// The save and load manager's workspace (0x82C54BF8, stage 1 game/serialise/serialise_manager.cpp) as far as a save is
// asked of it: its serialise type (+0x00, 1 a game), file type (+0x04), save flag (+0x08), stage (+0x0C, 0 while
// idle), save to memory only flag (+0x94) and the save memory it is writing (+0xB4). Read and written inline.
uint32_t& serialiseManagerSerialiseType();
uint32_t& serialiseManagerFileType();
uint32_t& serialiseManagerSave();
uint32_t& serialiseManagerStage();
uint32_t& serialiseManagerSaveToMemoryOnly();
Ptr<ds::dsMemoryContainer_s>& serialiseManagerSaveGame();

// meFreeSaveMemory(save) (sub_82280220): the save memory *save points at destroyed and freed, *save cleared.
void meFreeSaveMemory(Ptr<ds::dsMemoryContainer_s>* save);

}  // namespace detip::native::serialise

namespace detip::native::pad {

// The pad hardware's rumble pause flag (Me_116.pause, the word at 0x82C4E638): set when a save or load starts from
// idle. Written inline.
uint32_t& padHardwareRumblePause();

}  // namespace detip::native::pad

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's active for save flag (+68). Read inline. (Also in scene_pinata_pending.h.)
int32_t& gardenMainActiveForSave(gardenMain_s* garden);

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none; the garden's settings of gardenMainGetSettings).
// Written inline. The saving reads the first nine, the gift slots (4 or 0xFE while free). (Also in
// scene_pinata_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

}  // namespace detip::native::garden

namespace detip::native::player {

// The player the garden is played as: the tutorial's player in the tutorial or just for fun garden when there is
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the original.
// (Also in other pending headers.)
playerInst_s* playerInstGetCurrentPlayer();

// playerInstWorkspace_s.justForFunFlag (the guest word at 0x83DBED4C + 0x34): nonzero in the just for fun mode. (Also
// in stats_pending.h.)
int32_t playerInstGetJustForFunFlag();

// The award being shown (Me_280.pendingAward, the word at 0x83DBECC0), null for none. Read inline. (Also in
// award_pending.h.)
const void* playerAwardsGetPendingAward();

}  // namespace detip::native::player

namespace detip::native::game {

// The game session's mode (the word at 0x83A5A880): 2 while the garden is played. Read inline.
int32_t gameSessionGetMode();

// meGameProfileSetOnlineStatsMode(mode) (sub_824D9060): the profile's online stats handles for mode (1 reading).
int32_t meGameProfileSetOnlineStatsMode(uint32_t mode);

}  // namespace detip::native::game

namespace detip::native::live {

// The state of a local user of the user group (meLiveUserGroup_s.users[user].state, 0x82C4AC70 + 0x48 + user * 0x48;
// liveUserState_e, 2 active on Live). Read inline. The live module will take it from platform::online, which reports
// every user offline.
int32_t liveUserGroupGetUserState(uint32_t user);

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (Also in other
// pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (Also in scene_pinata_pending.h; the user also in fs_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// The XUI system's focus manager (+88, null for none) and its word at +4, set while it is busy. Read inline.
uiXuiFocusManager_s* uiXuiSystemGetFocusManager(const uiXuiSystem_s* system);
int32_t uiXuiFocusManagerGetBusy(const uiXuiFocusManager_s* manager);

// uiGameShowSaving(owner) (sub_825B4118): the saving scene opened; its handle. uiGameCloseSaving(handle)
// (sub_825B4170): it asked to close.
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);

// uiXuiIngameAlertsBarAreAnyAutomaticAlerts() (sub_825D8138): whether the alerts bar has an automatic alert waiting or
// on show.
uint32_t uiXuiIngameAlertsBarAreAnyAutomaticAlerts();

}  // namespace detip::native::ui

namespace detip::native::cursor {

// cursorInstIsBusy(cursor) (sub_822CB160), cursorInstGetPartnerCursor(cursor) (sub_822CBB08, the other cursor of the
// same player box) and cursorMarkerIsCarrying(marker) (sub_822E0938).
uint32_t cursorInstIsBusy(cursorInst_s* cursor);
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);
uint32_t cursorMarkerIsCarrying(cursorMarker_s* marker);

// A cursor's camera's avatar (the camera at +216, its avatar at +0), its marker (+224), whether it is driven remotely
// (+1280) and its position (+3924). Read inline.
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar
