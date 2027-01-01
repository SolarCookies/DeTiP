#pragma once

// game_profile, native: the game profile's structures (stage 1 game/game_profile.cpp). Same field order as the guest;
// every guest address is a Ptr, so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The game
// profile includes this header, and so does game/ui/ui_game.cpp for meGameProfileSetMode (see game_profile.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::app {
struct appMainFileUnit_s;
struct appMainFileSubUnit_s;
struct appMainFileReservedDevice_s;
}  // namespace detip::native::app

namespace detip::native::fs {
struct fsGameEnumInst_s;
}  // namespace detip::native::fs

namespace detip::native::game {

// gameProfileMode_e, the retail ids (the beta's with a confirmation inserted at 12, so from there one past the beta's).
inline constexpr int32_t kGameProfileInactive = 0;
inline constexpr int32_t kGameProfileActive = 1;
inline constexpr int32_t kGameProfileReadWhatFilesExist = 2;
inline constexpr int32_t kGameProfileReadWarnSelectStorage = 3;
inline constexpr int32_t kGameProfileReadSelectStorage = 4;
inline constexpr int32_t kGameProfileReadGetFileList = 5;
inline constexpr int32_t kGameProfileWriteConfirmation = 6;
inline constexpr int32_t kGameProfileWriteOverwriteConfirmation = 7;
inline constexpr int32_t kGameProfileWriteSelectStorage = 8;
inline constexpr int32_t kGameProfileWriteCreateFile = 9;
inline constexpr int32_t kGameProfileWriteWarnWrongStorage = 10;
inline constexpr int32_t kGameProfileWriteGetFileList = 11;
inline constexpr int32_t kGameProfileReadConfirmLoad = 12;  // proposed: retail only, its answer goes to meGameProfileSelectionDone
inline constexpr int32_t kGameProfileLoadFile = 13;
inline constexpr int32_t kGameProfileFinished = 14;

// gameProfileWorkspace_s (g_gameProfileWorkspace, 0x83A5A820; gameProfileInit). The retail build adds two words past
// the beta's.
struct gameProfileWorkspace_s {
  int32_t mode;                                        // +0x00 kGameProfile*
  uint32_t signedIn;                                   // +0x04
  uint32_t allowSave;                                  // +0x08
  uint32_t forceGuide;                                 // +0x0C
  Ptr<fs::fsGameEnumInst_s> fileEnum;                  // +0x10 the device's saves being enumerated
  Ptr<app::appMainFileUnit_s> contentUnit;             // +0x14 the save being created or loaded
  Ptr<app::appMainFileSubUnit_s> fileUnit;             // +0x18 its file
  uint32_t loadIndex;                                  // +0x1C the save of the list to load
  ds::dsList2_s list;                                  // +0x20 the player's saves (platform::ContentData_s each)
  uint8_t unknown_34[0x14];                            // +0x34 a load unit
  uint32_t isAvailableForSave;                         // +0x48
  uint32_t buttonMenu;                                 // +0x4C the open popup's scene, -1 for none
  uint32_t pip;                                        // +0x50 its buttons, -1 for none
  uint32_t saveMessage;                                // +0x54 the saving scene's handle, -1 for none
  Ptr<app::appMainFileReservedDevice_s> reservedDevice;  // +0x58 the device a failed load holds on to
  uint32_t comboHeld;                                  // +0x5C the buttons 0xD104 were held when the profile started:
                                                       //       a load asks first and keeps the digital objects out
};

// A player of the profile online stats (g_gameProfileOnlineStats, 0x83A5A79C): which of its two live support requests
// is in play (1 the stats read, 2 the stats write, 0 none) and the two requests (live::liveSupportRequest_s, whose +0x14
// is its state). Word for word as app_scene_pending.h has them.
struct gameProfileOnlineStatsPlayer_s {
  uint8_t unknown_00[0x14];
  int32_t state;  // +0x14
};

struct gameProfileOnlineStats_s {
  int32_t inPlay;                                   // +0x00
  Ptr<gameProfileOnlineStatsPlayer_s> players[2];   // +0x04
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(gameProfileWorkspace_s, list) == 0x20 && offsetof(gameProfileWorkspace_s, isAvailableForSave) == 0x48 && sizeof(gameProfileWorkspace_s) == 0x60);
static_assert(sizeof(gameProfileOnlineStats_s) == 12);
#endif

}  // namespace detip::native::game
