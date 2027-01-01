#pragma once

// vision_thread, native: the Xbox Live Vision camera's thread (slot 3) and its mail. The camera and its card reader are
// not native, so the thread only services the photo requests the camera tool and the photo pages send it (their JPEG
// writes and reads) and drops the rest of its mail (docs/native_threading.md 4.6 and 11.2, docs/native_photos.md).

namespace detip::native::vision {

// visionThreadCheckPostbox() (sub_82655380): the vision thread's mail taken until none is left and the photo request
// it left serviced, run by the thread each time its mailbox wakes it (debug hook 23), or in its turns in a recorded or
// replayed run (game/replay/replay_lockstep.h).
void visionThreadCheckPostbox();

}  // namespace detip::native::vision
