// entity_state_pinata_groom, native: the groom state, an anim to stand state that holds the pinata's own looking about.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_groom.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The groom state's table (0x83EDDF10) and its ready byte (0x83EDDFC0).
actor::ClassFuncTable<actor::actorStateFunc_s>& GroomFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

}  // namespace

// entityStatePinataGroom_meGetSize(sizeInfo): the sizes of a groom state and of its parameters (232 and 368 bytes on the
// guest).
void entityStatePinataGroom_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataAnim2StandInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataGroomParams_s);
}
DETIP_NATIVE(sub_82420A20, entityStatePinataGroom_meGetSize);

// entityStatePinataGroomClassFuncGet(): the groom state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataGroomClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = GroomFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataGroom_meGetSize;
    funcs->obj.constructor = entityStatePinataGroom_meInstConstruct;
    funcs->obj.destructor = entityStatePinataGroom_meInstDestruct;
    funcs->obj.message = entityStatePinataAnim2Stand_meInstMessage;
    funcs->preAnim = entityStatePinataGroom_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82420A38, entityStatePinataGroomClassFuncGet);

// entityStatePinataGroom_meInstConstruct(inst, params, fromStream): a new groom state fixes the body's sticks, stops its
// own looking about, and takes the parameters' alternative anim label while the body is under water (its +0x21C).
// Always succeeds.
int32_t entityStatePinataGroom_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  entityStatePinataAnim2StandInst_s* state = Anim2StandOf(inst);
  actor::actorBodyInst_s* body = state->state.body;
  SetBothStickTranslationModes(body);
  AddLookAtDisables(body, 1);
  if (body->_hit.water.isUnderWater != 0) {
    char* dst = state->animLabel;
    const char* src = reinterpret_cast<const entityStatePinataGroomParams_s*>(params)->altAnimLabel;
    if (dst != src) {
      std::memcpy(dst, src, kAnim2StandLabelSize);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82420AC8, entityStatePinataGroom_meInstConstruct);

// entityStatePinataGroom_meInstDestruct(inst): the body's own looking about allowed again (actorBodyLookAtEnable,
// inlined).
void entityStatePinataGroom_meInstDestruct(obj::objInst_s* inst) {
  AddLookAtDisables(Anim2StandOf(inst)->state.body, 0xFF);
}
DETIP_NATIVE(sub_82420B80, entityStatePinataGroom_meInstDestruct);

// entityStatePinataGroom_meInstPreAnim(state, pad): the anim to stand state's step (entityStatePinataAnim2StandInstPreAnim,
// inlined: the clock, the yaw kept with no other rotation wanted, the animation and the state), then the yaw kept
// again.
void entityStatePinataGroom_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  PreAnimStep(Anim2StandOf(state), pad);
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(state->body);
}
DETIP_NATIVE(sub_82420BC0, entityStatePinataGroom_meInstPreAnim);

}  // namespace detip::native::entity
