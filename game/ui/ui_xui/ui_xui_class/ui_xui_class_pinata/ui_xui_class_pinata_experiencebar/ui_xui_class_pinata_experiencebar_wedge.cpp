// ui_xui_class_pinata_experiencebar_wedge, native: ExperienceBarWedge, a wedge of the experience bar: its particle
// flying from the alerts bar to the wedge, and its substates (filling, emptying, flashing).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_sfx.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "math/math_trig.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kNoSubstate = 5;
constexpr int32_t kSubstateFlying = 1;
constexpr int32_t kSubstateFilling = 2;
constexpr int32_t kSubstateEmptying = 3;
constexpr int32_t kSubstateFlashing = 4;
constexpr int32_t kPauseModePaused = 2;  // the pause workspace's mode while the guide is up

constexpr float kThreeQuarterPi = std::bit_cast<float>(0x4016CBE4u);       // 0x821613E8
constexpr float kFlightSpeed = std::bit_cast<float>(0x40555555u);          // 0x82161758: a flight lasts 0.3 seconds

// The meter's cue (0x8214ABB0), copied into a cleared 128 byte name as the original does.
constexpr char kCueExperience[] = "XACT_CUE_MENUTOOLS_EXPERIENCEMETER";
constexpr uint32_t kCueNameSize = 128;

// Whether nothing may show over the game: the guide is up, or the renderer holds the front buffer.
bool ScreenBlocked() {
  return app::appMainGetPauseMode() == kPauseModePaused || render::renderGetFrontBufferBusy() > 0;
}

// The wedge's visual played from `from` to `to`.
void PlayRange(const ExperienceBarWedge_s* self, const char16_t* from, const char16_t* to) {
  uiXuiControlPlayVisualRangeEx(self->impl.handle, from, nullptr, to, 1);
}

}  // namespace

// ExperienceBarWedge::DispatchMessageMap(this, msg): when a named frame is reached (message 15, which stage 1 reads as
// a timeline's end) a wedge in states 2 to 4 goes back to state 0. S_OK.
int32_t ExperienceBarWedge__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  ExperienceBarWedge_s* self = static_cast<ExperienceBarWedge_s*>(instance);
  if (msg->id == kXmNamedFrameStart) {
    const int32_t state = self->state;
    if (state >= kSubstateFilling && state <= kSubstateFlashing) {
      ExperienceBarWedge___MeSetSubstate(self, 0);
    }
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825BBC78, ExperienceBarWedge__DispatchMessageMap);

// ExperienceBarWedge::vector_deleting_dtor(this, flags): freed when bit 0 of flags is set. Returns this.
void* ExperienceBarWedge__vector_deleting_dtor(void* instance, uint32_t flags) {
  ExperienceBarWedge_s* self = static_cast<ExperienceBarWedge_s*>(instance);
  self->impl.vtable = &ExperienceBarWedgeGetFuncs()->impl;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BBCC0, ExperienceBarWedge__vector_deleting_dtor);

// The point of an element on the screen (name proposed: ExperienceBarWedge_meScreenPoint)(this, point, element, b,
// both): the element's position moved by half its width (and half its height with `both`), then taken through its
// parent's full transform into `point` (x and y).
void ExperienceBarWedge_meScreenPoint([[maybe_unused]] ExperienceBarWedge_s* self, ml::mlVec* point, const uiXuiHandle* element, [[maybe_unused]] uint32_t b, uint32_t both) {
  uiXuiHandle parent = 0;
  float width = 0.0f;
  float height = 0.0f;
  ml::mlMtx44 parentTransform = {};
  ml::mlMtx44 translation;
  ml::mlMtx44 product;
  uiXuiElementGetPosition(*element, point);
  uiXuiElementGetBounds(*element, &width, &height);
  point->x += width * 0.5f;
  if (both != 0) {
    point->y += height * 0.5f;
  }
  uiXuiElementGetParent(*element, &parent);
  CXuiControl__SetText(&parent, &parentTransform);
  d3dx::D3DXMatrixTranslation(&translation, point->x, point->y, 0.0f);
  d3dx::D3DXMatrixMultiply(&product, &translation, &parentTransform);
  point->x = product.m[3][0];
  point->y = product.m[3][1];
}
DETIP_NATIVE(sub_825BBF20, ExperienceBarWedge_meScreenPoint);

