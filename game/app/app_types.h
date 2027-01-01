#pragma once

// app, native (stage 2): the structures of the app main loop's modules (stage 1 game/app/app_types.h): the main
// workspace, the digital objects service, the guide and its blades, the missing controller screen, the pause state,
// the boot movies and the messages the app sends. The scene stack's structures are in app_scene_types.h, the save file
// system's in app_main_file_types.h.
//
// Same field order as the guest, little endian, every guest address a Ptr and every callback an Fn, so in 32 bit
// pointer mode the sizes and offsets are the guest's (checked at the end).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_pending.h"  // platform::AsyncResult_s, app::appMainGuideDeviceSelector_s
#include "game/obj/obj_types.h"

namespace detip::native::game {

struct gameNotifyNode_s;  // a registered notification callback (stage 1 game/game, gameNotifyInst_s)

}  // namespace detip::native::game

namespace detip::native::movie {

struct moviePlayerWmv_s;  // a movie player (stage 1 game/movie)

}  // namespace detip::native::movie

namespace detip::native::app {

// xenontvConsole_s: a connection to the Xbox Live TV service the digital objects use (appMainBoot allocates and fills
// one).
struct xenontvConsole_s {
  uint32_t userIndex;     // +0x00 -1 until logged on
  Ptr<void> log;          // +0x04 xenontvLogger
  int32_t mode;           // +0x08 xenontvConsoleMode_e: 1 inactive, 4 active
  Ptr<void> handle;       // +0x0C xenontvTaskHandle_s
  uint8_t permissions;    // +0x10
  uint8_t unknown_11[3];  // +0x11
  uint32_t unknown_14;    // +0x14 cleared by appMainBoot
};

// The console modes the app tests (xenontvConsoleMode_e).
inline constexpr int32_t kConsoleModeInactive = 1;
inline constexpr int32_t kConsoleModeActive = 4;

// The callbacks the digital objects tell the game with: a gift taken or rolled back by the service (its user, the
// player it went to, its description, size and data, then the service's context or the failure), the start of a
// retrieve (the gift count), each gift received (its user, data and size, and whether it came from the service), the
// end of a retrieve, and a retrieve rolled back (the failure).
using appMainDigitalObjectsGiftFunc = void (*)(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t contextOrResult);
using appMainDigitalObjectsRetrieveStartFunc = void (*)(uint32_t count);
using appMainDigitalObjectsRetrieveFunc = void (*)(uint32_t userIndex, const void* data, uint32_t size, uint32_t fromService);
using appMainDigitalObjectsRetrieveEndFunc = void (*)();
using appMainDigitalObjectsRetrieveRollbackFunc = void (*)(uint32_t result);

// The callbacks, as the digital objects workspace holds them from its +0x08 (the game's digital objects controller
// fills them).
struct appMainDigitalObjectsCallbacks_s {
  Fn<appMainDigitalObjectsGiftFunc> giftOnCommit;                         // +0x08
  Fn<appMainDigitalObjectsGiftFunc> giftOnRollback;                       // +0x0C
  Fn<appMainDigitalObjectsRetrieveStartFunc> retrieveOnCommitStart;       // +0x10
  Fn<appMainDigitalObjectsRetrieveFunc> retrieveOnCommit;                 // +0x14
  Fn<appMainDigitalObjectsRetrieveEndFunc> retrieveOnCommitEnd;           // +0x18
  Fn<appMainDigitalObjectsRetrieveRollbackFunc> retrieveOnRollback;       // +0x1C
};

// appMainDigitalObjectsWorkspace_s: the digital objects (gifts sent to and from the Xbox Live service; the guest's at
// 0x83D26F3C). Retail drops the beta's gift list, so the callbacks follow the console directly.
struct appMainDigitalObjectsWorkspace_s {
  int32_t mode;                                 // +0x00 appMainDigitalObjectsMode_e: 0 inactive, 1 logging on, 2 active
  Ptr<xenontvConsole_s> console;                // +0x04
  appMainDigitalObjectsCallbacks_s callbacks;   // +0x08
};

// The digital objects modes (appMainDigitalObjectsMode_e).
inline constexpr int32_t kDigitalObjectsModeInactive = 0;
inline constexpr int32_t kDigitalObjectsModeLoggingOn = 1;
inline constexpr int32_t kDigitalObjectsModeActive = 2;

// appMainPauseWorkspace_s: the pause state (the guest's at 0x83D26F5C).
struct appMainPauseWorkspace_s {
  int32_t mode;       // +0x00 appMainPauseMode_e: 0 none, 1 inactive, 2 paused
  int32_t canBeUsed;  // +0x04 (IDA: appMainPauseDisable) holds on pausing
};

inline constexpr int32_t kPauseModeInactive = 1;
inline constexpr int32_t kPauseModePaused = 2;

// appMainWorkspace_s: the app's own workspace (the guest's at 0x83D26F64; appMainWorkspace_Serialise gives it 12
// bytes).
struct appMainWorkspace_s {
  int32_t dummy;                    // +0x00
  int32_t disableFramebufferClear;  // +0x04
  Ptr<const char> titleShortName;   // +0x08 "pinata", set by appMainBoot
};

// What the keyboard blade calls when it closes, with the data it was given.
using appMainGuideKeyboardDoneFunc = void (*)(void* data);

// The parameters of the keyboard blade (appMainGuideRunKeyboard fills them; appMainGuideTick shows the keyboard with
// them).
struct appMainGuideKeyboard_s {
  platform::AsyncResult_s overlapped;                    // +0x000 internalLow is 997 (ERROR_IO_PENDING) while it runs
  int32_t userIndex;                                     // +0x01C
  uint32_t layout;                                       // +0x020 1 for the locales with their own keyboard
  char16_t defaultText[256];                             // +0x024
  char16_t titleText[256];                               // +0x224
  char16_t descriptionText[256];                         // +0x424
  Ptr<char16_t> buffer;                                  // +0x624 the caller's result buffer
  uint32_t bufferSize;                                   // +0x628 characters
  Fn<appMainGuideKeyboardDoneFunc> completedCallback;    // +0x62C
  Ptr<void> completedCallbackData;                       // +0x630
  uint8_t unknown_634[4];                                // +0x634
};

// The marketplace blade's parameters.
struct appMainGuideMarketplace_s {
  uint32_t userIndex;          // +0x00
  uint32_t entryPoint;         // +0x04
  uint64_t offerId;            // +0x08
  uint32_t contentCategories;  // +0x10
  uint8_t unknown_14[4];       // +0x14
};

// appMainGuideInst_s: the guide (the guest's at 0x82C33E58). The beta gives every blade the keyboard's layout; retail
// keeps only what each blade's call takes. The device selector's parameters are fs_pending.h's
// appMainGuideDeviceSelector_s, which the file system fills before it asks for the selector.
struct appMainGuideInst_s {
  int32_t mode;                             // +0x000 appMainGuideMode_e
  uint32_t activeBlades;                    // +0x004 1 marketplace, 2 keyboard, 4 device, 8 logon
  Ptr<game::gameNotifyNode_s> notify;       // +0x008 set by gameNotifyCallbackInit
  uint32_t pauseCounter;                    // +0x00C
  appMainGuideKeyboard_s keyboard;          // +0x010
  appMainGuideDeviceSelector_s device;      // +0x648
  appMainGuideMarketplace_s marketplace;    // +0x680
  uint32_t logonPanes;                      // +0x698 the sign in blade's panes
  uint8_t unknown_69C[4];                   // +0x69C
};

// The guide modes (appMainGuideMode_e): each blade has a start mode and an in use mode.
inline constexpr int32_t kGuideModeInactive = 0;
inline constexpr int32_t kGuideModeActive = 1;  // the guide itself is open
inline constexpr int32_t kGuideModeKeyboardStart = 2;
inline constexpr int32_t kGuideModeKeyboardInUse = 3;
inline constexpr int32_t kGuideModeDeviceStart = 4;
inline constexpr int32_t kGuideModeDeviceInUse = 5;
inline constexpr int32_t kGuideModeMarketplaceStart = 6;
inline constexpr int32_t kGuideModeMarketplaceInUse = 7;
inline constexpr int32_t kGuideModeLogonStart = 8;
inline constexpr int32_t kGuideModeLogonInUse = 9;

// The activeBlades bits.
inline constexpr uint32_t kBladeMarketplace = 1;
inline constexpr uint32_t kBladeKeyboard = 2;
inline constexpr uint32_t kBladeDevice = 4;
inline constexpr uint32_t kBladeLogon = 8;

// appMainNoControllerInst_s: the missing controller screen (the guest's at 0x82C344F8).
struct appMainNoControllerInst_s {
  uint32_t mode;                        // +0x00 1 watching, 2 halted, 3 waiting for a sign in
  Ptr<game::gameNotifyNode_s> notify;   // +0x04
  uint32_t handle;                      // +0x08 the NoController XUI scene, -1 without one
  int32_t isHalted;                     // +0x0C
  int32_t haltDisabled;                 // +0x10 nonzero: never halt (beta: canBeUsed; IDA: appMainNoControllerHaltDisable)
};

inline constexpr uint32_t kNoControllerModeWatching = 1;
inline constexpr uint32_t kNoControllerModeHalted = 2;
inline constexpr uint32_t kNoControllerModeWaiting = 3;

// appBootXenonMovie_s: a boot movie being played (mePlayVideos, movieBootStatusCallback).
struct appBootXenonMovie_s {
  Ptr<movie::moviePlayerWmv_s> moviePlayer;  // +0x00 whose +0x0C is the XMV player
  Ptr<void> pad;                             // +0x04 padInfo_s, whose buttons skip the last movie
  int32_t finished;                          // +0x08
};

// The app's statics that are not part of a workspace: the boot movies cached (FinishedCachingMovies, 0x83D26F38), the
// dirty disk report's switch and error (0x82C33D50 and 0x82C33D54, appErrorReportDirtyDisk's; appMainBoot clears them),
// the build line of a save file header (0x82C33D58) and the list of 24 byte blocks appMainInit makes and nothing reads
// (0x82C3A57C). Native only: the guest keeps them at fixed addresses.
struct appMainStatics_s {
  int32_t finishedCachingMovies;
  int32_t dirtyDiskIgnored;
  int32_t dirtyDiskError;
  char buildInfoText[256];
  Ptr<ds::dsList_s> unusedList;
};

// supportMsg UI_GuideStateChanged: the message the guide sends the UI when it pauses or unpauses the game.
struct appMainGuideStateChangedMsg_s {
  obj::objMsg_s header;  // +0x00 objMsg_e 244
  int32_t state;         // +0x04 1 paused by the guide, 0 not
};

// objMsg_System_StorageDevicesChanged: every scene controller hears whether a device the game used went.
struct appMainStorageDevicesChangedMsg_s {
  obj::objMsg_s header;  // +0x00 objMsg_e 245
  uint32_t removed;      // +0x04 itLooksAsThoughOneOfTheDevicesWeWereUsingHasBeenRemoved
  uint32_t handled;      // +0x08
};

// The objMsg ids the app modules send.
inline constexpr uint32_t kMsgGuideOpened = 242;
inline constexpr uint32_t kMsgGuideStateChanged = 244;
inline constexpr uint32_t kMsgStorageDevicesChanged = 245;
inline constexpr uint32_t kMsgNoControllerHalted = 247;
inline constexpr uint32_t kMsgNoControllerResumed = 248;

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/app/app_types.h).
static_assert(sizeof(xenontvConsole_s) == 0x18 && sizeof(appMainDigitalObjectsWorkspace_s) == 0x20 && offsetof(appMainDigitalObjectsWorkspace_s, callbacks) == 0x8);
static_assert(sizeof(appMainPauseWorkspace_s) == 0x8 && sizeof(appMainWorkspace_s) == 0xC);
static_assert(sizeof(appMainGuideKeyboard_s) == 0x638 && offsetof(appMainGuideKeyboard_s, buffer) == 0x624 && offsetof(appMainGuideKeyboard_s, completedCallback) == 0x62C);
static_assert(sizeof(appMainGuideDeviceSelector_s) == 0x38 && sizeof(appMainGuideMarketplace_s) == 0x18);
static_assert(offsetof(appMainGuideInst_s, keyboard) == 0x10 && offsetof(appMainGuideInst_s, device) == 0x648 && offsetof(appMainGuideInst_s, marketplace) == 0x680);
static_assert(offsetof(appMainGuideInst_s, logonPanes) == 0x698 && sizeof(appMainGuideInst_s) == 0x6A0);
static_assert(sizeof(appMainNoControllerInst_s) == 0x14 && sizeof(appBootXenonMovie_s) == 0xC);
static_assert(sizeof(appMainGuideStateChangedMsg_s) == 0x8 && sizeof(appMainStorageDevicesChangedMsg_s) == 0xC);
#endif

}  // namespace detip::native::app
