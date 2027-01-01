// entity_body_pinata_animal_impact, native: what a spade hit does to an animal: dizzy, angry or hurt by the hit table,
// a sick animal losing hit points until it bursts, money from a hired helper's hit, and a sour pest's reply.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_impact.h"

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/table/table.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr uint32_t kMsgSpadeImpact = 490;
constexpr uint32_t kPlayerStatSickHit = 9300;
constexpr uint32_t kRewardSourPest = 7;
constexpr float kDizzyHealth = 0.25f;
constexpr float kHelperHitSpeed = 8.0f;
constexpr float kMoneyTime = 10.0f;
constexpr float kSickHitTimer = 10.0f;
constexpr int32_t kSickHitPoints = 60;  // shared over the break attempts of the hit's strength

// The entry of the animal impact tables for a hit's strength and the animal's logical size.
int32_t ImpactEntry(uint32_t strength, uint32_t size) {
  return static_cast<int32_t>(strength * 10 + size) - 11;
}

// meSelectAction(actor, dizzyChance, angryChance, thirdChance): a random draw makes the animal dizzy (its angry flag
// cleared) or angry for its stats' time, by the two chances.
void meSelectAction(avatar::avatarInst_s* actor, float dizzyChance, float angryChance, [[maybe_unused]] float thirdChance) {
  const stats::statsCommon_s* stats = JuiceStats(actor);
  const float draw = RandomUnit();
  if (draw < dizzyChance) {
    Flags(BodyOfActor(actor))[kFlagAngry] = 0;
    support::supportPinataMsg_Send_SetDizzy(actor, stats::statsAnimalGetDizzyTime(stats));
  } else if (draw < dizzyChance + angryChance) {
    support::supportPinataMsg_Send_SetAngry(actor, stats::statsAnimalGetAngryTime(stats));
  }
}
DETIP_NATIVE(sub_8237F5E8, meSelectAction);

// meHandleSpadeHitWhenSick(body, hit, strength): a sick animal loses 60 hit points shared over its break attempts (of
// the hit's strength) for a hit that hurts, the others told; with none left it bursts and is rebuilt.
void meHandleSpadeHitWhenSick(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalImpact_s* hit, uint32_t strength) {
  avatar::avatarInst_s* actor = Actor(body);
  // A controlled animal (its strategy's controller set) is not hurt.
  if (reinterpret_cast<const entityStrategyPinataAnimalInst_s*>(ActorPart(actor)->strategy.get())->_controller != nullptr) {
    return;
  }
  const uint32_t attempts = table::tableBreakCountGetBreakAttempts(&PinataOf(actor->scene)->tables.breakCount, actor->_pinata.tag, static_cast<int32_t>(strength));
  const int32_t loss = attempts != 0 ? static_cast<int32_t>(static_cast<uint32_t>(kSickHitPoints) / attempts) : 0;
  if (hit->hitPoints <= 0) {
    return;
  }
  entityBodyPinataAnimalImpact_s* points = &body->_impact;
  if (loss > 0) {
    const int32_t left = points->hitPoints - loss;
    points->hitPoints = left;
    points->successionTimer = kSickHitTimer;
    if (left <= 0) {
      points->hitPoints = 0;
    }
    support::supportPinataImpactNetSyncSendHitPoints(Actor(body), points->hitPoints);
  }
  if (points->hitPoints <= 0) {
    actor->_fx.didExplosionLeadToItsRemoval = 1;
    support::supportPinataActorExplodeAndReconstruct(actor);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kPlayerStatSickHit);
  }
}
DETIP_NATIVE(sub_8237F510, meHandleSpadeHitWhenSick);

}  // namespace

