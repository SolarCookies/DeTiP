// pinatabg_class, native: the pinata background class, a background with a diggable surface: its sizes and table, its
// draw, and its hit tests, which test the background's own model and the diggable surface and keep the nearer hit.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/background/background.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/hit/hit_types.h"
#include "game/obj/obj.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatabg/pinatabg_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::pinatabg {

namespace {

constexpr int32_t kDefIdPinataBg = 23;
constexpr uint32_t kSkipSurface = 8;  // the flag that leaves the diggable surface out of a sphere test

struct pinatabgClassTag_s {};

// The background's instance and parameter sizes, which the pinata background's part follows.
const obj::objSizeInfo_s& BackgroundSizes() {
  static const obj::objSizeInfo_s sizes = [] {
    obj::objSizeInfo_s info{};
    background::background_meGetSize(&info);
    return info;
  }();
  return sizes;
}

uint32_t InstancePartOffset() {
  return PartOffset<pinatabgInst_s>(BackgroundSizes().instance);
}

uint32_t ParamsPartOffset() {
  return PartOffset<pinatabgParams_s>(BackgroundSizes().parameters);
}

void Tick(avatar::avatarInst_s* avatar) {
  _pinatabgInstTick(avatar);
}

void TeamDataDestruct(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceTeamDataDestruct(avatar);
}

// The end moved to the nearer hit and its result copied out.
uint32_t TakeHit(ml::mlVec* end, const ml::mlVec& point, hit::HitResult_s* hit, const hit::HitResult_s* result) {
  *end = point;
  if (hit != result) {
    *hit = *result;
  }
  return 1;
}

}  // namespace

pinatabgInst_s* PinataBgOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinatabgInst_s*>(reinterpret_cast<uint8_t*>(avatar) + InstancePartOffset());
}

const pinatabgParams_s* PinataBgParamsOf(const obj::objParams_s* params) {
  return reinterpret_cast<const pinatabgParams_s*>(reinterpret_cast<const uint8_t*>(params) + ParamsPartOffset());
}

}  // namespace detip::native::pinatabg

namespace detip::native::avatar {

diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background) {
  return pinatabg::PinataBgOf(const_cast<avatarInst_s*>(background))->surface;
}

}  // namespace detip::native::avatar

namespace detip::native::diggablesurface {

// A background's diggable surface (pinatabgInst_s +3712), as the juice and the cursor code read it.
diggablesurfaceInst_s* pinatabgInstGetDiggableSurface(const avatar::avatarInst_s* background) {
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace detip::native::diggablesurface

namespace detip::native::pinatabg {

// pinatabg_meGetSize(sizeInfo): a pinata background's instance and parameter sizes (4192 and 1976 bytes on the
// guest).
void pinatabg_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = InstancePartOffset() + static_cast<uint32_t>(sizeof(pinatabgInst_s));
  sizeInfo->parameters = ParamsPartOffset() + static_cast<uint32_t>(sizeof(pinatabgParams_s));
}
DETIP_NATIVE(sub_825161E0, pinatabg_meGetSize);

// pinatabgClassFuncGet(): the pinata background's function table, built on the first call (the retail build inlines
// its init here): the background's with its own size, construct, destruct, messages, tick, draw and the juice's team
// data destructor.
obj::objFunc_s* pinatabgClassFuncGet() {
  using namespace entity::avatar_support;
  auto& table = ClassFuncs<pinatabgClassTag_s, pinatabgFunc_s>();
  return ClassFuncGet(table, [&table] {
    pinatabgFunc_s* funcs = table.funcs;
    background::backgroundClassFuncInit(funcs);
    funcs->objFunctions.getSize = pinatabg_meGetSize;
    funcs->objFunctions.constructor = ConstructSlot<_pinatabgInstConstruct>;
    funcs->objFunctions.destructor = DestructSlot<_pinatabgInstDestruct>;
    funcs->objFunctions.message = MessageSlot<_pinatabgMessageHandler>;
    funcs->tickX = Tick;
    funcs->draw = pinatabg_meDrawInst;
    funcs->teamDataDestruct = TeamDataDestruct;
  });
}
DETIP_NATIVE(sub_825161F8, pinatabgClassFuncGet);

// pinatabgClassFuncGetInstall(): the class's getter installed on native obj (the guest's class table has it from the
// start). App start up calls it before the first pinata background is made.
void pinatabgClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataBg, pinatabgClassFuncGet);
}

