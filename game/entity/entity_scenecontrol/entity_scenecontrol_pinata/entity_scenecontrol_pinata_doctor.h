#pragma once

// entity_scenecontrol_pinata_doctor, native: the pinata doctor scene controller's functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

void entitySceneControlPinataDigitalObjectsRequestRetrieve();
obj::objFunc_s* entitySceneControlPinataDoctorClassFuncGet();
avatar::avatarInst_s* entitySceneControlPinataDoctorGetNextAnimalToHeal(garden::gardenMain_s* garden, uint32_t* wasCurrent);
void entitySceneControlDoctorAddToHeadOfHealList(avatar::avatarInst_s* avatar, uint32_t current);
void entitySceneControlDoctorRemoveFromHealList(avatar::avatarInst_s* avatar);
int32_t entitySceneControlDoctorTrappedHandler(garden::gardenMain_s* garden);
void entitySceneControlPinataDoctor_meSetSubState(entitySceneControlPinataDoctorInst_s* inst, int32_t subState);
void entitySceneControlPinataDoctor_meHandleInterrupts(entitySceneControlPinataDoctorInst_s* inst);
int32_t entitySceneControlPinataDoctorInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDoctorInst_s* inst);
int32_t entitySceneControlPinataDoctorWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDoctorWorkspace_s* workspace);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataDoctorInstall();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity::scenecontrol {

// The fields the animals' strategies read in place (the strategies' pending headers declare them by these names): her
// actor, the patient under way and whether no animal waits to be healed.
avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(const entitySceneControlPinataDoctorInst_s* inst);
avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(scene::sceneControlObjInst_s* doctor);
avatar::avatarInst_s* entitySceneControlPinataDoctorGetPatient(scene::sceneControlObjInst_s* doctor);
int32_t entitySceneControlPinataDoctorGetQueueIsEmpty(scene::sceneControlObjInst_s* doctor);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The same fields under the other strategies' names: her actor, the animals waiting to be healed and whether a patient
// is under way.
avatar::avatarInst_s* entitySceneControlPinataDoctorGetHelper(scenecontrol::entitySceneControlPinataDoctorInst_s* doctor);
ds::dsList2_s* entitySceneControlPinataDoctorGetPatientList(scenecontrol::entitySceneControlPinataDoctorInst_s* doctor);
uint32_t entitySceneControlPinataDoctorGetPatient(scenecontrol::entitySceneControlPinataDoctorInst_s* doctor);

}  // namespace detip::native::entity
