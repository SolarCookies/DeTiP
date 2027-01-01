#pragma once

// entity_scenecontrol_pinata_ruffians, native: the pinata ruffians scene controller's functions that other files call
// (each marked with its guest symbol where it is defined). The garden's ruffians (its +19368) are the
// entitySceneControlPinataRuffianLists_s every function is handed.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;  // an animal's strategy (game/entity/entity_strategy)

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataRuffiansClassFuncGet();
avatar::avatarInst_s* entitySceneControlPinataRuffiansGetPester(entitySceneControlPinataRuffianLists_s* lists);
int32_t entitySceneControlPinataRuffiansGetNumRuffiansInRegion(entitySceneControlPinataRuffianLists_s* lists, int32_t kind, int32_t region);
entitySceneControlPinataRuffianNode_s* entitySceneControlPinataRuffiansGetRuffianNode(entitySceneControlPinataRuffianLists_s* lists, avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataRuffiansGetRuffianType(avatar::avatarInst_s* avatar);
void meAddRuffianToBeCreated(entitySceneControlPinataRuffianLists_s* lists, int32_t tag, int32_t kind);
void entitySceneControlPinataRuffiansIncrementScarerPropCount();
void entitySceneControlPinataRuffiansDecrementScarerPropCount();
int32_t entitySceneControlPinataRuffiansWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffianLists_s* workspace);
int32_t entitySceneControlPinataRuffiansGetCanRuffianBeBribed(avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataRuffiansGetRuffiansInRange(entitySceneControlPinataRuffianLists_s* lists, float range, const ml::mlVec* position, uint32_t unused, ds::dsList2_s* list);
void entitySceneControlPinataRuffiansGetTrampleAvatar(avatar::avatarInst_s* ruffian, avatar::avatarInst_s* avatar);
uint32_t entitySceneControlPinataRuffians_meSetCurrentBehaviourState(entitySceneControlPinataRuffianNode_s* node, int32_t state);
int32_t entitySceneControlPinataRuffiansInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffiansInstRuntime_s* runtime);
int32_t entitySceneControlPinataRuffiansTrampleAvatar_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffiansTrampleAvatar_s* block);
int32_t entitySceneControlPinataRuffiansNode_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffianNode_s* node);
void entitySceneControlPinataRuffiansDoSomething(entityStrategyPinataAnimalInst_s* strategy);

// The ruffians controller the game remembers (the guest's word at 0x83DBDC30), set by its constructor and cleared by
// its destructor (native only, unmarked).
Ptr<entitySceneControlPinataRuffiansInst_s>& entitySceneControlPinataRuffiansController();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataRuffiansInstall();

}  // namespace detip::native::entity::scenecontrol
