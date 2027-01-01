// entity_mind_padcontrol, native: the pad control mind, a basic pinata mind driven by a player's pad: its class table
// and construction.

#include "game/entity/entity_mind/entity_mind_padcontrol.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_mind/entity_mind_padcontrol/entity_mind_padcontrol_achievegoal.h"
#include "game/entity/entity_mind/entity_mind_padcontrol/entity_mind_padcontrol_initialisegoal.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_class.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_pending.h"
#include "game/entity/entity_mind_types.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kPadInfoTypeGeneric = 1;  // padInfoType_e

// The pad control mind's function table (0x83EDEEA0) and whether it is filled (the byte at 0x83EDEF54).
actor::ClassFuncTable<actor::actorMindFunc_s>& MindFuncs() {
  static actor::ClassFuncTable<actor::actorMindFunc_s> table{New<actor::actorMindFunc_s>(), false};
  return table;
}

// The mind's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityMindPadControl_meInstConstruct(reinterpret_cast<actor::actorMindInst_s*>(inst), reinterpret_cast<const actor::actorMindParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityMindPadControl_meInstDestruct(reinterpret_cast<actor::actorMindInst_s*>(inst));
}

// The release slot: nullsub_1 (0x8249E9D0) on the guest.
void NullReleaseGoal([[maybe_unused]] actor::actorMindInst_s* mind, [[maybe_unused]] actor::actorMindGoal_s* goal) {}

}  // namespace

// entityMindPadControl_meGetSize(sizeInfo): the sizes of a pad control mind and of its parameters (408 and 336 bytes on
// the guest).
void entityMindPadControl_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityMindPadControlInst_s);
  sizeInfo->parameters = sizeof(actor::actorMindParams_s);
}
DETIP_NATIVE(sub_8238F750, entityMindPadControl_meGetSize);

// entityMindPadControlClassFuncGet(): the pad control mind's function table, filled on the first call:
// entityMindPinataBasicClassFuncInit's, with its own size, construction, the basic mind's message handler, the actor
// mind's tick and its own goal steps (a goal released does nothing).
obj::objFunc_s* entityMindPadControlClassFuncGet() {
  actor::ClassFuncTable<actor::actorMindFunc_s>& table = MindFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorMindFunc_s* funcs = table.funcs;
    entityMindPinataBasicClassFuncInit(funcs);
    funcs->obj.getSize = entityMindPadControl_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = entityMindPinataBasic_meInstMessage;
    funcs->tick = entityMindActorMindTick;
    funcs->achieveGoal = _entityMindPadControlAchieveGoal;
    funcs->initialiseGoal = _entityMindPadControlInitialiseGoal;
    funcs->releaseGoal = NullReleaseGoal;
  });
}
DETIP_NATIVE(sub_8238F768, entityMindPadControlClassFuncGet);

// entityMindPadControl_meInstConstruct(mind, params, fromStream): a new pad control mind starts with goal 39 (the
// interactive goal, the beta's JumpToDestinationPosition). Always succeeds.
int32_t entityMindPadControl_meInstConstruct(actor::actorMindInst_s* mind, [[maybe_unused]] const actor::actorMindParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    actor::actorMindGoalAdd(mind, actor::actorMindGoalId_Interactive);
  }
  return 1;
}
DETIP_NATIVE(sub_8238F818, entityMindPadControl_meInstConstruct);

// entityMindPadControl_meInstDestruct(mind): the actor's virtual pad goes back to the generic one.
void entityMindPadControl_meInstDestruct(actor::actorMindInst_s* mind) {
  actor::actorVPadSetPad(mind->actor, kPadInfoTypeGeneric);
}
DETIP_NATIVE(sub_8238F848, entityMindPadControl_meInstDestruct);

}  // namespace detip::native::entity
