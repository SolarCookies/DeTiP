// game_thread_mail, native (stage 1 game/game_session.cpp): the mail other threads send the game thread.

#include <atomic>
#include <cstdint>

#include "core/native.h"
#include "game/game/game.h"
#include "game/imap/imap.h"
#include "game/imap/imap_types.h"
#include "game/rendermanager/rendermanager.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/thread/thread.h"
#include "game/vision/vision.h"

namespace detip::native::game {

namespace {

// The messages (threadMsgId_e) the game thread takes: the imap thread stopped, the render thread stopped, a render job
// finished with its results (13), the vision camera's thread stopped (20), and a photo written or read by the vision
// thread (24 and 26), told to the request's callback. The guest's others come from a camera that reads frames (21 and
// 22: a card read to check, a card's outline), which natively never happens (platform_camera.h).
constexpr uint32_t kMsgImapStopped = 8;
constexpr uint32_t kMsgRenderSync = 11;
constexpr uint32_t kMsgVisionStopped = 20;
constexpr uint32_t kMsgPhotoWritten = 24;
constexpr uint32_t kMsgPhotoRead = 26;

}  // namespace

// gameThreadMsgPinataCheckPostbox(): every mail waiting for the game thread taken: the flags set that its waits on the
// imap thread and the render thread watch.
void gameThreadMsgPinataCheckPostbox() {
  for (const thread::threadMsg_s* mail = thread::threadMsgGetNextMail(); mail != nullptr; mail = thread::threadMsgGetNextMail()) {
    switch (thread::threadMsgGetId(mail)) {
      case kMsgImapStopped:
        imap::imapSystemGetWorkspace()->threadStopped = 1;
        break;
      case kMsgRenderSync:
        rendermanager::rendermanagerGetSyncFlags()->synced = 1;
        break;
      case kMsgVisionStopped:
        support::visionGetWorkspace()->stopped.store(1, std::memory_order_release);
        break;
      case rendermanager::kMsgJobFinished: {
        const auto* const done = static_cast<const rendermanager::rendermanagerJobFinishedMsg_s*>(thread::threadMsgGetPayload(const_cast<thread::threadMsg_s*>(mail)));
        if (done->type == rendermanager::kJobScreenMask) {
          // The screen mask job keeps its records in its mask manager (slot 0, the only one the game uses).
          rendermanager::rendermanagerScreenMaskManager_s* const mask = done->maskManager;
          mask->busy[done->parity] = 0;
          mask->fenceWanted[done->parity] = done->fence;
          mask->resultA[done->parity] = done->resultA;
          mask->resultB[done->parity] = done->resultB;
        } else {
          rendermanager::rendermanagerOnJobFinished(done->manager, done->parity, done->type, done->slot, done->resultA, done->resultB);
        }
        break;
      }
      case kMsgPhotoWritten: {
        const auto* const written = static_cast<const support::supportPinataPhotoWrittenMsg_s*>(thread::threadMsgGetPayload(const_cast<thread::threadMsg_s*>(mail)));
        if (const support::supportPinataPhotoWrittenFunc done = written->done; done != nullptr) {
          done(written->photo, written->thumbnail);
        }
        break;
      }
      case kMsgPhotoRead: {
        const auto* const read = static_cast<const support::supportPinataPhotoReadMsg_s*>(thread::threadMsgGetPayload(const_cast<thread::threadMsg_s*>(mail)));
        if (const support::supportPinataPhotoWrittenFunc done = read->done; done != nullptr) {
          done(read->texture, nullptr);
        }
        break;
      }
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_824DAED8, gameThreadMsgPinataCheckPostbox);

}  // namespace detip::native::game