// ExperienceBarWedge::OnTick(this, seconds): the particle found on first use (its start point on the alerts bar's award
// subject line, raised by half the particle's height); a substate asked for while it could not show is applied; and
// while flying (substate 1, with alerts allowed) the particle moves from its start to the wedge over 0.3 seconds, then
// the wedge fills.
void ExperienceBarWedge__OnTick(ExperienceBarWedge_s* self, float seconds) {
  float width = 0.0f;
  float height = 0.0f;
  ml::mlVec point;
  if (uiXuiHandleIsValid(self->particle) == 0) {
    uiXuiHandle visual = 0;
    if (uiXuiControlGetVisual(self->impl.handle, &visual) < 0) {
      CXuiControl__AttachVisual(&self->impl.handle);
      uiXuiControlGetVisual(self->impl.handle, &visual);
    }
    uiXuiElementGetChildById(visual, u"particle", &self->particle);
    // Without the subject line the original reads its element's handle at guest address 0.
    const IngameAlertSubjectLine_s* subjectLine = XuiClassPinataGamerPic___MeGetAlertsBarField();
    const uiXuiHandle noElement = 0;
    const uiXuiHandle* lineElement = subjectLine != nullptr ? &subjectLine->base.scene.handle : &noElement;
    ExperienceBarWedge_meScreenPoint(self, &self->start, lineElement, 1, 0);
    uiXuiElementGetBounds(self->particle, &width, &height);
    self->start.y -= height * 0.5f;
  }
  const int32_t wanted = self->wantedSubstate;
  if (wanted != kNoSubstate && !ScreenBlocked()) {
    ExperienceBarWedge___MeSetSubstate(self, static_cast<uint32_t>(wanted));
    self->wantedSubstate = kNoSubstate;
  }
  if (self->state != kSubstateFlying) {
    return;
  }
  if (ScreenBlocked() || uiGameCanShowAlerts() == 0) {
    XuiElementSetShow(self->particle, 0);
    return;
  }
  XuiElementSetShow(self->particle, 1);
  const float elapsed = self->flightTime;
  self->flightTime = elapsed + seconds;
  const float scaled = elapsed * kFlightSpeed;
  const float t = std::min(scaled, 1.0f);
  ExperienceBarWedge_meScreenPoint(self, &self->end, &self->impl.handle, 1, 1);
  const float rest = 1.0f - t;
  point = self->end * t + self->start * rest;
  ExperienceBarWedge___MePlaceElementAtPoint(self, &point);
  if (t == 1.0f) {
    ExperienceBarWedge___MeSetSubstate(self, kSubstateFilling);
  }
}
DETIP_NATIVE(sub_825BBD10, ExperienceBarWedge__OnTick);

// ExperienceBarWedge::_MePlaceElementAtPoint(this, point): the particle placed at `point` in the wedge's space: moved
// back from its centre (a vector of half its diagonal at the angle the wedge's rotation gives, less three eighths of a
// turn), then taken through the inverse of the wedge's full transform.
void ExperienceBarWedge___MePlaceElementAtPoint(ExperienceBarWedge_s* self, const ml::mlVec* point) {
  float width = 0.0f;
  float height = 0.0f;
  ml::mlQuat rotation;
  float offset[2];
  ml::mlMtx44 transform = {};
  ml::mlMtx44 inverse;
  ml::mlMtx44 translation;
  ml::mlMtx44 product;
  uiXuiElementGetBounds(self->particle, &width, &height);
  uiXuiElementGetRotation(self->impl.handle, &rotation);
  const float angle = math::mlTrigACos(rotation.w);
  const float halfWidth = width * 0.5f;
  const float doubled = angle * 2.0f;
  const float squared = halfWidth * halfWidth;
  const float offsetAngle = doubled - kThreeQuarterPi;
  const float length = std::sqrt(squared * 2.0f);
  ml::mlVec2FromAngle(offset, offsetAngle, length);
  const float x = point->x + offset[0];
  const float y = point->y + offset[1];
  CXuiControl__SetText(&self->impl.handle, &transform);
  d3dx::D3DXMatrixInverse(&inverse, nullptr, &transform);
  d3dx::D3DXMatrixTranslation(&translation, x, y, 0.0f);
  d3dx::D3DXMatrixMultiply(&product, &translation, &inverse);
  ml::mlVec position{product.m[3][0], product.m[3][1], 0.0f};
  uiXuiElementSetPosition(self->particle, &position);
}
DETIP_NATIVE(sub_825BBFE0, ExperienceBarWedge___MePlaceElementAtPoint);

