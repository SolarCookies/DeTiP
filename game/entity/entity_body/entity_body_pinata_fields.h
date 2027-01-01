#pragma once

// entity_body_pinata_fields, native only: the fields of a pinata body other modules read and write in place on the guest
// (their pending headers declare them too), and the meters under the names those modules know them by.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::entity {

// A happy meter or a sweet n sour meter of a body as the other modules hold it: both start with their list of events.
struct entityHappyMeter_s;

entityHappyMeter_s* entityBodyGetHappyMeter(entityBodyPinataInst_s* body);
entityBodyPinataAnimalFeelings_s* entityBodyGetFeelings(entityBodyPinataAnimalInst_s* body);
entityHappyMeter_s* entityBodyGetSweetNSourMeter(entityBodyPinataInst_s* body);
void entityHappyMeterClearEvents(entityHappyMeter_s* meter);
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityHappyMeter_s* meter, uint32_t event, uint32_t amount);
void entityBodyPinata_meFixupEventList(avatar::avatarInst_s* actor, entityHappyMeter_s* meter, uint32_t eventId, int32_t overrideValue);
void meRecalcHappyMeterValue(const void* actor, entityHappyMeter_s* meter);
void meRecalcHappyMeterValue(const avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter);
void meRecalcSweetNSourMeterValue(const void* actor, entityHappyMeter_s* meter);

// The pinata body's fields.
uint8_t entityBodyGetHidden(const entityBodyPinataInst_s* body);
uint32_t* entityBodyGetHitResolverDisableCount(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetNamedAsNewborn(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetHappiness(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetPestState(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetPestStateCopy(entityBodyPinataInst_s* body);
float* entityBodyGetSpeed(entityBodyPinataInst_s* body);
uint8_t* entityBodyGetInitialSpeeds(entityBodyPinataInst_s* body);
obj::gameIdComplete_s* entityBodyGetLiveAvatarIdA(entityBodyPinataInst_s* body);
obj::gameIdComplete_s* entityBodyGetLiveAvatarIdB(entityBodyPinataInst_s* body);
obj::gameIdComplete_s* entityBodyGetLiveAvatarIdC(entityBodyPinataInst_s* body);

// An animal body's fields, past the pinata body's own.
float* entityBodyGetHitPointsTimer(entityBodyPinataInst_s* body);
int32_t* entityBodyGetHitPoints(entityBodyPinataInst_s* body);
float* entityBodyGetReconstructFloat(entityBodyPinataInst_s* body);
int32_t* entityBodyGetReconstructWord(entityBodyPinataInst_s* body);
double* entityBodyGetBirthTime(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetIconTag(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetHasIcon(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetColour(entityBodyPinataInst_s* body);
float* entityBodyGetScale(entityBodyPinataInst_s* body);
uint32_t entityBodyGetVariantColourA(const entityBodyPinataInst_s* body);
uint32_t entityBodyGetVariantColourB(const entityBodyPinataInst_s* body);
int32_t entityBodyGetVariant(const entityBodyPinataInst_s* body);
int32_t entityBodyPinataAnimalGetIsWildcard(const entityBodyPinataAnimalInst_s* body);
uint32_t entityBodyPinataAnimalGetSwitch(const entityBodyPinataAnimalInst_s* body);
int32_t entityBodyPinataAnimalGetColourVariant(const entityBodyPinataAnimalInst_s* body);
float* entityBodyPinataAnimalGetHomeWalkSpeed(entityBodyPinataAnimalInst_s* body);
char* entityBodyGetDragonTextures(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetFlagWords(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetTrickWanted(entityBodyPinataInst_s* body);
uint8_t* entityBodyGetKeys(entityBodyPinataInst_s* body);

// What the mate mini game drives on a body it steers: the walk speed, the player control's yaw tweak (the anim speed
// the level sets), the smoothed stick push and whether the body is turning.
float* entityBodyPinataGetWalkSpeed(actor::actorBodyInst_s* body);
float* entityBodyPinataGetAnimSpeed(actor::actorBodyInst_s* body);
float* entityBodyPinataGetStickPush(actor::actorBodyInst_s* body);
uint32_t entityBodyPinataGetTurnFlag(const actor::actorBodyInst_s* body);

}  // namespace detip::native::entity
