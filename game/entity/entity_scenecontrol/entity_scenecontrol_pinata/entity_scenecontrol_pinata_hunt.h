#pragma once

// entity_scenecontrol_pinata_hunt, native: the pinata hunt scene controller's functions that its files share or other
// files call (each marked with its guest symbol where it is defined): the class, the approaches on the ground and in
// the air (entity_scenecontrol_pinata_hunt/entity_scenecontrol_pinata_hunt_ground.cpp and _air.cpp), the air chases
// and the sneak (_sneak.cpp). The rest of each file is file local.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

// The hunt's modes an update returns (stage 1 entity_scenecontrol_pinata_hunt_hunt.h).
inline constexpr int32_t kHuntModeBothFly = 3;           // hunter and prey both fly
inline constexpr int32_t kHuntModeBothFlyRecovered = 4;  // the same once the prey is no longer sick
inline constexpr int32_t kHuntModeSick = 6;              // the prey is sick, or the hunter sees it
inline constexpr int32_t kHuntModeDone = 14;             // the hunt is given up
inline constexpr int32_t kHuntModeOver = 16;             // the prey got away

// entity_scenecontrol_pinata_hunt.cpp
obj::objFunc_s* entitySceneControlPinataHuntClassFuncGet();
int32_t entitySceneControlPinataHuntInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHuntInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataHuntInstall();

// entity_scenecontrol_pinata_hunt/entity_scenecontrol_pinata_hunt_ground.cpp
int32_t entityScenecontrolPinataHuntGroundUpdateApproach(entitySceneControlPinataHuntInst_s* inst);
void entitySceneControlPinataHuntGroundScarePrey(entitySceneControlPinataHuntInst_s* inst);

// entity_scenecontrol_pinata_hunt/entity_scenecontrol_pinata_hunt_air.cpp
int32_t entityScenecontrolPinataHuntAirUpdateApproach(entitySceneControlPinataHuntInst_s* inst);
int32_t entityScenecontrolPinataHuntAirUpdateChaseFinal(entitySceneControlPinataHuntInst_s* inst);
int32_t entityScenecontrolPinataHuntAirUpdateChase(entitySceneControlPinataHuntInst_s* inst);

// entity_scenecontrol_pinata_hunt/entity_scenecontrol_pinata_hunt_sneak.cpp
int32_t entityScenecontrolPinataHuntUpdateSneak(entitySceneControlPinataHuntInst_s* inst);
int32_t entityScenecontrolPinataHuntInitSneak(entitySceneControlPinataHuntInst_s* inst);

}  // namespace detip::native::entity::scenecontrol