// ExperienceBarWedge::_MeSetSubstate(this, substate): the old substate left (the particle hidden, the fill or empty
// callback told it stopped, the flash callback called) and the new one entered: flying takes a point off the award
// subject line's pending points and starts the particle (or fills at once when they are spent), filling plays Fill with
// the meter sound, emptying and flashing play their ranges. While nothing may show the substate is only remembered.
void ExperienceBarWedge___MeSetSubstate(ExperienceBarWedge_s* self, uint32_t substate) {
  if (ScreenBlocked()) {
    self->wantedSubstate = static_cast<int32_t>(substate);
    return;
  }
  const int32_t old = self->state;
  switch (old) {
    case kSubstateFlying:
      XuiElementSetShow(self->particle, 0);
      break;
    case kSubstateFilling:
    case kSubstateEmptying:
      if (self->filled != nullptr) {
        self->filled(self->filledUser, old == kSubstateFilling ? 1u : 0u);
      }
      break;
    case kSubstateFlashing:
      // The original also leaves the new substate in r4 for the call.
      if (self->flashed != nullptr) {
        self->flashed(self->flashedUser);
      }
      break;
    default:
      break;
  }
  self->state = static_cast<int32_t>(substate);
  switch (static_cast<int32_t>(substate)) {
    case kSubstateFlying: {
      IngameAlertSubjectLine_s* subjectLine = XuiClassPinataGamerPic___MeGetAlertsBarField();
      if (subjectLine == nullptr) {
        return;
      }
      const uint32_t left = subjectLine->pending;
      if (left == 0) {
        ExperienceBarWedge___MeSetSubstate(self, kSubstateFilling);
        return;
      }
      const uint32_t total = subjectLine->awardPoints;
      subjectLine->pending = left - 1;
      const float totalF = static_cast<float>(total);
      const float remainingF = static_cast<float>(subjectLine->pending);
      subjectLine->awardScale = remainingF / totalF;
      XuiElementSetShow(self->particle, 1);
      ExperienceBarWedge___MePlaceElementAtPoint(self, &self->start);
      self->flightTime = 0.0f;
      return;
    }
    case kSubstateFilling: {
      char cue[kCueNameSize];
      std::memcpy(cue, kCueExperience, sizeof(kCueExperience));
      std::memset(cue + sizeof(kCueExperience), 0, kCueNameSize - sizeof(kCueExperience));
      PlayRange(self, u"Fill", u"FillEnd");
      app::appScene_s* scene = uiXuiSystemGetSceneWorkspace(uiSystemInstGetXuiSystem(), 0);
      const uint32_t token = audio::audioCueIdGetToken(cue);
      scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
      return;
    }
    case kSubstateEmptying:
      PlayRange(self, u"Empty", u"EmptyEnd");
      return;
    case kSubstateFlashing:
      PlayRange(self, u"Flash", u"FlashEnd");
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825BC0F0, ExperienceBarWedge___MeSetSubstate);

const uiXuiElementFuncs_s* ExperienceBarWedgeGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = ExperienceBarWedge__DispatchMessageMap;
    funcs->deletingDestructor = ExperienceBarWedge__vector_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
