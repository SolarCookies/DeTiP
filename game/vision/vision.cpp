// vision, native: see vision.h.

#include "game/vision/vision.h"

#include <atomic>
#include <cstdint>

#include "core/native.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"
#include "game/thread/thread.h"

namespace detip::native::support {

visionWorkspace_s* visionGetWorkspace() {
  static visionWorkspace_s workspace{};
  return &workspace;
}

int32_t visionWorkspaceGetSetUp(const visionWorkspace_s* vision) {
  return vision->setUp.load(std::memory_order_acquire);
}

}  // namespace detip::native::support

namespace detip::native::vision {

// visionTickPreDraw(): once the vision global is set up, the camera ticked and its scene with it while the player the
// cards are for (the tutorial player in the tutorial or just for fun, else the local player) has permissions (+28),
// else the scene closed; then, under the frame buffers' lock, each frame the feed drew (its busy count) let go once its
// draw's fence passed. Natively draws hold nothing past their recording, so a draw's fence has always passed.
void visionTickPreDraw() {
  support::visionWorkspace_s* vision = support::visionGetWorkspace();
  if (support::visionWorkspaceGetSetUp(vision) == 0) {
    return;
  }
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr && player->permissions != 0) {
    support::visionCameraTick(vision, &vision->camera);
    support::visionTickScene(&vision->camera);
  } else {
    support::visionCloseScene(&vision->camera);
  }
  support::visionFrameBuffers_s* buffers = &vision->frameBuffers;
  thread::threadSpinLockLock(&buffers->lock);
  for (support::visionFrameBuffer_s& buffer : buffers->buffers) {
    thread::threadSpinLockLock(&buffer.lock);
    if (buffer.busy > 0) {
      --buffer.busy;
    }
    thread::threadSpinLockUnlock(&buffer.lock);
  }
  thread::threadSpinLockUnlock(&buffers->lock);
}
DETIP_NATIVE(sub_82654480, visionTickPreDraw);

}  // namespace detip::native::vision
