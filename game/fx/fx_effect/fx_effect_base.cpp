// fx_effect_base, native: effectBase, what every effect is: its place in one of the scene's effect lists, its bounding
// sphere and its visibility test.
//
// The file system functions stage 1 keeps in this file (fsWriteFile and its neighbours) are fs's and drive the
// console's overlapped file IO; they are not native.

#include "game/cam/cam.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "ml/ml_isect.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr float kDefaultRadius = 16.0f;         // 0x8200843C
constexpr float kDefaultDrawDistance = 500.0f;  // 0x82161768

}  // namespace

// The empty function (nullsub_1, 0x8249E9D0) many effect classes put in a draw set up, draw or message slot. A native
// slot has its own signature, so these two stand for it.
void effectNullDraw([[maybe_unused]] effectBase* effect, [[maybe_unused]] gpu::D3DDevice* device) {}

void effectNullMessage([[maybe_unused]] effectBase* effect, [[maybe_unused]] const obj::objMsg_s* msg) {}

// effectBase's vtable (0x821199D4): its tick, draw set up and draw are pure virtual (_purecall), null here.
const effectFuncs_s* effectBaseGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectBase__vector_deleting_dtor>, nullptr, nullptr, nullptr, effectNullMessage});
  return table;
}

// effectBase::effectBase(this, scene, list): no position, a 16 unit sphere seen to 500 units, visible, and linked at
// the front of the scene's effect list. Returns this.
effectBase* effectBase__effectBase(effectBase* self, app::appScene_s* scene, uint32_t list) {
  self->list = list;
  self->scene = scene;
  self->vtable = effectBaseGetFuncs();
  self->pos = {};
  self->visible = 1;
  self->flags = 0;
  self->radius = kDefaultRadius;
  self->drawDistance = kDefaultDrawDistance;
  effectNode_s* head = app::appSceneGetEffectLists(scene) + self->list;
  self->node.prev = nullptr;
  self->node.next = nullptr;
  effectNode_s* first = head->next;
  head->next = &self->node;
  self->node.prev = head;
  self->node.next = first;
  if (first != nullptr) {
    first->prev = &self->node;
  }
  return self;
}
DETIP_NATIVE(sub_82214660, effectBase__effectBase);

// sceneEffectPrepareVisibility(effect): whether the effect draws this frame: never when hidden; else its sphere in
// the main camera's frustum (unless it skips that test) and within its draw distance of the camera (unless it skips
// that). The original reads the viewed camera without testing it; there is always one while effects draw.
void sceneEffectPrepareVisibility(effectBase* self) {
  if ((self->flags & kEffectHidden) != 0) {
    return;
  }
  self->visible = 1;
  if ((self->flags & kEffectAlwaysInFrustum) == 0) {
    cam::camMainWorkspace_s* workspace = cam::camMainGetWorkspace();
    cam::camVirt_s* camera = workspace->virtCam;
    self->visible = ml::mlSphereInFrustum(&workspace->clipFrustum, &self->pos, self->radius, &camera->planeIdx) ? 1u : 0u;
  }
  if (self->visible == 0 || (self->flags & kEffectAnyDistance) != 0) {
    return;
  }
  ml::mlVec eye;
  cam::camMainGetPos(&eye);
  const float reach = self->drawDistance;
  const float distanceSquared = DistanceSq(self->pos, eye);
  self->visible = distanceSquared < reach * reach ? 1u : 0u;
}
DETIP_NATIVE(sub_822146F0, sceneEffectPrepareVisibility);

// effectBase::`vector deleting destructor'(this, flags): the effect unlinked, and freed when bit 0 of flags asks.
// Returns this.
effectBase* effectBase__vector_deleting_dtor(effectBase* self, uint32_t flags) {
  DestructEffectBase(self);
  if ((flags & kDeleteFree) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82218880, effectBase__vector_deleting_dtor);

}  // namespace detip::native::fx
