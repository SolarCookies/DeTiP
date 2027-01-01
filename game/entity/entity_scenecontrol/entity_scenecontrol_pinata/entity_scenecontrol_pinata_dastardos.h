#pragma once

// entity_scenecontrol_pinata_dastardos, native: the pinata Dastardos scene controller's functions other files call
// (each marked with its guest symbol where it is defined). The ones his strategies call take the garden's Dastardos
// workspace as the lists.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::actor {

struct actorStrategyInst_s;  // an actor's strategy (game/actor)

}  // namespace detip::native::actor

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataDastardosClassFuncGet();

// The lists, for his strategies.
void entitySceneControlPinataDastardosRemoveAnimalFromLists(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal);
int32_t entitySceneControlPinataDastardosRemoveAnimalFromNotYetTriggeredList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal);
int32_t entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* pest);
int32_t entitySceneControlPinataDastardosRemovePestFromRewardedList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* pest);
int32_t entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal);
int32_t entitySceneControlPinataDastardosRemoveInteruptFromLists(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* actor);
int32_t entitySceneControlPinataDastardosRemoveFlowerFromLists(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* flower);
avatar::avatarInst_s* entitySceneControlPinataDastardosGetNextPestWithinRange(entitySceneControlPinataDastardosWorkspace_s* lists);
void entitySceneControlPinataDastardosSetDestinationSickAnimal(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal);
int32_t entitySceneControlPinataDastardosNeedToTriggerDoctor(entitySceneControlPinataDastardosWorkspace_s* lists);
uint32_t entitySceneControlPinataDastardosWalkToFlower(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* flower);
uint32_t entitySceneControlPinataDastardosDoSomething(entitySceneControlPinataDastardosWorkspace_s* lists);
void entitySceneControlPinataDastardosAtHomeInit(actor::actorStrategyInst_s* strategy);
void entitySceneControlPinataDastardosHitBySpade(actor::actorStrategyInst_s* strategy);

// The serialisers.
int32_t entitySceneControlPinataDastardosObstruction_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosObstruction_s* obstruction);
int32_t entitySceneControlPinataDastardosInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosInstRuntime_s* runtime);
int32_t entitySceneControlPinataDastardosSickAnimal_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosSickAnimal_s* animal);
int32_t entitySceneControlPinataDastardosPest_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosPest_s* pest);
int32_t entitySceneControlPinataDastardosFlowerToBeKilled_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosFlowerToBeKilled_s* killed);
int32_t entitySceneControlPinataDastardosInteruptActor_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosInteruptActor_s* actor);
int32_t entitySceneControlPinataDastardosWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t entitySceneControlPinataDastardosInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataDastardosInstall();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

struct entityStrategyDastardosNode_s;  // a node of one of his lists as the strategies walk it (entity_strategy_pending_id02.h)

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// What the animals' strategies read and write in place (entity_strategy_pending_id02.h declares them by these names).
// The garden's workspace: its controller, the runtime's first door flag (+12), its second, which the strategies take as
// orders being due (+16), the pest under way (+28), the sick animal under way (+32, the grave he visits), the
// obstruction's two points (+36, +48), his path mode and the one before (+88, +92), his fade (alpha +112, wanted +116,
// from +120, over +124 seconds, +128 elapsed) and concentrate (+136, his hits off).
scene::sceneControlObjInst_s* entitySceneControlPinataDastardosWorkspaceGetController(entitySceneControlPinataDastardosWorkspace_s* workspace);
uint32_t* entitySceneControlPinataDastardosWorkspaceGetDoorFlag(entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t* entitySceneControlPinataDastardosWorkspaceGetOrdersDue(entitySceneControlPinataDastardosWorkspace_s* workspace);
Ptr<avatar::avatarInst_s>* entitySceneControlPinataDastardosWorkspaceGetRewardedPest(entitySceneControlPinataDastardosWorkspace_s* workspace);
Ptr<avatar::avatarInst_s>* entitySceneControlPinataDastardosWorkspaceGetGrave(entitySceneControlPinataDastardosWorkspace_s* workspace);
ml::mlVec* entitySceneControlPinataDastardosWorkspaceGetPointA(entitySceneControlPinataDastardosWorkspace_s* workspace);
ml::mlVec* entitySceneControlPinataDastardosWorkspaceGetPointB(entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t* entitySceneControlPinataDastardosWorkspaceGetMode(entitySceneControlPinataDastardosWorkspace_s* workspace);
int32_t* entitySceneControlPinataDastardosWorkspaceGetPreviousMode(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimTime(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimEnd(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimFrom(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimSeconds(entitySceneControlPinataDastardosWorkspace_s* workspace);
float* entitySceneControlPinataDastardosWorkspaceGetAnimElapsed(entitySceneControlPinataDastardosWorkspace_s* workspace);
uint32_t* entitySceneControlPinataDastardosWorkspaceGetHitsDisabled(entitySceneControlPinataDastardosWorkspace_s* workspace);

// The controller: Dastardos (+160), the time to his next reward (+212), his path destination (+240), the first node of
// his lists (each sentinel's next link: the sick animals waiting for collection +424, the flowers of Dedos' garden
// +432, those of his own +448, the pests waiting for a reward +456, the interrupting actors +472) and the rewarded
// pests' sentinel (+460).
avatar::avatarInst_s* entitySceneControlPinataDastardosGetActor(const scene::sceneControlObjInst_s* controller);
float* entitySceneControlPinataDastardosGetTime(scene::sceneControlObjInst_s* controller);
ml::mlVec* entitySceneControlPinataDastardosGetDestination(scene::sceneControlObjInst_s* controller);
entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstSickAnimal(scene::sceneControlObjInst_s* controller);
entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstFlowerInDedosGarden(scene::sceneControlObjInst_s* controller);
entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstFlowerInDastardosGarden(scene::sceneControlObjInst_s* controller);
entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstPestToReward(scene::sceneControlObjInst_s* controller);
entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstInterruption(scene::sceneControlObjInst_s* controller);
entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetPestsRewardedSentinel(scene::sceneControlObjInst_s* controller);

}  // namespace detip::native::entity::scenecontrol
