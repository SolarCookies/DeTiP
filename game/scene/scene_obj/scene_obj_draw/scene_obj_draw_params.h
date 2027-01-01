#pragma once

// What an object is drawn with (docs/re/frame.md 5, Draw context): the record the scene's passes fill and hand to each
// object's draw. Its view is the render state captured for the job that draws it (rendermanagerGlobalState_s) and its
// light the thread state captured of the object (avatar::avatarThreadState_s), both null outside a render job. The
// other modules read both through the accessors they declare (scene_obj_draw_params.cpp defines them).

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::scene {

struct sceneObjDrawView_s;   // rendermanager::rendermanagerGlobalState_s
struct sceneObjDrawLight_s;  // avatar::avatarThreadState_s

struct sceneObjDrawParams_s {
  uint32_t view;                        // +0x00 the view's index
  uint32_t pass;                        // +0x04 the pass mask: 1 opaque, 2 transparent, 4 mask occluder, 8 pre pass
  int32_t mode;                         // +0x08 2 in the shadow passes, else 0
  Ptr<gpu::D3DDevice> device;           // +0x0C
  Ptr<const sceneObjDrawView_s> state;  // +0x10
  Ptr<const sceneObjDrawLight_s> light; // +0x14
};

// The pass masks.
inline constexpr uint32_t kDrawPassOpaque = 1;
inline constexpr uint32_t kDrawPassTransparent = 2;

}  // namespace detip::native::scene
