// ui_xui_class_pinata_experiencebar_bead, native: ExperienceBarBead, a bead of the experience bar: its appear and pop
// animations and its place on the bar's circle.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"
#include "math/math_trig.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kStateAppearing = 1;
constexpr int32_t kStatePopping = 2;
constexpr int32_t kPauseModePaused = 2;  // the pause workspace's mode while the game is paused

}  // namespace

// The bead's centre x (name proposed: ExperienceBarBead::GetCentreX)(this). The original hands the float back in r3.
float ExperienceBarBead__GetCentreX(const ExperienceBarBead_s* self) {
  return self->centre.x;
}
DETIP_NATIVE(sub_825BBA28, ExperienceBarBead__GetCentreX);

// ExperienceBarBead::DispatchMessageMap(this, msg): when a named frame is reached (message 15, which stage 1 reads as a
// timeline's end) a bead that is appearing or popping goes back to state 0. S_OK.
int32_t ExperienceBarBead__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  ExperienceBarBead_s* self = static_cast<ExperienceBarBead_s*>(instance);
  if (msg->id == kXmNamedFrameStart) {
    const int32_t state = self->state;
    if (state > 0 && state <= kStatePopping) {
      ExperienceBarBead___MeSetSubstate(self, 0);
    }
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825BBA30, ExperienceBarBead__DispatchMessageMap);

// ExperienceBarBead::vector_deleting_dtor(this, flags): freed when bit 0 of flags is set. Returns this.
void* ExperienceBarBead__vector_deleting_dtor(void* instance, uint32_t flags) {
  ExperienceBarBead_s* self = static_cast<ExperienceBarBead_s*>(instance);
  self->impl.vtable = &ExperienceBarBeadGetFuncs()->impl;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BBA78, ExperienceBarBead__vector_deleting_dtor);

// ExperienceBarBead::_MeSetSubstate(this, state): while the game is paused or the front buffer is taken the state
// waits (pendingState). Otherwise the old state's end callback runs, and the new state plays its animation (Appear for
// 1, Pop for 2).
void ExperienceBarBead___MeSetSubstate(ExperienceBarBead_s* self, uint32_t state) {
  if (app::appMainGetPauseMode() == kPauseModePaused || render::renderGetFrontBufferBusy() > 0) {
    self->pendingState = static_cast<int32_t>(state);
    return;
  }
  const int32_t old = self->state;
  if (old == kStateAppearing) {
    if (self->appeared != nullptr) {
      self->appeared(self->appearedUser);
    }
  } else if (old == kStatePopping) {
    if (self->popped != nullptr) {
      self->popped(self->poppedUser);
    }
  }
  self->state = static_cast<int32_t>(state);
  if (static_cast<int32_t>(state) == kStateAppearing) {
    uiXuiControlPlayVisualRangeEx(self->impl.handle, u"Appear", nullptr, u"AppearEnd", 1);
  } else if (static_cast<int32_t>(state) == kStatePopping) {
    uiXuiControlPlayVisualRangeEx(self->impl.handle, u"Pop", nullptr, u"PopEnd", 1);
  }
}
DETIP_NATIVE(sub_825BBAC8, ExperienceBarBead___MeSetSubstate);

// ExperienceBarBead::SetPos(this): the bead placed on its circle at its angle (x = centre + radius sin, y = centre -
// radius cos) and turned by its own turn plus its angle.
void ExperienceBarBead__SetPos(ExperienceBarBead_s* self) {
  ml::mlQuat rotation;
  const float angle = self->angle;
  const float sine = math::mathSin(angle);
  const float cosine = math::mathCos(angle);
  const float radius = self->radius;
  ml::mlVec position{self->centre.x + radius * sine, self->centre.y - radius * cosine, 0.0f};
  uiXuiElementSetPosition(self->impl.handle, &position);
  const float roll = self->turn + self->angle;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, roll);
  uiXuiElementSetRotation(self->impl.handle, &rotation);
}
DETIP_NATIVE(sub_825BBBC0, ExperienceBarBead__SetPos);

const uiXuiElementFuncs_s* ExperienceBarBeadGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = ExperienceBarBead__DispatchMessageMap;
    funcs->deletingDestructor = ExperienceBarBead__vector_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