// pinatabg_meDrawInst(avatar, params): the background drawn with this thread's shadow fade flag set, then its diggable
// surface (the thread's draw state marked invalid after). Returns the avatar draw's result.
int32_t pinatabg_meDrawInst(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params) {
  scenegraph::scenegraphDrawGetWorkspace()->fadeShadowBufferContribution = 1;
  const int32_t drawn = avatar::meDrawInst(avatar, params);
  scenegraph::scenegraphDrawGetWorkspace()->fadeShadowBufferContribution = 0;
  diggablesurface::diggablesurfaceInst_s* surface = PinataBgOf(avatar)->surface;
  if (surface != nullptr) {
    diggablesurface::diggableSurfaceDraw(surface, avatar, scene::sceneObjDrawParamsGetPass(params), 0, params->device.get(), scene::sceneObjDrawParamsGetView(params));
    scenegraph::scenegraphDrawGetWorkspace()->isStateValid = 0;
  }
  return drawn;
}
DETIP_NATIVE(sub_825162A0, pinatabg_meDrawInst);

// pinatabgClassHitTestMovingPoint(background, from, to, mask, ignoreMask, result): a segment tested against the
// background's model and its diggable surface; the end moved to the nearer hit point and that hit copied out. 1 on a
// hit. Without a surface it is the model test alone.
uint32_t pinatabgClassHitTestMovingPoint(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result) {
  diggablesurface::diggablesurfaceInst_s* surface = PinataBgOf(background)->surface;
  if (surface == nullptr) {
    return static_cast<uint32_t>(avatar::_avatarHitTestMovingPoint(background, from, to, mask, ignoreMask, result));
  }
  ml::mlVec modelEnd = *to;
  ml::mlVec surfaceEnd = *to;
  hit::HitResult_s modelResult{};
  hit::HitResult_s surfaceResult{};
  const int32_t modelHit = avatar::_avatarHitTestMovingPoint(background, from, &modelEnd, mask, ignoreMask, &modelResult);
  const int32_t surfaceHit = diggablesurface::diggablesurfaceHitsTestMovingPoint(surface, from, &surfaceEnd, mask, ignoreMask, &surfaceResult);
  if (modelHit != 0) {
    if (surfaceHit != 0 && DistanceSq(*from, surfaceResult.point) < DistanceSq(*from, modelResult.point)) {
      return TakeHit(to, surfaceResult.point, result, &surfaceResult);
    }
    return TakeHit(to, modelResult.point, result, &modelResult);
  }
  if (surfaceHit != 0) {
    return TakeHit(to, surfaceResult.point, result, &surfaceResult);
  }
  return 0;
}
DETIP_NATIVE(sub_82516348, pinatabgClassHitTestMovingPoint);

// pinatabgClassHitTestMovingSphere(background, from, to, radius, mask, ignoreMask, result): as the point test for a
// sphere: the model is only tested when the segment leaves the surface's area, the surface only without flag 8, and
// the nearer of the two clipped ends wins. 1 on a hit.
uint32_t pinatabgClassHitTestMovingSphere(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, float radius, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result) {
  diggablesurface::diggablesurfaceInst_s* surface = PinataBgOf(background)->surface;
  if (surface == nullptr) {
    return static_cast<uint32_t>(avatar::_avatarHitTestMovingSphere(background, from, to, radius, mask, ignoreMask, result));
  }
  ml::mlVec modelEnd = *to;
  ml::mlVec surfaceEnd = *to;
  hit::HitResult_s modelResult{};
  hit::HitResult_s surfaceResult{};
  int32_t modelHit = 0;
  int32_t surfaceHit = 0;
  if (diggablesurface::diggablesurfaceInstGetPositionIsWithin(surface, from) == 0 || diggablesurface::diggablesurfaceInstGetPositionIsWithin(surface, &modelEnd) == 0) {
    modelHit = avatar::_avatarHitTestMovingSphere(background, from, &modelEnd, radius, mask, ignoreMask, &modelResult);
  }
  if ((ignoreMask & kSkipSurface) == 0) {
    surfaceHit = diggablesurface::diggablesurfaceHitsTestMovingSphere(surface, from, &surfaceEnd, radius, mask, ignoreMask, &surfaceResult);
  }
  // The sphere tests clip the ends; the nearer clipped end wins.
  if (modelHit != 0) {
    if (surfaceHit != 0 && DistanceSq(*from, surfaceEnd) < DistanceSq(*from, modelEnd)) {
      return TakeHit(to, surfaceEnd, result, &surfaceResult);
    }
    return TakeHit(to, modelEnd, result, &modelResult);
  }
  if (surfaceHit != 0) {
    return TakeHit(to, surfaceEnd, result, &surfaceResult);
  }
  return 0;
}
DETIP_NATIVE(sub_82516590, pinatabgClassHitTestMovingSphere);

}  // namespace detip::native::pinatabg
