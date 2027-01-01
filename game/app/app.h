#pragma once

// app, native (stage 2): the app main loop (stage 1 game/app/app_main.cpp, app_error.cpp, app_boot/app_boot_xenon.cpp
// and app_main/): the boot and the frame tick, the digital objects, the save file system, the guide, the missing
// controller screen and the pause. The scene stack is app_scene.h's.

#include <cstdint>

#include "game/app/app_main_file_types.h"
#include "game/app/app_types.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_pending.h"

namespace detip::native::game {

struct gameNotifyData_s;  // what a notification callback receives (app_pending.h)

}  // namespace detip::native::game

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

struct uiJournalDeviceReservation_s;  // a device the journal holds on to (ui_xui_ingame_journal_pages_pending.h)

// The file workspace's eight reserved devices as the journal reads them (appMainFileWorkspace +28 at 0x82BF614C: the
// device, in use). Native only, unmarked; defined in app_main_access.cpp.
uiJournalDeviceReservation_s* appMainFileGetReservations();

}  // namespace detip::native::ui

namespace detip::native::app {

// The app's globals, native allocations made cleared on first use (native only, unmarked: the original reads the
// globals in place): the main workspace (0x83D26F64), the digital objects (0x83D26F3C), the pause (0x83D26F5C), the
// guide (0x82C33E58), the missing controller screen (0x82C344F8), the save file system (0x82BF6130) and the app's other
// statics (app_types.h).
appMainWorkspace_s* appMainGetWorkspace();
appMainDigitalObjectsWorkspace_s* appMainDigitalObjectsGetWorkspace();
appMainPauseWorkspace_s* appMainPauseGetWorkspace();
appMainGuideInst_s* appMainGuideGetInst();
appMainNoControllerInst_s* appMainNoControllerGetInst();
appMainFileWorkspace_s* appMainFileGetWorkspace();
appMainStatics_s* appMainGetStatics();

// app_boot/app_boot_xenon.cpp
int32_t build_2678_jameslaw();
uint32_t mePlayVideos(appBootXenonMovie_s* movie);
void movieBootStatusCallback(appBootXenonMovie_s* movie);

// app_error.cpp
void meDrawMessage();

// app_main.cpp
void appMainBoot();
int32_t meTick();
int32_t appMainWorkspace_Serialise(serialise::serialiseStream_s* stream, appMainWorkspace_s* workspace);

// app_main/app_main_digitalobjects.cpp
void appMainDigitalObjectsTick();
void appMainDigitalObjectsGiftData(const void* data, uint32_t size, uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t flags);
void meAppMainDigitalObjectsSetMode(uint32_t mode);
void XTS_PinataServiceGift_OnCommit(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t context);
void XTS_PinataServiceGift_OnRollback(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t result);
void XTS_PinataServiceRetrieveForUser_OnCommit(uint32_t userIndex, uint32_t unused, const void* response);
void XTS_PinataServiceRetrieveForUser_OnRollback(uint32_t userIndex, uint32_t unused, uint32_t result);

// app_main/app_main_file.cpp
void appMainFileInit();
void appMainFileTick(int32_t noDebugInfo);
appMainFileUnit_s* appMainFileUnitInit(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data, uint32_t creationFlags, uint32_t cacheSize, uint32_t maxFileSize, const void* saveThumbnailContentData, uint32_t saveThumbnailContentDataSize);
appMainFileUnit_s* appMainFileUnitInitDelete(int32_t userIndex, const char* driveName, const platform::ContentData_s* content);
void appMainFileUnitRelease(appMainFileUnit_s* unit);
void appMainFileSubUnitInit(appMainFileUnit_s* unit, uint32_t type, appMainFileSubUnit_s** subUnitPtr, int32_t stampsContent, int32_t keepCallerData);
void appMainFileSubUnitRelease(appMainFileSubUnit_s* subUnit);
bool appMainFileSubUnitCompleteFile(appMainFileSubUnit_s* subUnit);  // native only: whether the file written is whole
void appMainFileFinishSaves();                                       // native only: before the program ends
void appMainFileSetupHeader(appMainFileHeader_s* header);
int32_t appMainFileHeaderAreEqual(const appMainFileHeader_s* firstHeader, const appMainFileHeader_s* secondHeader, int32_t ignoreSize);
int32_t meAppMainFileUnitTick(appMainFileUnit_s* unit);
void meAppMainUnitSetMode(appMainFileUnit_s* unit, int32_t mode);
appMainFileUnit_s* meAppMainFileUnitAlreadyExists(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data);
void meStorageDevicesChanged(const game::gameNotifyData_s* notification);

// app_main/app_main_file/app_main_file_load.cpp
int32_t appMainFileLoadSubUnitTick(appMainFileSubUnit_s* subUnit);
appMainFileSubUnit_s* appMainFileLoadOpenFile(appMainFileUnit_s* unit, const char* fileName);
void meAppMainFileLoadSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode);

