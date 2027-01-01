// fs_game_device, native: the storage device saves go to: checking it is still there, and asking the player to pick
// one. Natively there is one device, the save folder (fs_pending.h); the selector is the guide's, which the app keeps.

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

constexpr uint32_t kForceShowUi = 512;  // XCONTENTFLAG_FORCE_SHOW_UI
constexpr uint32_t kErrorDeviceNotConnected = 1167;
constexpr uint32_t kGuideModeDeviceSelector = 4;

}  // namespace

// The chosen device and the device change (the guest's static at 0x83D28F04).
fsGameDeviceWorkspace_s* fsGameDeviceGetWorkspace() {
  static fsGameDeviceWorkspace_s* const workspace = static_cast<fsGameDeviceWorkspace_s*>(gl::glMemAllocCleared(sizeof(fsGameDeviceWorkspace_s)));
  return workspace;
}

// fsGameDeviceIsValidDeviceId(deviceId): 1 while the device is connected; a device that went away is forgotten (0).
int32_t fsGameDeviceIsValidDeviceId(uint32_t* deviceId) {
  const uint32_t device = *deviceId;
  if (device == 0) {
    return 0;
  }
  if (platform::SaveDeviceGetState(device, nullptr) == kErrorDeviceNotConnected) {
    *deviceId = 0;
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82212790, fsGameDeviceIsValidDeviceId);

// fsGameDeviceSelect(userIndex, forceUi, bytesRequired): the guide's device selector shown for the user (-1 for the
// signed in one), its choice going to the device workspace.
void fsGameDeviceSelect(int32_t userIndex, int32_t forceUi, uint32_t bytesRequired) {
  fsGameDeviceWorkspace_s* workspace = fsGameDeviceGetWorkspace();
  app::appMainGuideDeviceSelector_s* selector = app::appMainGetGuideDeviceSelector();
  workspace->deviceId = 0;
  workspace->deviceChanged = 1;
  selector->userIndex = userIndex;
  selector->flags = forceUi != 0 ? kForceShowUi : 0;
  selector->wanted = 1;
  selector->bytesRequired = static_cast<uint64_t>(bytesRequired);
  selector->result = &workspace->deviceId;
  gl::glMemClear1(&selector->overlapped, 0, sizeof(platform::AsyncResult_s));
  if (selector->userIndex == -1) {
    selector->userIndex = static_cast<int32_t>(ui::uiSystemInstGetUserIndex());
  }
  app::meAppMainGuideSetMode(kGuideModeDeviceSelector);
}
DETIP_NATIVE(sub_82212810, fsGameDeviceSelect);

}  // namespace detip::native::fs

namespace detip::native::app {

// appGetTitleId(): the storage device the saves go to (this workspace's deviceId, the guest's word at 0x83D28F04), which
// a save game's content data starts with (supportPinataSaveGameCreateContentData). The name is the one the callers
// were given; what the original reads there is the device, not the title id.
uint32_t appGetTitleId() {
  return fs::fsGameDeviceGetWorkspace()->deviceId;
}

}  // namespace detip::native::app
