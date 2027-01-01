#pragma once

// entity_scenecontrol_pinata_weathercontroller, native: the pinata weather controller's functions and its net sync's
// (entity_scenecontrol_pinata_weathercontroller/entity_scenecontrol_pinata_weathercontroller_netsync.cpp), each marked
// with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_weathercontroller_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

using entitySceneControlPinataWeatherControllerInst = entitySceneControlPinataWeatherControllerInst_s;

// entity_scenecontrol_pinata_weathercontroller.cpp
obj::objFunc_s* entitySceneControlPinataWeatherControllerClassFuncGet();
void entitySceneControlPinataWeatherController_meSetWeatherField(entitySceneControlPinataWeatherControllerInst_s* inst, uint32_t field, float value);
int32_t entitySceneControlPinataWeatherControllerInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataWeatherControllerInst_s* inst);
int32_t entitySceneControlPinataWeatherControllerState_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataWeatherControllerState_s* state);
int32_t entitySceneControlPinataWeatherControllerSetting_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataWeatherControllerSetting_s* setting);
void entitySceneControlPinataWeatherController_meForceWeather(entitySceneControlPinataWeatherControllerInst_s* inst, int32_t weather, uint32_t rainbow, uint32_t sceneWeather, float timer);
void entitySceneControlPinataWeatherController_meSetWeather(entitySceneControlPinataWeatherControllerInst_s* inst, weather::weatherObject_s* weather, int32_t periods, uint32_t instant, float cloud, float rain, float windSpeed, float windDirection, uint32_t quick);
void entitySceneControlPinataWeatherController_meCreateRainbow(entitySceneControlPinataWeatherControllerInst_s* inst, float fade);
void meTickForcedWeather(entitySceneControlPinataWeatherControllerInst_s* inst, int32_t current);  // the garden lets a forced weather go through it
void entitySceneControlPinataWeatherController_meHandleChange(entitySceneControlPinataWeatherControllerInst_s* inst, live::liveMsg_s* msg, uint32_t size);
void entitySceneControlPinataWeatherController_meSendLightLevels(float first, float second, uint32_t flag);
void entitySceneControlPinataWeatherController_meHandleLightLevels(live::liveMsg_s* msg, uint32_t size);

// entity_scenecontrol_pinata_weathercontroller/entity_scenecontrol_pinata_weathercontroller_netsync.cpp
uint32_t entitySceneControlPinataWeatherControllerNetSyncGetCreateSize(const obj::objInst_s* inst);
void entitySceneControlPinataWeatherControllerNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bit);
void entitySceneControlPinataWeatherControllerNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bit);
obj::objInst_s* entitySceneControlPinataWeatherControllerNetSyncCreateExecute(obj::objInst_s* scene, obj::objNetSyncCreateParams_s* params);
void entitySceneControlPinataWeatherControllerNetSync_meSendState(entitySceneControlPinataWeatherControllerInst_s* inst);
void entitySceneControlPinataWeatherControllerNetSync_meHandleState(entitySceneControlPinataWeatherControllerInst_s* inst, live::liveMsg_s* msg, uint32_t size);
void entitySceneControlPinataWeatherControllerNetSync_meSendChange(entitySceneControlPinataWeatherControllerInst_s* inst, uint32_t forced, uint32_t first, uint32_t second, uint32_t timed, float seconds);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataWeatherControllerInstall();

}  // namespace detip::native::entity::scenecontrol
