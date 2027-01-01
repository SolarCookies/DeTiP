// entity_body_pinata_fields, native only: see entity_body_pinata_fields.h. The guest reads each field in place, so none
// is marked; the comments give its offset in the body.

#include "game/entity/entity_body/entity_body_pinata_fields.h"

#include <bit>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_sweetnsourmeter.h"

namespace detip::native::entity {

namespace {

entityBodyPinataAnimalInst_s* AnimalOf(entityBodyPinataInst_s* body) {
  return reinterpret_cast<entityBodyPinataAnimalInst_s*>(body);
}

const entityBodyPinataAnimalInst_s* AnimalOf(const entityBodyPinataInst_s* body) {
  return reinterpret_cast<const entityBodyPinataAnimalInst_s*>(body);
}

template <typename Field>
uint32_t* AsWord(Field* field) {
  static_assert(sizeof(Field) == sizeof(uint32_t));
  return reinterpret_cast<uint32_t*>(field);
}

avatar::avatarInst_s* AsAvatar(const void* actor) {
  return static_cast<avatar::avatarInst_s*>(const_cast<void*>(actor));
}

}  // namespace

entityHappyMeter_s* entityBodyGetHappyMeter(entityBodyPinataInst_s* body) {  // +1976
  return reinterpret_cast<entityHappyMeter_s*>(&body->_happyMeter);
}

entityBodyPinataAnimalFeelings_s* entityBodyGetFeelings(entityBodyPinataAnimalInst_s* body) {  // +2592
  return &body->_feelings;
}

entityHappyMeter_s* entityBodyGetSweetNSourMeter(entityBodyPinataInst_s* body) {  // +2108
  return reinterpret_cast<entityHappyMeter_s*>(&body->_sweetNSourMeter);
}

// Either meter's list of events emptied; its value is summed again by the caller.
void entityHappyMeterClearEvents(entityHappyMeter_s* meter) {
  ds::dsList2_s* events = reinterpret_cast<ds::dsList2_s*>(meter);
  events->listSize = 0;
  events->top = events->base;
}

void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityHappyMeter_s* meter, uint32_t event, uint32_t amount) {
  entityBodyPinataAddHappyMeterEvent(body, reinterpret_cast<entityBodyPinataHappyMeter_s*>(meter), event, static_cast<int32_t>(amount));
}

void entityBodyPinata_meFixupEventList(avatar::avatarInst_s* actor, entityHappyMeter_s* meter, uint32_t eventId, int32_t overrideValue) {
  entityBodyPinata_meFixupEventList(actor, reinterpret_cast<entityBodyPinataSweetNSourMeter_s*>(meter), eventId, overrideValue);
}

void meRecalcHappyMeterValue(const void* actor, entityHappyMeter_s* meter) {
  entityBodyPinata_meRecalcHappyMeterValue(AsAvatar(actor), reinterpret_cast<entityBodyPinataHappyMeter_s*>(meter));
}

void meRecalcHappyMeterValue(const avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter) {
  entityBodyPinata_meRecalcHappyMeterValue(const_cast<avatar::avatarInst_s*>(actor), meter);
}

void meRecalcSweetNSourMeterValue(const void* actor, entityHappyMeter_s* meter) {
  entityBodyPinata_meRecalcSweetNSourMeterValue(AsAvatar(actor), reinterpret_cast<entityBodyPinataSweetNSourMeter_s*>(meter));
}

uint8_t entityBodyGetHidden(const entityBodyPinataInst_s* body) {  // +1120, the resident flag
  return body->pinataBody.flags[pinataactor::kFlagWantResident];
}

// What the avatar info pages show: the distance travelled, the fight medal (the fight level, 1 to 3), the two tricks
// learnt, the helper's working time control and the variant's colour (below 0 for none).
float entityBodyGetDistanceTravelled(const entityBodyPinataInst_s* body) {  // +1360
  return body->pinataBody.distanceTravelled;
}

int32_t entityBodyGetMedal(const entityBodyPinataInst_s* body) {  // +4148
  return AnimalOf(body)->fightLevel;
}

int32_t entityBodyGetTrickLearnt(const entityBodyPinataInst_s* body, uint32_t trick) {  // +4112 and +4116
  const entityBodyPinataAnimalTricks_s& tricks = AnimalOf(body)->_tricks;
  return static_cast<int32_t>(trick == 0 ? tricks.primaryTrickLearnt : tricks.secondaryTrickLearnt);
}

support::supportPinataTimeCtrl_s* entityBodyGetTimeCtrl(entityBodyPinataInst_s* body) {  // +1308
  return &body->pinataBody.timeCtrl;
}

int32_t entityBodyGetColourDisplacement(const entityBodyPinataInst_s* body) {  // +2948
  return AnimalOf(body)->variantColour;
}

uint32_t* entityBodyGetHitResolverDisableCount(entityBodyPinataInst_s* body) {  // +580
  return &body->pinataBody.actorBody._hit.hitResolverDisabled;
}

uint32_t* entityBodyGetNamedAsNewborn(entityBodyPinataInst_s* body) {  // +2104
  return &body->_happyMeter.locked;
}

uint32_t* entityBodyGetHappiness(entityBodyPinataInst_s* body) {  // +2040
  return AsWord(&body->_happyMeter.value);
}

uint32_t* entityBodyGetPestState(entityBodyPinataInst_s* body) {  // +2176
  return AsWord(&body->_sweetNSourMeter.currentMode);
}

uint32_t* entityBodyGetPestStateCopy(entityBodyPinataInst_s* body) {  // +2184
  return AsWord(&body->_sweetNSourMeter.mode);
}