// meHandleSpadeHit(body, hit, strength, player, cursor): a spade hit: a dizzy animal loses a quarter of its health, an
// angry one draws dizzy and angry chances from the angry table, a sick one loses hit points, any other draws from the
// normal table by strength and logical size; a sour pest answers too.
void entityBodyPinataAnimal_meHandleSpadeHit(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalImpact_s* hit, uint32_t strength, uint32_t player, cursor::cursorInst_s* cursor) {
  avatar::avatarInst_s* actor = Actor(body);
  entityBodyPinataAnimalInst_s* own = BodyOfActor(actor);
  if (Flags(own)[kFlagImpactLocked] != 0) {
    return;
  }
  const table::tableAnimalImpact_s* table = &PinataOf(actor->scene)->tables.animalImpact;
  float value = 0.0f;
  if (support::supportPinataMsg_Send_GetDizzy(actor, &value) != 0) {
    Flags(own)[kFlagDizzy] = 0;
    support::supportPinataMsg_Send_SetHealth(actor, kDizzyHealth, 4, 0);
  } else if (support::supportPinataMsg_Send_GetAngry(actor, &value) != 0) {
    const uint32_t size = support::supportPinataMsg_Send_GetLogicalSize(actor);
    const table::tableAnimalImpactChances_s* chances = table::tableAnimalImpactGetAngryChances(table, ImpactEntry(strength, size));
    meSelectAction(actor, chances->dizzy, chances->angry, chances->third);
  } else if (support::supportPinataMsg_Send_GetSick(actor, &value) != 0) {
    meHandleSpadeHitWhenSick(body, hit, strength);
  } else {
    const uint32_t size = support::supportPinataMsg_Send_GetLogicalSize(actor);
    const table::tableAnimalImpactChances_s* chances = table::tableAnimalImpactGetNormalChances(table, ImpactEntry(strength, size));
    meSelectAction(actor, chances->dizzy, chances->angry, chances->third);
  }
  if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0 && support::supportPinataMsg_Send_IsPestSour(actor) != 0) {
    support::supportPinataRewardPlayerForAction(kRewardSourPest, player, cursor, actor, 0);
  }
}
DETIP_NATIVE(sub_8237F250, entityBodyPinataAnimal_meHandleSpadeHit);

// meHandleHiredHelpSpadeHit(body, impact, kind, actor): the actor told of a spade impact at its position (an 8 strength
// hit), and a body that pays money for it and has not paid yet drops a random amount between its stats' limits.
void entityBodyPinataAnimal_meHandleHiredHelpSpadeHit([[maybe_unused]] entityBodyPinataAnimalInst_s* body, [[maybe_unused]] entityBodyPinataAnimalImpact_s* impact, [[maybe_unused]] uint32_t kind, avatar::avatarInst_s* actor) {
  const stats::statsCommon_s* stats = OwnStats(actor);
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  entityMsgSpadeImpact_s msg = MakeMsg<entityMsgSpadeImpact_s>(kMsgSpadeImpact);
  avatar::avatarPosGet(actor, &msg.position);
  msg.keep = 1;
  msg.scarer = nullptr;
  msg.time = kHelperHitSpeed;
  SendMsg(actor, &msg.msg);
  entityBodyPinataAnimalInst_s* own = BodyOfActor(actor);
  if (Flags(own)[kFlagHelperPaid] != 0 || Flags(own)[kFlagResident] == 0) {
    return;
  }
  const int32_t high = stats::statsAnimalGetMoneyMax(stats);
  const int32_t low = stats::statsAnimalGetMoneyMin(stats);
  const float span = static_cast<float>(high - low + 1);
  const float from = static_cast<float>(low);
  const float amount = from + span * RandomUnit();
  support::supportPinataBootyCreateMoneyAtPos(actor->scene, &position, fpu::ConvertToInt32TowardZero(amount), kMoneyTime);
}
DETIP_NATIVE(sub_8237F3C0, entityBodyPinataAnimal_meHandleHiredHelpSpadeHit);

// entityBodyPinataAnimalImpact_Serialise(stream, impact): the impact (12 bytes): successionTimer, hitPoints,
// successivePokesRequired.
int32_t entityBodyPinataAnimalImpact_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalImpact_s* impact) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalImpact_s>(stream);
  RWFloat(stream, &impact->successionTimer, "successionTimer");
  RWInt(stream, &impact->hitPoints, "hitPoints");
  RWInt(stream, &impact->successivePokesRequired, "successivePokesRequired");
  return 1;
}
DETIP_NATIVE(sub_8237F6E0, entityBodyPinataAnimalImpact_Serialise);

}  // namespace detip::native::entity
