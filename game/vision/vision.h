#pragma once

// vision, native: the Xbox Live Vision camera's global (VisionGlobal, the workspace at 0x83E9ABE8) as the rest of the
// game sees it. As on every console, the game's set up mails the camera thread to start, which sets the global up
// whether or not a camera is plugged in (vision_thread.h). A PC has no Vision camera (platform_camera.h), so the camera
// then waits as it does on a console without one: never active, its scene never opened (docs/native_vision.md).

#include <cstdint>

namespace detip::native::support {

struct visionWorkspace_s;

// The vision global's workspace, and whether it is set up (its +8, set once the camera thread ran VisionGlobal). Read
// inline on the guest.
visionWorkspace_s* visionGetWorkspace();
int32_t visionWorkspaceGetSetUp(const visionWorkspace_s* vision);

}  // namespace detip::native::support

namespace detip::native::vision {

// visionTickPreDraw() (sub_82654480): once the global is set up, the camera and its scene ticked (or the scene closed
// while the player has no permissions), and the frames the feed drew let go.
void visionTickPreDraw();

}  // namespace detip::native::vision
