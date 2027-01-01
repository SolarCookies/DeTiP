// entity mind pinata animal class, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_class.cpp): the animal mind class, a basic pinata mind with the animal's goals, senses and
// influence map: its size and its table.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_class.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_initialisegoal.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_message.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pending.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_releasegoal.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_tick.h"
#include "game/entity/entity_mind_types.h"

namespace detip::native::entity {

namespace {

// The pinata animal mind's function table (0x83EDF960) and whether it is filled (the byte at 0x83EDFA14).
actor::actorMindFunc_s* AnimalMindFuncs() {
  static actor::actorMindFunc_s* const funcs = New<actor::actorMindFunc_s>();
  return funcs;
}

bool g_animalMindFuncsReady = false;

// The animal mind's object functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(_entityMindPinataAnimalInstConstruct(reinterpret_cast<entityMindPinataAnimalInst_s*>(inst), reinterpret_cast<const entityMindPinataAnimalParams_s*>(params), fromStream));
}

void Destruct(obj::objInst_s* inst) {
  _entityMindPinataAnimalInstDestruct(reinterpret_cast<entityMindPinataAnimalInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _entityMindPinataAnimalMessageHandler(reinterpret_cast<actor::actorMindInst_s*>(inst), msg);
}

}  // namespace

// entityMindPinataAnimal_meGetSize(sizeInfo): the sizes of an animal mind and of its parameters (504 and 488 bytes on
// the guest).
void entityMindPinataAnimal_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityMindPinataAnimalInst_s);
  sizeInfo->parameters = sizeof(entityMindPinataAnimalParams_s);
}
DETIP_NATIVE(sub_82394670, entityMindPinataAnimal_meGetSize);

// entityMindPinataAnimalClassFuncGet(): the pinata animal mind's function table, filled on the first call:
// entityMindPinataBasicClassFuncInit's, with its own slots.
obj::objFunc_s* entityMindPinataAnimalClassFuncGet() {
  actor::actorMindFunc_s* const funcs = AnimalMindFuncs();
  if (g_animalMindFuncsReady) {
    return &funcs->obj;
  }
  entityMindPinataBasicClassFuncInit(funcs);
  funcs->obj.getSize = entityMindPinataAnimal_meGetSize;
  funcs->obj.constructor = Construct;
  funcs->obj.destructor = Destruct;
  funcs->obj.message = Message;
  funcs->tick = _entityMindPinataAnimalTick;
  funcs->achieveGoal = _entityMindPinataAnimalAchieveGoal;
  funcs->initialiseGoal = _entityMindPinataAnimalInitialiseGoal;
  funcs->releaseGoal = _entityMindPinataAnimalReleaseGoal;
  g_animalMindFuncsReady = true;
  return &funcs->obj;
}
DETIP_NATIVE(sub_82394688, entityMindPinataAnimalClassFuncGet);

}  // namespace detip::native::entity
