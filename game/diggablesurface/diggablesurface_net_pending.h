#pragma once

// diggablesurface_net, native: what the surface's net file calls that diggablesurface_pending.h and the headers it can
// include do not declare. Declared only, with the guest symbol each stands for; the signatures repeat other pending
// headers word for word.

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::avatar {

struct avatarInst_s;

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar
