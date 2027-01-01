#pragma once

// app, native: what the app main loop's files share (stage 1 game/app/app_support.h and
// app_main/app_main_file_support.h): the debug hooks the original calls inline, the multiplayer test, the messages to
// the UI, and the patterns the compiler inlined into each file (the guide pausing the game and leaving a mode, the
// scene pause sweep, the save files' reads and writes and list walks).

#include <cstdint>

#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/app/app_scene.h"
#include "game/app/app_types.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs.h"
#include "game/obj/obj.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_types.h"

namespace detip::native::app::support {

// A debug hook called with data when one is set (the original reads the hook table inline, debugHook at 0x83D28CF0).
inline void CallDebugHook(uint32_t slot, void* data) {
  const debug::debugHookFunc hook = debug::debugHookGetHooks()[slot];
  if (hook != nullptr) {
    hook(data);
  }
}

// The session every multiplayer test of the app asks about.
inline constexpr uint32_t kMainSession = 101;

inline bool IsMultiplayerGame() {
  return live::liveSessionInstIsMultiplayerGame(kMainSession) != 0;
}

// A message of id with nothing more sent to the UI.
inline void SendUiMsg(uint32_t id) {
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, id);
  ui::uiSystemMessageHandler(&msg);
}

// supportMsg_Send_UI_GuideStateChanged(state), inlined.
inline void SendGuideStateChanged(int32_t state) {
  appMainGuideStateChangedMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgGuideStateChanged);
  msg.state = state;
  ui::uiSystemMessageHandler(&msg);
}

// meAppMainGuideShouldPauseGame, inlined: the guide pauses the game unless it is a multiplayer game or the game is
// paused already.
inline bool GuideShouldPauseGame() {
  return !IsMultiplayerGame() && appMainPauseGetWorkspace()->mode != kPauseModePaused;
}

// The guide pausing the game: the rumble paused, every scene asked to pause, the pause counted and the UI told.
inline void GuidePauseGame() {
  pad::padHardwareRumblePause() = 1;
  appScenePauseAllScenes();
  appMainGuideInst_s* guide = appMainGuideGetInst();
  ++guide->pauseCounter;
  SendGuideStateChanged(1);
}

// Leaving an in use mode drops its blade from activeBlades.
inline void GuideDropBlade(int32_t mode) {
  appMainGuideInst_s* guide = appMainGuideGetInst();
  switch (mode) {
    case kGuideModeKeyboardInUse:
      guide->activeBlades &= ~kBladeKeyboard;
      break;
    case kGuideModeDeviceInUse:
      guide->activeBlades &= ~kBladeDevice;
      break;
    case kGuideModeMarketplaceInUse:
      guide->activeBlades &= ~kBladeMarketplace;
      break;
    case kGuideModeLogonInUse:
      guide->activeBlades &= ~kBladeLogon;
      break;
    default:
      break;
  }
}

// What meAppMainGuideSetMode does on leaving mode for next (each caller inlines it): leaving inactive pauses the game
// (unless the guide should not, or a keyboard is starting) and tells the UI the guide opened; leaving an in use mode
// drops its blade.
inline void GuideLeaveMode(int32_t mode, int32_t next) {
  if (mode != kGuideModeInactive) {
    GuideDropBlade(mode);
    return;
  }
  if (GuideShouldPauseGame() && next != kGuideModeKeyboardStart && next != kGuideModeKeyboardInUse) {
    GuidePauseGame();
  }
  SendUiMsg(kMsgGuideOpened);
}

// The scene id of the first unit holding scene; kAppSceneIdNone when none does.
inline int32_t SceneIdOf(const appScene_s* scene) {
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (scene == unit.scene.get()) {
      return unit.id;
    }
  }
  return kAppSceneIdNone;
}

// Every loaded scene, first unit to last, asked to pause (sceneMainSetMode(scene, pause), inlined) and flagged as
// paused for that reason (the UI master's scene is asked but not flagged). The original flags the scene it reads again
// after the pause, and writes the flag at guest address flagOffset when that read gives no scene; natively that read
// cannot change, so the scene is flagged when there is one.
inline void PauseScenesAndFlag(int32_t appScene_s::*pausedFlag) {
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (!unit.scene) {
      continue;
    }
    scene::sceneMainSetMode(unit.scene, kSceneModePause);
    appScene_s* const scene = unit.scene;
    if (scene != nullptr && SceneIdOf(scene) != kAppSceneIdUIMaster) {
      scene->*pausedFlag = 1;
    }
  }
}

