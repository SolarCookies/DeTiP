// entity_mind_pinata_basic_class, native: the basic pinata mind class (the base of the animal and pad control minds):
// its function table and message handler.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_class.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_initialisegoal.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_releasegoal.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

namespace {

// The pinata basic mind's function table (0x83EDEDE8) and whether it is filled (the byte at 0x83EDEE9C).
actor::ClassFuncTable<actor::actorMindFunc_s>& MindFuncs() {
  static actor::ClassFuncTable<actor::actorMindFunc_s> table{New<actor::actorMindFunc_s>(), false};
  return table;
}

// The constructor slot: a shared function that returns 1 (ReturnOne, 0x8237ACF8), so the mind's fields are left as the
// factory made them.
int32_t ConstructNothing([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

}  // namespace

// entityMindPinataBasicClassFuncGet(): the pinata basic mind's function table, filled by
// entityMindPinataBasicClassFuncInit on the first call.
obj::objFunc_s* entityMindPinataBasicClassFuncGet() {
  actor::ClassFuncTable<actor::actorMindFunc_s>& table = MindFuncs();
  return actor::ClassFuncGet(table, [&table] { entityMindPinataBasicClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8239BCC8, entityMindPinataBasicClassFuncGet);

// entityMindPinataBasicClassFuncInit(funcs): the pinata basic mind's table: actorMindClassFuncInit's, with the actor
// mind's size, a constructor that does nothing, the shared empty destructor, its message handler and its goal steps.
void entityMindPinataBasicClassFuncInit(actor::actorMindFunc_s* funcs) {
  actor::actorMindClassFuncInit(funcs);
  funcs->obj.getSize = actor::actorMind_meGetSize;
  funcs->obj.constructor = ConstructNothing;
  funcs->obj.destructor = obj::objNullDestructor;
  funcs->obj.message = entityMindPinataBasic_meInstMessage;
  funcs->achieveGoal = _entityMindPinataBasicAchieveGoal;
  funcs->initialiseGoal = _entityMindPinataBasicInitialiseGoal;
  funcs->releaseGoal = _entityMindPinataBasicReleaseGoal;
}
DETIP_NATIVE(sub_8239BD28, entityMindPinataBasicClassFuncInit);

// entityMindPinataBasic_meInstMessage(mind, msg): the actor mind's message handler (_actorMindMessageHandler). The
// original hands back what that leaves in r3, which no caller reads; the native answer is 0.
uint32_t entityMindPinataBasic_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  actor::_actorMindMessageHandler(reinterpret_cast<actor::actorMindInst_s*>(inst), msg);
  return 0;
}
DETIP_NATIVE(sub_8239BDA8, entityMindPinataBasic_meInstMessage);

}  // namespace detip::native::entity
