// vision_thread, native: the Xbox Live Vision camera's thread and its mail.

#include "game/vision/vision_thread.h"

#include <atomic>
#include <cstdint>

#include "core/native.h"
#include "game/db/db.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata/support_pinata_label_netsync_ida.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/thread/thread.h"
#include "game/vision/vision.h"
#include "platform/platform_camera.h"

namespace detip::native::vision {

namespace {

// The vision thread's mail (threadMsgId_e): the camera started (the game's set up done, 0x12) and stopped (0x13), and a
// photo to write or read for the save thread's callers. The thread tells the game thread it stopped with 0x14.
constexpr uint32_t kMsgCameraStart = 0x12;
constexpr uint32_t kMsgCameraStop = 0x13;
constexpr uint32_t kMsgCameraStopped = 0x14;
constexpr uint32_t kMsgPhotoWrite = 0x17;
constexpr uint32_t kMsgPhotoRead = 0x19;
constexpr uint32_t kGameThread = 0;

// Whether the card reader's loop runs: from the start mail until it sees the stop. Only the vision thread reads it.
bool g_readerRunning = false;

// A write's request filled from its five words: the slots its buffers go to, the texture, the thumbnail's size and the
// callback; the buffers cleared.
void TakePhotoWrite(const support::supportPinataPhotoRequestMsg_s& mail, support::supportPinataPhotoRequest_s* request) {
  request->writeSlots = reinterpret_cast<support::supportPinataPhotoWriteSlots_s*>(mail.out.get());
  request->writeTexture = mail.header;
  request->thumbnailWidth = mail.a;
  request->thumbnailHeight = mail.b;
  request->writeDone = mail.done;
  request->writtenPhoto = nullptr;
  request->writtenThumbnail = nullptr;
  request->request = support::kPhotoRequestWrite;
}

// A read's request filled from its five words, which carry the JPEG's data and size where a write's carry its slots
// and texture (the callers cast them so): the data, its size, the texture's size and the callback; no texture yet.
void TakePhotoRead(const support::supportPinataPhotoRequestMsg_s& mail, support::supportPinataPhotoRequest_s* request) {
  request->readData = reinterpret_cast<const void*>(mail.out.get());
  request->readSize = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mail.header.get()));
  request->readWidth = mail.a;
  request->readHeight = mail.b;
  request->readDone = mail.done;
  request->readTexture = nullptr;
  request->request = support::kPhotoRequestRead;
}

// The end of the card reader's loop once the stop mail came: under the buffers' lock each frame buffer's texture
// released, the camera library shut down, the vision scene closed and the game thread told (0x14).
void StopCamera(support::visionWorkspace_s* vision) {
  support::visionFrameBuffers_s* buffers = &vision->frameBuffers;
  thread::threadSpinLockLock(&buffers->lock);
  for (support::visionFrameBuffer_s& buffer : buffers->buffers) {
    thread::threadSpinLockLock(&buffer.lock);
    if (buffer.texture != nullptr) {
      db::dbTextureReleaseDbTexture(buffer.texture.get());
      buffer.texture = nullptr;
    }
    thread::threadSpinLockUnlock(&buffer.lock);
  }
  thread::threadSpinLockUnlock(&buffers->lock);
  platform::camera::Shutdown();
  support::visionCloseScene(&vision->camera);
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgCameraStopped, kGameThread, &msg);
  thread::threadMsgSend(msg);
}

}  // namespace

// visionThreadCheckPostbox(): the vision thread's mail taken until none is left: the camera's start runs VisionGlobal and
// marks the global set up, its stop clears that and asks the reader's loop to end, and a photo request is kept for
// servicing (a second in the same mail replaces the first; the camera and the upload never send two at once). Once
// started, the card reader's loop (visionCardReaderThread, 0x82655250) takes a pass: it ends the camera when asked to,
// else steps the card reader once. Then the photo request is serviced (supportPinataPhoto_meServiceRequest).
//
// On the console the start mail enters the card reader's loop for good on this thread: each pass steps the card reader,
// services the photo request and takes this mail, sleeping 10 ms when the reader had nothing to do. Natively the thread
// runs a pass each time its mailbox wakes it, or each turn in a recorded or replayed run (replay_lockstep.h). This
// happens on every console, camera or not; with no camera (platform_camera.h) the reader never finds a frame, so a pass
// only counts the frame, and a photo request is serviced when the loop would next have reached it.
void visionThreadCheckPostbox() {
  support::visionWorkspace_s* const vision = support::visionGetWorkspace();
  support::supportPinataPhotoRequest_s* const request = support::supportPinataPhotoGetRequest();
  bool started = false;
  for (thread::threadMsg_s* mail = thread::threadMsgGetNextMail(); mail != nullptr; mail = thread::threadMsgGetNextMail()) {
    const auto& words = *static_cast<const support::supportPinataPhotoRequestMsg_s*>(thread::threadMsgGetPayload(mail));
    switch (thread::threadMsgGetId(mail)) {
      case kMsgCameraStart:
        support::VisionGlobal(vision);
        started = true;
        vision->setUp.store(1, std::memory_order_release);
        break;
      case kMsgCameraStop:
        vision->setUp.store(0, std::memory_order_release);
        vision->stopRequested.store(1, std::memory_order_release);
        break;
      case kMsgPhotoWrite:
        TakePhotoWrite(words, request);
        break;
      case kMsgPhotoRead:
        TakePhotoRead(words, request);
        break;
      default:
        break;
    }
  }
  if (started) {
    vision->stopRequested.store(0, std::memory_order_release);
    vision->stopped.store(0, std::memory_order_release);
    g_readerRunning = true;
  }
  if (g_readerRunning) {
    if (vision->stopRequested.load(std::memory_order_acquire) != 0) {
      StopCamera(vision);
      g_readerRunning = false;
    } else {
      support::visionCardReaderStep(vision);
    }
  }
  support::supportPinataPhoto_meServiceRequest();
}
DETIP_NATIVE(sub_82655380, visionThreadCheckPostbox);

}  // namespace detip::native::vision