float* entityBodyGetSpeed(entityBodyPinataInst_s* body) {  // +2372
  return &body->urgency;
}

float* entityBodyPinataGetWalkSpeed(actor::actorBodyInst_s* body) {  // +2372
  return &EntityPinataBodyOf(body)->urgency;
}

float* entityBodyPinataGetAnimSpeed(actor::actorBodyInst_s* body) {  // +2512
  return &EntityPinataBodyOf(body)->playerControlled.walkStateMoveYawTweak;
}

float* entityBodyPinataGetStickPush(actor::actorBodyInst_s* body) {  // +2516
  return &EntityPinataBodyOf(body)->playerControlled.pushStrengthAccumulator;
}

uint32_t entityBodyPinataGetTurnFlag(const actor::actorBodyInst_s* body) {  // the IsTurning flag, bit 1 of byte 7
  const uint32_t id = actor::kBodyFlagIsTurning;
  return (body->_flag.bitArray.base[id >> 3] >> (id & 7)) & 1;
}

uint8_t* entityBodyGetInitialSpeeds(entityBodyPinataInst_s* body) {  // +2376, the current ones after them
  return reinterpret_cast<uint8_t*>(&body->initialSpeeds);
}

obj::gameIdComplete_s* entityBodyGetLiveAvatarIdA(entityBodyPinataInst_s* body) {  // +2498
  return &body->remoteTargets.drinkTarget;
}

obj::gameIdComplete_s* entityBodyGetLiveAvatarIdB(entityBodyPinataInst_s* body) {  // +2492
  return &body->remoteTargets.eatTarget;
}

obj::gameIdComplete_s* entityBodyGetLiveAvatarIdC(entityBodyPinataInst_s* body) {  // +2504
  return &body->remoteTargets.remoteTarget;
}

float* entityBodyGetHitPointsTimer(entityBodyPinataInst_s* body) {  // +2784
  return &AnimalOf(body)->_impact.successionTimer;
}

int32_t* entityBodyGetHitPoints(entityBodyPinataInst_s* body) {  // +2788
  return &AnimalOf(body)->_impact.hitPoints;
}

float* entityBodyGetReconstructFloat(entityBodyPinataInst_s* body) {
  return &AnimalOf(body)->_impact.successionTimer;
}

int32_t* entityBodyGetReconstructWord(entityBodyPinataInst_s* body) {
  return &AnimalOf(body)->_impact.hitPoints;
}

double* entityBodyGetBirthTime(entityBodyPinataInst_s* body) {  // +2808
  return &AnimalOf(body)->_lifecycle.extraValue;
}

uint32_t* entityBodyGetIconTag(entityBodyPinataInst_s* body) {  // +2900
  return &AnimalOf(body)->unknown_B54;
}

uint32_t* entityBodyGetHasIcon(entityBodyPinataInst_s* body) {  // +2904
  return &AnimalOf(body)->unknown_B58;
}

uint32_t* entityBodyGetColour(entityBodyPinataInst_s* body) {  // +2912
  return AsWord(&AnimalOf(body)->numberOfTimesHealedByDoctor);
}

float* entityBodyGetScale(entityBodyPinataInst_s* body) {  // +2928
  return &AnimalOf(body)->growUpTimer;
}

uint32_t entityBodyGetVariantColourA(const entityBodyPinataInst_s* body) {  // +2936
  return AnimalOf(body)->isWildcard;
}

uint32_t entityBodyGetVariantColourB(const entityBodyPinataInst_s* body) {  // +2940
  return std::bit_cast<uint32_t>(AnimalOf(body)->wildcardSwitchId);
}

int32_t entityBodyGetVariant(const entityBodyPinataInst_s* body) {  // +2948
  return AnimalOf(body)->variantColour;
}

// The same words as the animal body's own: whether it is a wildcard (its model switch shown, +2936), the switch's word
// (+2940, kept in the float the save names wildcardSwitchId) and its colour variant (+2948). The mate room copies them
// onto its stand ins.
int32_t entityBodyPinataAnimalGetIsWildcard(const entityBodyPinataAnimalInst_s* body) {
  return static_cast<int32_t>(body->isWildcard);
}

uint32_t entityBodyPinataAnimalGetSwitch(const entityBodyPinataAnimalInst_s* body) {
  return std::bit_cast<uint32_t>(body->wildcardSwitchId);
}

int32_t entityBodyPinataAnimalGetColourVariant(const entityBodyPinataAnimalInst_s* body) {
  return body->variantColour;
}

// The speed the animal walks home at (+2372, its urgency); the mate controller sets it to 1 for the walk in.
float* entityBodyPinataAnimalGetHomeWalkSpeed(entityBodyPinataAnimalInst_s* body) {
  return &body->pinataBody.urgency;
}

char* entityBodyGetDragonTextures(entityBodyPinataInst_s* body) {  // +2952
  return AnimalOf(body)->textures[0].textureAid;
}

uint32_t* entityBodyGetFlagWords(entityBodyPinataInst_s* body) {  // +4112
  return &AnimalOf(body)->_tricks.primaryTrickLearnt;
}

uint32_t* entityBodyGetTrickWanted(entityBodyPinataInst_s* body) {  // +4128
  return AsWord(&AnimalOf(body)->_tricks.requestedTrick);
}

uint8_t* entityBodyGetKeys(entityBodyPinataInst_s* body) {  // +4144
  return reinterpret_cast<uint8_t*>(&AnimalOf(body)->fightsWonThisLevelCount);
}

}  // namespace detip::native::entity
