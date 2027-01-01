// video_access, native: the video workspace's fields as other modules read them inline, under the names their pending
// headers declare.

#include "game/video/video.h"
#include "game/video/video_types.h"

namespace detip::native::video {

// Whether the display is wide (0x83A561F0).
int32_t videoMainIsWideScreen() {
  return videoMainGetWorkspace()->wideScreen;
}

}  // namespace detip::native::video

namespace detip::native::ui {

// The title safe area the couch camera fits two players in (the block at 0x83A561A0, its +32 and +36).
float uiSafeAreaGetWidth() {
  return video::videoMainGetWorkspace()->safeArea.farY;
}

float uiSafeAreaGetHeight() {
  return video::videoMainGetWorkspace()->safeArea.farX;
}

// The safe area's right edge as the credits place their couch panel by (the block's +64). The guest's horizontal sizes
// come from the params' height (video_safearea.cpp), so the field named for the bottom is the right edge here.
float uiSafeAreaGetRight() {
  return video::videoMainGetWorkspace()->safeArea.outerBottom;
}

// The bar at the bottom of the safe area that the couch camera keeps two players above (the float at 0x83E9CDFC).
// Nothing in retail ever writes it, so it is always 0.
float uiSafeAreaGetBar() {
  return 0.0f;
}

}  // namespace detip::native::ui
