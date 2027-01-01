// fs_main, native: the file system's tick and abort.

#include <mutex>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/fs/fs.h"
#include "game/fs/fs_pending.h"
#include "game/replay/replay_lockstep.h"

namespace detip::native::fs {

namespace {

// The system flags' bit that holds a device change back while it is set.
constexpr uint32_t kSystemFlagsDeviceHold = 4;

}  // namespace

// fsTick(): every file object ticked (under the object lock), the stale device change dropped, then the asset
// system's tick. Retail drops fsGameTick and fsObjectListTick from it.
void fsTick() {
  // Native only: in a recorded or replayed run the file thread's queued opens and decompresses run here, in its turn
  // (game/replay/replay_lockstep.h), so the loads they finish land on the same frames every run.
  replay::replayLockstepRun(replay::LockstepWorker::kFile);
  fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
  {
    std::lock_guard<std::recursive_mutex> guard(workspace->lock);
    for (FSObject_s* object = workspace->head; object != nullptr;) {
      FSObject_s* const current = object;
      object = object->next;
      fsObjectTick(current);
    }
  }
  fsGameDeviceWorkspace_s* device = fsGameDeviceGetWorkspace();
  if (device->deviceChanged != 0) {
    const uint32_t flag = app::appMainGetSystemFlags() & kSystemFlagsDeviceHold;
    if (flag == 0) {
      device->deviceChanged = flag;
    }
  }
  asset::assetSectionTick();
}
DETIP_NATIVE(sub_82212E18, fsTick);

// fsAbort(): every stream flushed and every file handle closed, for a crash.
void fsAbort() {
  for (fsStream_s* stream = fsStreamGetList(); stream != nullptr; stream = stream->next) {
    fsFlushStream(stream, 1);
  }
  fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
  std::lock_guard<std::recursive_mutex> guard(workspace->lock);
  for (FSObject_s* object = workspace->head; object != nullptr; object = object->next) {
    fsCloseFileHandle(object);
  }
}
DETIP_NATIVE(sub_82212EB8, fsAbort);

}  // namespace detip::native::fs
