// fx_effect_main, native: the effect manager (only the kill is decompiled so far).

#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/obj/obj.h"
#include "core/native.h"

namespace detip::native::fx {

// effectMainKillEffect(effect): the effect sent a kill message (through its sendMsg slot).
void effectMainKillEffect(effectBase* self) {
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgKill);
  self->vtable->sendMsg(self, &msg);
}
DETIP_NATIVE(sub_822172E0, effectMainKillEffect);

}  // namespace detip::native::fx