// The save file code's shared pieces (stage 1 game/app/app_main/app_main_file_support.h): the patterns the compiler
// inlined into every file type (an overlapped read or write of a file, the round up of a size to whole 0x200 byte
// sectors, the linked list walks) and the results it compares.

// The pending result of an overlapped call (ERROR_IO_PENDING).
inline constexpr uint32_t kErrorIoPending = 997;

// The open arguments of the file types (meFsGameInstOpenFile's creation and flags).
inline constexpr uint32_t kOpenAlways = 4;
inline constexpr uint32_t kFileFlagOverlapped = 0x40000000;

// The HRESULTs the file code sets itself.
inline constexpr uint32_t kErrorHeadersDiffer = 0x80141208;  // a verify found another save's header in the file
inline constexpr uint32_t kErrorBadValidation = 0x8014120A;  // a load found no validation string
inline constexpr uint32_t kErrorBadSize = 0x8014120C;        // a load found a header size that does not fit

// A size rounded up to whole 0x200 byte sectors, by the original's signed remainder (a negative size rounds toward
// zero).
inline uint32_t RoundUpToSector(uint32_t size) {
  const int32_t value = static_cast<int32_t>(size);
  const int32_t remainder = value % 0x200;
  if (remainder > 0) {
    return static_cast<uint32_t>(value - remainder + 0x200);
  }
  if (remainder < 0) {
    return static_cast<uint32_t>(value - remainder);
  }
  return size;
}

// fsGameFileInstReadFile and fsGameFileInstWriteFile, inlined: the file's overlapped set to offset, then the read or
// write of size bytes at buffer. A call that fails at once leaves the error in the file's lastError, and a pending one
// marks the file pending. False when it failed for good.
inline bool FinishTransfer(fs::fsGameFileInst_s* file, int32_t done) {
  if (done != 0) {
    return true;
  }
  const uint32_t error = platform::LastError();
  file->lastError = error;
  if (error != kErrorIoPending) {
    return false;
  }
  file->pending = 1;
  return true;
}

inline bool FileRead(fs::fsGameFileInst_s* file, void* buffer, uint32_t size, uint32_t offset) {
  fs::meFsGameFileClearOverlapped(file, offset);
  uint32_t transferred = 0;
  return FinishTransfer(file, platform::FileRead(file->handle, buffer, size, &transferred, &file->overlapped));
}

inline bool FileWrite(fs::fsGameFileInst_s* file, const void* buffer, uint32_t size, uint32_t offset) {
  fs::meFsGameFileClearOverlapped(file, offset);
  uint32_t transferred = 0;
  return FinishTransfer(file, platform::FileWrite(file->handle, buffer, size, &transferred, &file->overlapped));
}

// A sub unit's file is idle (no overlapped operation running); its lastError then becomes the sub unit's.
inline bool TakeFileResult(appMainFileSubUnit_s* subUnit) {
  const fs::fsGameFileInst_s* file = subUnit->file;
  if (file->pending != 0) {
    return false;
  }
  subUnit->lastError = static_cast<int32_t>(file->lastError);
  return true;
}

// dsLinkedListGetListLength, inlined: back from the sentinel to the first node, then the nodes after it.
inline int32_t ListLength(ds::dsLinkedListNode_s* sentinel) {
  ds::dsLinkedListNode_s* first = sentinel;
  for (ds::dsLinkedListNode_s* node = sentinel->prevPtr; node != nullptr; node = node->prevPtr) {
    first = node;
  }
  int32_t length = 0;
  for (ds::dsLinkedListNode_s* node = first->nextPtr; node != nullptr; node = node->nextPtr) {
    ++length;
  }
  return length;
}

// dsLinkedListAddToTail, inlined: node (already cleared) after the last node of the sentinel's list.
inline void AddToTail(ds::dsLinkedListNode_s* sentinel, ds::dsLinkedListNode_s* node) {
  ds::dsLinkedListNode_s* tail = sentinel;
  while (tail->nextPtr != nullptr) {
    tail = tail->nextPtr;
  }
  tail->nextPtr = node;
  node->prevPtr = tail;
  node->nextPtr = nullptr;
}

using ds::Unlink;

// The unit or sub unit whose list node is node (the node is the first field of both).
inline appMainFileUnit_s* FileUnitOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<appMainFileUnit_s*>(node);
}

inline appMainFileSubUnit_s* FileSubUnitOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<appMainFileSubUnit_s*>(node);
}

}  // namespace detip::native::app::support