// app_main/app_main_file/app_main_file_save.cpp
int32_t appMainFileSaveSubUnitTick(appMainFileSubUnit_s* subUnit);
appMainFileSubUnit_s* appMainFileSaveAddFile(appMainFileUnit_s* unit, const char* name, uint32_t a, const void* data, uint32_t size, uint32_t flags);
void meAppMainFileSaveSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode);

// app_main/app_main_file/app_main_file_verifyandsave.cpp
int32_t appMainFileVerifyAndSaveSubUnitTick(appMainFileSubUnit_s* subUnit);
appMainFileSubUnit_s* appMainFileVerifyAndSaveOpenFile(appMainFileUnit_s* unit, const char* name, const void* header, const void* data, uint32_t size, uint32_t flags, uint32_t fromSaveMemory);
void meAppMainFileVerifyAndSaveSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode);

// app_main/app_main_file/app_main_file_verifyandsavecontainer.cpp
int32_t appMainFileVerifyAndSaveContainerSubUnitTick(appMainFileSubUnit_s* subUnit);
appMainFileSubUnit_s* appMainFileVerifyAndSaveContainerOpenFile(appMainFileUnit_s* unit, const char* name, const void* header, ds::dsMemoryContainer_s* container, uint32_t unused, uint32_t flags);
void meAppMainFileVerifyAndSaveContainerSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode);
int32_t meAppMainFileVerifyAndSaveContainerUpdateDataToWrite(appMainFileSubUnit_s* subUnit);
uint32_t meAppMainFileVerifyAndSaveContainerGetDataSize(const appMainFileSubUnit_s* subUnit);

// app_main/app_main_guide.cpp
void appMainGuideTick();
void appMainGuideRunKeyboard(uint32_t a, uint32_t b, const char16_t* defaultText, const char16_t* title, const char16_t* description, char16_t* result, uint32_t length, appMainGuideKeyboardDoneFunc callback, void* data, uint32_t c);
void appMainGuideClearKeyboardDone();  // native only
void appMainGuideRunLogon(uint32_t panes);
[[noreturn]] void appMainGuideRunDirtyDisk();
void meAppMainGuideNotify(const game::gameNotifyData_s* data);
void meAppMainGuideSetMode(uint32_t mode);
void appMainInit();

// app_main/app_main_nocontroller.cpp
int32_t meShouldWeHalt(int32_t unused);
void meSetModeNoController(uint32_t mode);
int32_t meAppMainNoControllerPauseEverything();

// app_main/app_main_pause.cpp
void appMainPauseInit();
void meAppMainPauseSetMode(uint32_t mode);

// The fields of the app's structures other native modules read and write inline in the original (native only,
// unmarked; defined in app_main_access.cpp). Each comment gives the guest address or offset.

// The game's asset prefix, the main workspace's titleShortName (0x83D26F6C).
const char* appMainGetAssetPrefix();

// The pause state's mode (0x83D26F5C; 2 paused; appMainGetMode is the same word) and its holds on pausing (0x83D26F60,
// appMainPauseDisable; the credits' happy meter hold is the same word).
int32_t appMainGetPauseMode();
int32_t appMainGetMode();
int32_t* appMainGetPauseDisable();
uint32_t* appMainPauseGetHappyMeterHold();

// Whether the game can pause (the word at 0x83D28D70, which the start button's pause tests): it is the debug hook table's
// pause begin slot (debugHook[32], scenePinataPauseBegin), set by debugHookProjectInit, so the game pauses once the
// project's hooks are in.
uint32_t appMainGetPauseEnabled();

