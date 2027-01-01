// fx_effect_perturbationemitter, native: a perturbation from a particle emitter (its tick, pass set up and draw). The
// set up hands the device to effectPerturbation::generalSetup; the particles draw through
// fxNextGenParticleDrawPerturbation (fx_effect_perturbation_draw.cpp).

#include "game/cam/cam.h"
#include "game/fx/fx_effect/fx_effect_predraw.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "lib/intersect/intersect.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

void PreDrawSetupSlot(effectBase* effect, gpu::D3DDevice* device) {
  effectPerturbationEmitter__preDrawSetup(EffectAs<effectPerturbationEmitter>(effect), device);
}

}  // namespace

// effectPerturbationEmitter's vtable (0x82119A4C): effectBase's deleting destructor, an empty message slot.
const effectFuncs_s* effectPerturbationEmitterGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectBase__vector_deleting_dtor>, TickSlot<effectPerturbationEmitter__tick>, PreDrawSetupSlot, DrawSlot<effectPerturbationEmitter__draw>, effectNullMessage});
  return table;
}

// effectPerturbationEmitter::tick(this, dt): the ended word, which ends the effect when nonzero.
int32_t effectPerturbationEmitter__tick(effectPerturbationEmitter* self, [[maybe_unused]] float dt) {
  return static_cast<int32_t>(self->ended);
}
DETIP_NATIVE(sub_82218770, effectPerturbationEmitter__tick);

// effectPerturbationEmitter::draw(this, device): unless it has ended, its emitter drawn into the perturbation pass when
// the emitter's box is in the main camera's frustum, the emitter's off screen flag cleared first.
void effectPerturbationEmitter__draw(effectPerturbationEmitter* self) {
  if (self->ended != 0) {
    return;
  }
  fxNextGenEmitter_s* emitter = self->emitter;
  cam::camMainWorkspace_s* workspace = cam::camMainGetWorkspace();
  cam::camVirt_s* camera = workspace->virtCam;
  if (intersect::intrStaticFrustumAABBInexact(&workspace->clipFrustum, &emitter->boxMin, &emitter->boxMax, &camera->planeIdx) == 0) {
    return;
  }
  emitter->offscreen = 0;
  fxNextGenParticleDrawPerturbation(self->emitter);
}
DETIP_NATIVE(sub_82218780, effectPerturbationEmitter__draw);

// effectPerturbationEmitter::preDrawSetup(this, device): the perturbation pass set up with a 0 flag.
void effectPerturbationEmitter__preDrawSetup([[maybe_unused]] effectPerturbationEmitter* self, gpu::D3DDevice* device) {
  effectPerturbation__generalSetup(0, device);
}
DETIP_NATIVE(sub_82218778, effectPerturbationEmitter__preDrawSetup);

}  // namespace detip::native::fx
