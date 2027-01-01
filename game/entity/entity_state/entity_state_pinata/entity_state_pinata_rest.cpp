// entity_state_pinata_rest, native: the rest state, an anim to stand state with the paddling rest anims under water.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_rest.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr const char* kNamePaddleRest = "paddlerest";

// actorBodyFlag 37, set while the pinata rests: bit 5 of the actor body flag bytes' fifth.
constexpr uint32_t kRestingFlagByte = 4;
constexpr uint8_t kRestingFlagBit = 0x20;

// The rest state's table (0x83EDDDA0) and its ready byte (0x83EDDE50).
actor::ClassFuncTable<actor::actorStateFunc_s>& RestFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

}  // namespace

// entityStatePinataRestClassFuncGet(): the rest state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataRestClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = RestFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataAnim2Stand_meGetSize;
    funcs->obj.constructor = entityStatePinataRest_meInstConstruct;
    funcs->obj.destructor = entityStatePinataRest_meInstDestruct;
    funcs->obj.message = entityStatePinataAnim2Stand_meInstMessage;
    funcs->preAnim = entityStatePinataRest_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8242C2D8, entityStatePinataRestClassFuncGet);

// entityStatePinataRest_meInstConstruct(inst, params, fromStream): an underwater body rests with the "paddlerest" anims
// when it has any (the state's anim label, 32 bytes), read from a stream or not. Always succeeds.
int32_t entityStatePinataRest_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityStatePinataAnim2StandInst_s* state = Anim2StandOf(inst);
  actor::actorBodyInst_s* body = state->state.body;
  if (body->_hit.water.isUnderWater == 0) {
    return 1;
  }
  if (avatar::avatarAnimTableGetAnimCount(body->actor, kNamePaddleRest) == -1) {
    return 1;
  }
  libcmt::strncpy_s(state->animLabel, kAnim2StandLabelSize, kNamePaddleRest, kAnim2StandLabelSize - 1);
  return 1;
}
DETIP_NATIVE(sub_8242C368, entityStatePinataRest_meInstConstruct);

// entityStatePinataRest_meInstDestruct(inst): the body's resting flag cleared (actorBodyFlagClear(body, 37), inlined).
void entityStatePinataRest_meInstDestruct(obj::objInst_s* inst) {
  uint8_t* flags = actor::BodyFlags(Anim2StandOf(inst)->state.body);
  flags[kRestingFlagByte] = static_cast<uint8_t>(flags[kRestingFlagByte] & ~kRestingFlagBit);
}
DETIP_NATIVE(sub_8242C3E0, entityStatePinataRest_meInstDestruct);

// entityStatePinataRest_meInstPreAnim(state, pad): the anim to stand state's pre anim step
// (entityStatePinataAnim2StandInstPreAnim, inlined): the state's clock, the body's wanted rotation cleared but its yaw,
// the animation and the state's mode.
void entityStatePinataRest_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  PreAnimStep(Anim2StandOf(state), pad);
}
DETIP_NATIVE(sub_8242C400, entityStatePinataRest_meInstPreAnim);

}  // namespace detip::native::entity