// The guide's mode (0x82C33E58, nonzero while it is up), its active blades (0x82C33E5C; appMainGetSystemFlags is the
// same word) and its device selector's parameters (+0x648).
uint32_t appMainGetGuideActive();
uint32_t appMainGuideGetActiveBlades();
uint32_t appMainGetSystemFlags();
appMainGuideDeviceSelector_s* appMainGetGuideDeviceSelector();

// The missing controller screen's mode (0x82C344F8; 2 while the game is halted) and its halt disable (+0x10, both
// forms other modules use).
uint32_t appMainGetNoControllerState();
uint32_t* appMainGetNoControllerHaltDisable();
int32_t* appMainGetNoControllerTestDisable();

// The digital objects' mode (0x83D26F3C: 0 inactive, 2 active) and callbacks (+0x08).
int32_t* appMainDigitalObjectsGetState();
appMainDigitalObjectsCallbacks_s* appMainDigitalObjectsGetCallbacks();

// The save file system's saving switch (0x82BF6130) and reserved devices (+0x1C): the table, one entry's two words,
// and an entry cleared.
int32_t appMainFileGetEnableSaving();
appMainFileReservedDevice_s* appMainFileGetReservedDevices();
uint32_t* appMainFileWorkspaceGetDeviceEntry(uint32_t index);
void appMainFileReservedDeviceClear(appMainFileReservedDevice_s* device);

// A file unit's creation flags (+0x3B4), mode (+0x3B8), sub units' sentinel (+0x3BC), close flag (+0x3C4), device
// removed flag (+0x3D0) and users (+0x3D4); its content's result (+0x394), device (+0x14) and pending operation
// (+0x374); and its release callback (+0x40C, its data +0x410). The callers' callback takes the unit as a word, which
// only holds in 32 bit pointer mode; the unit stores it as its own type.
using appMainFileUnitDoneFunc = void (*)(uint32_t result, void* context);
uint32_t appMainFileUnitGetCreationFlags(const appMainFileUnit_s* unit);
int32_t appMainFileUnitGetMode(const appMainFileUnit_s* unit);
ds::dsLinkedListNode_s* appMainFileUnitGetFileSentinel(appMainFileUnit_s* unit);
int32_t& appMainFileUnitFlagForClose(appMainFileUnit_s* unit);
int32_t& appMainFileUnitDeviceRemoved(appMainFileUnit_s* unit);
uint32_t& appMainFileUnitCounter(appMainFileUnit_s* unit);
int32_t appMainFileUnitGetResult(const appMainFileUnit_s* unit);
uint32_t appMainFileUnitGetDevice(const appMainFileUnit_s* unit);
int32_t appMainFileUnitGetPending(const appMainFileUnit_s* unit);
void appMainFileUnitSetDoneCallback(appMainFileUnit_s* unit, appMainFileUnitDoneFunc callback, void* context);

// A sub unit's mode (+0x0C), close flag (+0x430) and data (+0x18).
int32_t appMainFileSubUnitGetMode(const appMainFileSubUnit_s* subUnit);
int32_t& appMainFileSubUnitFlagForClose(appMainFileSubUnit_s* subUnit);
const void* appMainFileSubUnitGetData(const appMainFileSubUnit_s* subUnit);

// The kiosk demo's states (demoLaunchData_s.state): waiting for a player at the attract screen, and played.
inline constexpr int32_t kDemoStateWaiting = 1;
inline constexpr int32_t kDemoStatePlayed = 2;

// The launch data the demo launcher hands the game (main's launch data at 0x82C33D34 while main's demo flag at
// 0x82C33D48 is set, 'CDL1' at its start): the kiosk's state (+4) and the attract screen's idle delay in milliseconds
// (+8, below 0 to quit to the launcher). The screen saver and the cutscene blends of the attract sequence read it.
struct demoLaunchData_s {
  uint32_t magic;
  int32_t state;
  int32_t attractDelay;
};

// The demo launcher's launch data, null when the game was not started by it. Native only: the guest reads it inline.
demoLaunchData_s* appMainGetDemoLaunchData();
int32_t appMainGetDemoMode();

}  // namespace detip::native::app
