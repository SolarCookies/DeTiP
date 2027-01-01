// scene_pinata_target_land, native: land circle targets, the spots a flying pinata lands on: a position and a radius
// in the target page list, registered in a group.

#include "game/scene/scene_pinata_target.h"

#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// A land circle's target type and its size word (the land mode).
constexpr int32_t kTypeLand = 1;
constexpr int32_t kLandModeCircle = 2;

}  // namespace

// scenePinataTargetCreateLandCircle(handleOut, targets, groupHandle, radius, pos): a new land circle at pos in the
// group the handle holds; *handleOut its handle. Returns handleOut. Retail quirk: an empty group handle reads the
// owner at guest address 0.
scenePinataTargetHandle_s* scenePinataTargetCreateLandCircle(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, float radius, const ml::mlVec* pos) {
  const ds::dsHandleUnit_s* const held = *groupHandle;
  scenePinataTargetGroupUnit_s* const group = held != nullptr ? static_cast<scenePinataTargetGroupUnit_s*>(held->object.get()) : nullptr;
  scenePinataTargetUnion_s* const target = static_cast<scenePinataTargetUnion_s*>(ds::dsPageListInsert(&targets->targetList));
  gl::glMemClear1(target, 0, sizeof(scenePinataTargetUnion_s));
  target->target.group = group;
  target->target.type = kTypeLand;
  target->target.size = kLandModeCircle;
  target->target.owner = group->owner;
  target->target.pos = *pos;
  target->target.typeInternal = kScenePinataTargetLandCircle;
  target->radius = radius;
  *handleOut = *scenePinataTargetGroupRegisterTarget(targets, group, target);
  return handleOut;
}
DETIP_NATIVE(sub_825480E8, scenePinataTargetCreateLandCircle);

}  // namespace detip::native::scene
