#pragma once

// ui_xui_ingame_startmenu, native: the struct of StartMenu (scene 80, stage 1 ui_xui_ingame_startmenu.cpp), the pause
// menu of the start button. Offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// The menu's modes (meStartMenuMode_e): 1 idle, 2 to 4 a confirmation of quit, save and quit, save and continue, 5 and 6
// the save running, 7 off to the frontend, 8 closing.
inline constexpr uint32_t kStartMenuModeIdle = 1;
inline constexpr uint32_t kStartMenuModeConfirmQuit = 2;
inline constexpr uint32_t kStartMenuModeConfirmSaveAndQuit = 3;
inline constexpr uint32_t kStartMenuModeConfirmSaveAndContinue = 4;
inline constexpr uint32_t kStartMenuModeSavingToQuit = 5;
inline constexpr uint32_t kStartMenuModeSavingToContinue = 6;
inline constexpr uint32_t kStartMenuModeFrontend = 7;
inline constexpr uint32_t kStartMenuModeClose = 8;

// StartMenu (552 bytes): its buttons, check boxes and texts, whether input is ignored, its mode, the xui system's pause
// override count it holds, and the alert it waits on (-1 for none).
struct uiStartMenu_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle btnBack;              // +472 "button_Back"
  uiXuiHandle btnSaveAndContinue;   // +476
  uiXuiHandle btnSaveAndQuit;       // +480
  uiXuiHandle btnQuit;              // +484
  uiXuiHandle chkAdvControls;       // +488
  uiXuiHandle chkInvertX;           // +492
  uiXuiHandle chkInvertY;           // +496
  uiXuiHandle txtGamertag;          // +500
  uiXuiHandle txtRankData;          // +504
  uiXuiHandle txtCashData;          // +508
  uiXuiHandle txtValueData;         // +512
  uiXuiHandle txtDaysData;          // +516
  uiXuiHandle txtHoursData;         // +520
  uiXuiHandle txtMinutesData;       // +524
  uiXuiHandle txtDuration;          // +528
  uiXuiHandle imgGamerpiccy;        // +532
  int32_t ignoreInput;              // +536
  uint32_t mode;                    // +540
  uint32_t pauseOverrideCount;      // +544 the xui system's, given back on destroy
  uint32_t msgBox;                  // +548
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiStartMenu_s) == 552 && offsetof(uiStartMenu_s, ignoreInput) == 536 && offsetof(uiStartMenu_s, msgBox) == 548);
#endif

}  // namespace detip::native::ui
