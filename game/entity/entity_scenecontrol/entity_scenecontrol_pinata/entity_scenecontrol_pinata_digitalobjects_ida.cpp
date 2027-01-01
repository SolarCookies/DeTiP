// entity_scenecontrol_pinata_digitalobjects_ida, native: the digital objects controller's mode change. Retail
// 0x823C6470, never decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects.cpp, so
// converted straight from the IDB.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects_ida.h"

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/app/app_types.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The countdowns: five minutes between checks (0x821614D4) and a minute for a running check (0x821611C0).
constexpr float kCheckInterval = std::bit_cast<float>(0x43960000u);  // 300
constexpr float kCheckTimeout = std::bit_cast<float>(0x42700000u);   // 60

// The console's log on mode, and the log level and text of a retrieve, and the most gifts a retrieve asks for.
constexpr int32_t kConsoleLogOn = 2;
constexpr uint32_t kLogRetrieve = 103;
constexpr const char* kRetrieving = "Attempting to retrieve gifts";  // 0x82113140
constexpr uint32_t kRetrieveMost = 10;

}  // namespace

// meEntitySceneControlPinataDigitalObjectsSetMode(inst, mode): nothing when the mode is the one it has. Signed out:
// the next check in five minutes. Signed in: the digital objects logged on, when they are inactive (given up at once
// when the console stays inactive). Waiting: the next check in five minutes, and an autosave when a retrieve on commit
// asked for one. Checking: the check pending and the retrieve on commit flags cleared, a minute for the check, and
// the gifts asked of the Live service for the ui's user.
void meEntitySceneControlPinataDigitalObjectsSetMode(entitySceneControlPinataDigitalObjectsInst_s* inst, int32_t mode) {
  if (inst->mode == mode) {
    return;
  }
  inst->mode = mode;
  switch (mode) {
    case kDigitalObjectsModeSignedOut:
      inst->countdown = kCheckInterval;
      return;
    case kDigitalObjectsModeSignedIn: {
      app::appMainDigitalObjectsWorkspace_s* workspace = app::appMainDigitalObjectsGetWorkspace();
      if (workspace->mode != app::kDigitalObjectsModeInactive) {
        return;
      }
      app::xenontvConsole_s* console = workspace->console;
      workspace->mode = app::kDigitalObjectsModeLoggingOn;
      console->userIndex = ui::uiSystemInstGetUserIndex();
      xenontv::meXenontvConsoleSetMode(console, kConsoleLogOn);
      if (console->mode == app::kConsoleModeInactive) {
        app::meAppMainDigitalObjectsSetMode(app::kDigitalObjectsModeInactive);
      }
      return;
    }
    case kDigitalObjectsModeWaiting: {
      inst->countdown = kCheckInterval;
      int32_t* retrieveOnCommit = game::gameDigitalObjectsGetRetrieveOnCommit();
      if (*retrieveOnCommit != 0) {
        support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 0);
        *retrieveOnCommit = 0;
      }
      return;
    }
    case kDigitalObjectsModeChecking: {
      *game::gameDigitalObjectsGetRunning() = 0;
      inst->countdown = kCheckTimeout;
      *game::gameDigitalObjectsGetRetrieveOnCommit() = 0;
      const uint32_t user = ui::uiSystemInstGetUserIndex();
      xenontv::xenontvConsoleSendToLog(app::appMainDigitalObjectsGetWorkspace()->console, kLogRetrieve, kRetrieving);
      platform::online::PinataServiceRetrieveForUser(user, kRetrieveMost, 0);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_823C6470, meEntitySceneControlPinataDigitalObjectsSetMode);

}  // namespace detip::native::entity::scenecontrol
