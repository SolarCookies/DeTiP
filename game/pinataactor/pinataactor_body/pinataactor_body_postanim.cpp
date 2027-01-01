// pinataactor_body_postanim, native: the pinata body after the animation is built.

#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "core/native.h"

namespace detip::native::pinataactor {

// _pinataactorBodyPostAnimBuild(body): the actor body's own post anim build, nothing more.
void _pinataactorBodyPostAnimBuild(actor::actorBodyInst_s* body) {
  actor::_actorBodyPostAnimBuild(body);
}
DETIP_NATIVE(sub_825033D0, _pinataactorBodyPostAnimBuild);

}  // namespace detip::native::pinataactor
