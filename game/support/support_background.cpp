// support_background, native: the scene's background instances.

#include "core/native.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"

namespace detip::native::support {

// supportBackgroundGetFirstBackgroundInst(scene): the scene's first background instance (its list link at +1644 is
// 2400 bytes into it), null without one.
avatar::avatarInst_s* supportBackgroundGetFirstBackgroundInst(const app::appScene_s* scene) {
  return app::appSceneGetFirstBackground(scene);
}
DETIP_NATIVE(sub_8228A9F0, supportBackgroundGetFirstBackgroundInst);

}  // namespace detip::native::support
