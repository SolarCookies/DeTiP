// entity_body_pinata_animal_lifecycle, native: an animal's life: the hours it has lived as an adult, its extra value
// growing by the day, growing up at half its age, and the actors it forgets; and the animal body's message handler,
// which answers the animal's questions (its feelings, happiness, sickness and the like) and passes everything on to the
// pinata body.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_lifecycle.h"

#include <bit>

#include "core/native.h"
#include "game/asset/asset_misc_types.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_specialability.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/modding/variants/variant_traits.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/table/table_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr float kPerHour = std::bit_cast<float>(0x3991A2B4u);                 // 1 / 3600 (0x82161418)
constexpr float kPerDay = std::bit_cast<float>(0x37422E45u);                  // 1 / 86400 (0x82161198)
constexpr double kRoundDown = std::bit_cast<double>(0x3FDFFFFFF543388Full);   // 0.49999999 (0x821611A0)
constexpr double kMaxExtraValue = 100000.0;
constexpr uint32_t kJuiceValueAge = 1;  // the juice's value bonus the extra value goes to

}  // namespace

// entityBodyPinataAnimalLifecycleTick(body, lifecycle): a wild animal's adult hours grow with the garden's time; with
// an extra value it grows by the stats' value a day, at most 100000, and each whole unit it gains goes to the juice's
// value bonus when the actor is this box's.
void entityBodyPinataAnimalLifecycleTick(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalLifecycle_s* lifecycle) {
  avatar::avatarInst_s* actor = Actor(body);
  if (actor->_pinata.tagClass != kTagClassWild) {
    return;
  }
  const float scale = garden::gardenMainGetTimeScale(PinataActorPart(actor)->juice.garden);
  const stats::statsCommon_s* stats = OwnStats(actor);
  const float seconds = actor->_timer.secs * scale;
  lifecycle->adultHoursLived += seconds * kPerHour;
  if (lifecycle->mode == 0) {
    return;
  }
  const double before = lifecycle->extraValue;
  const float perDay = stats::statsAnimalGetValuePerDay(stats);
  const float gain = (seconds * kPerDay) * perDay;
  const int64_t wholeBefore = fpu::ConvertToInt64(before - kRoundDown);
  const double after = static_cast<double>(gain) + before;
  lifecycle->extraValue = after;
  const float previous = static_cast<float>(static_cast<double>(wholeBefore));
  if (after > kMaxExtraValue) {
    lifecycle->extraValue = kMaxExtraValue;
  }
  const float now = static_cast<float>(fpu::ConvertToInt64(lifecycle->extraValue - kRoundDown));
  if (!(now > previous)) {
    return;
  }
  if (IsLocal(actor)) {
    pinatajuice::pinatajuiceSetValueBonus(JuiceOf(actor), kJuiceValueAge, fpu::ConvertToInt32TowardZero(now));
  }
}
DETIP_NATIVE(sub_8237F820, entityBodyPinataAnimalLifecycleTick);

// entityBodyPinataAnimalLifecycle_Serialise(stream, lifecycle): the lifecycle (16 bytes): adultHoursLived, mode and the
// extraValue double (a node of type 10 with 8 bytes of data, whose write the original inlines).
int32_t entityBodyPinataAnimalLifecycle_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalLifecycle_s* lifecycle) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalLifecycle_s>(stream);
  RWFloat(stream, &lifecycle->adultHoursLived, "adultHoursLived");
  RWIntLeaveSuccess(stream, &lifecycle->mode, "mode");
  RWDouble(stream, &lifecycle->extraValue, "extraValue");
  return 1;
}
DETIP_NATIVE(sub_8237F930, entityBodyPinataAnimalLifecycle_Serialise);

namespace {

constexpr uint32_t kRelationParent = 3;  // pinatajuiceRelationType of a parent

// meUpdateForAge(actor, age): the animal's age set (grown up from half on), its cost updated; an animal growing up
// leaves its parent relations, both sides, and its movement attributes are worked out again. Retail quirk: the other
// side's juice is taken from the relation's relative even when it has none (the owner is then the one removed).
void meUpdateForAge(avatar::avatarInst_s* actor, float age) {
  const float previous = actor->_pinata.age;
  entityBodyPinataAnimalInst_s* body = BodyOfActor(actor);
  PinataActorPart(actor)->juice.age = age;
  actor->_pinata.age = age;
  actor->_pinata.isMature = !(age < 0.5f) ? 1u : 0u;
  pinataavatar::pinataavatarInstSendPackedValue(actor, age);
  const int32_t cost = entityBodyPinataAnimalGetBasicCost(body);
  pinatajuice::pinatajuiceSetBasicValue(JuiceOf(actor), cost);
  if (previous < 0.5f && !(age < 0.5f)) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    pinatajuice::pinatajuiceRelations_s* relations = &juice->juiceRelations;
    for (;;) {
      const ds::dsList_s* list = relations->units;
      const uint8_t* block = list->base;
      const uint8_t* end = list->top;
      while (block < end && reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(block)->type != kRelationParent) {
        block += list->blockSize;
      }
      if (!(block < end)) {
        break;
      }
      const auto* unit = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(block);
      avatar::avatarInst_s* second = unit->relative;
      avatar::avatarInst_s* other = second != nullptr ? second : unit->owner.get();
      pinatajuice::pinatajuiceInst_s* otherJuice = JuiceOf(second);
      pinatajuice::pinatajuiceRelationsAvatarRemoved(otherJuice, &otherJuice->juiceRelations, juice->avatar, 0);
      pinatajuice::pinatajuiceRelationsAvatarRemoved(juice, relations, other, 0);
    }
  }
  _entityBodyPinataAnimalUpdateDynamicMovementAttributes(body);
}
DETIP_NATIVE(sub_8237FAA8, meUpdateForAge);

}  // namespace

// entityBodyPinataAnimalForgetActor(body, actor): the body's three watched actors cleared where they are actor, and
// for a paving slab with bodies on it, its slots in the body's paving list too.
void entityBodyPinataAnimalForgetActor(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor) {
  for (Ptr<avatar::avatarInst_s>* field : {&body->rivalTarget, &body->cheerTarget, &body->scarerAvatar}) {
    if (field->get() == actor) {
      *field = nullptr;
    }
  }
  if (actor->_pinata.tagClass != kTagClassPaving || entityAvatarPinataPavingGetLitCount(actor) == 0) {
    return;
  }
  entityBodyPinataInst_s& pinata = body->pinataBody;
  for (uint32_t i = 0; i < pinata.pavingCount; ++i) {
    if (pinata.pavingSlabs[i] == actor) {
      pinata.pavingSlabs[i] = nullptr;
    }
  }
}
DETIP_NATIVE(sub_8237FBF8, entityBodyPinataAnimalForgetActor);

namespace {

// The messages the handler reads with a payload of its own (objMsg_e; names proposed).

// 449: a feeling of love for a time (+4), for an avatar (+8).
struct entityMsgFeelingAvatar_s {
  obj::objMsg_s msg;
  float time;
  Ptr<avatar::avatarInst_s> avatar;
};

// 455: an impact: the avatar it came from (+4), its kind (+16), the player (+28) and the cursor (+32).
struct entityMsgImpact_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> other;  // +0x04
  Ptr<const ml::mlVec> pos;         // +0x08
  Ptr<avatar::avatarInst_s> part;   // +0x0C
  uint32_t kind;                    // +0x10
  uint8_t unknown_14[8];
  uint8_t player;                   // +0x1C
  uint8_t unknown_1D[3];
  Ptr<cursor::cursorInst_s> cursor;  // +0x20
};

// 457: the sickness (+4), the experience's word (+8), a flag set to say it does not apply (+12) and whether it came
// from the network (+16).
struct entityMsgSickness_s {
  obj::objMsg_s msg;
  float sickness;
  uint32_t experience;
  uint32_t notApplied;
  uint32_t fromNetwork;
};

// 489: whether the fed flag is set (+16) and the fed feeling's time (+20).
struct entityMsgFed_s {
  obj::objMsg_s msg;
  uint8_t unknown_04[12];
  uint32_t fed;
  float time;
};

// 512: a point the animal may be near.
struct entityMsgPoint_s {
  obj::objMsg_s msg;
  ml::mlVec point;
};

// 564: whether the animal is a pest (+4) and its tag (+8).
struct entityMsgPest_s {
  obj::objMsg_s msg;
  uint32_t found;
  int32_t tag;
};

// 573: an avatar to avoid on the path (+4), the position to avoid (+8, the path avoidance reads it), two more words and
// whether the body now avoids it (+28).
struct entityMsgAvoid_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  ml::mlVec pos;
  uint32_t unknown_14[2];
  uint32_t avoiding;
};

// 608: the special ability's automatic use set (+4) when the ability is the one named (+8).
struct entityMsgAbilityAuto_s {
  obj::objMsg_s msg;
  uint32_t value;
  int32_t ability;
};

// 622: the body's target group asked for.
struct entityMsgTargetGroup_s {
  obj::objMsg_s msg;
  Ptr<ds::dsHandleUnit_s> targetGroup;
};

// 349: the body's colour mode (its hit points' low byte).
struct entityMsgByte_s {
  obj::objMsg_s msg;
  uint8_t value;
};

// The feelings by their index in the feeling table, as the message pairs set and ask them.
constexpr uint32_t kFeelingDizzy = 0;
constexpr uint32_t kFeelingSick = 1;
constexpr uint32_t kFeelingAngry = 2;
constexpr uint32_t kFeelingScared = 3;
constexpr uint32_t kFeelingInLove = 4;
constexpr uint32_t kFeelingOf453 = 5;
constexpr uint32_t kFeelingOf568 = 7;
constexpr uint32_t kFeelingOf447 = 8;
constexpr uint32_t kFeelingOf565 = 10;

constexpr int32_t kEventCheckOthers = 68;   // an anim event: look for other animals of the kind
constexpr int32_t kEventProduce = 88;       // an anim event: the producer's uses reset
constexpr int32_t kEventIgnored = 59;
constexpr int32_t kHappyEventHelper = 61;
constexpr int32_t kHappyMeterPriority = 32000;
constexpr int32_t kHappiestMode = 6;
constexpr uint32_t kPlayerStatHappiest = 9104;
constexpr int32_t kJuiceOwnerShop = 15;     // pinatajuice_Owner_e of an animal still the shop's
constexpr uint32_t kJuicePropsStayAway = 0x8;
constexpr uint32_t kJuicePropsSick = 0x10;
constexpr float kForever = -1.0f;
constexpr float kSecondsPerHour = 3600.0f;

void SetFeeling(entityBodyPinataAnimalInst_s* body, uint32_t feeling, float time) {
  entityBodyPinataAnimalFeelingsSet(body, &body->_feelings, feeling, time, nullptr);
}

void GetFeeling(entityBodyPinataAnimalInst_s* body, uint32_t feeling, float* time) {
  entityBodyPinataAnimalFeelingsGet(body, &body->_feelings, feeling, time);
}

// This animal's turn of the scene's counter 5 (1 to 127, wrapping to 1), taken once.
void TakeRandomSlot(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor) {
  uint8_t* counters = PinataOf(actor->scene)->flags;
  if (body->loadBalanceKey != 0) {
    return;
  }
  body->loadBalanceKey = counters[5];
  const uint8_t next = static_cast<uint8_t>(counters[5] + 1);
  counters[5] = next;
  if (next > 127) {
    counters[5] = 1;
  }
}

// Message 163: whether the animal lives here (at home: resident unless the scene is a sub garden or it is a pest;
// elsewhere: not resident unless it is wild and its stats keep visitors), then its basic value.
void UpdateResidence(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor) {
  if (Flags(BodyOfActor(actor))[kFlagHome] != 0) {
    if (support::supportSceneIsThisASubGardenScene(actor->scene) != 0) {
      support::supportPinataMsg_Send_SetResident(actor, 0, 1);
      support::supportPinataMsg_Send_SetVisited(actor);
    } else if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
      support::supportPinataMsg_Send_SetResident(actor, 0, 1);
    } else if (IsLocal(actor)) {
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
      if ((juice->props & kJuicePropsStayAway) == 0 && !(juice != nullptr && juice->owner == kJuiceOwnerShop)) {
        support::supportPinataMsg_Send_SetResident(actor, 1, 1);
        PinataActorPart(actor)->resColBlendTimer = 0.0f;
      }
    }
  } else if (IsLocal(actor)) {
    if (actor->_pinata.tagClass != kTagClassWild || stats::statsAnimalGetKeepsVisitors(OwnStats(actor)) == 0) {
      support::supportPinataMsg_Send_SetResident(actor, 0, 1);
    }
  }
  const int32_t cost = entityBodyPinataAnimalGetBasicCost(body);
  pinatajuice::pinatajuiceSetBasicValue(JuiceOf(actor), cost);
}

// Message 457, the sickness: none for a wildcard wild animal or in a sub garden (the message's flag set to say so),
// none when the stats forbid it or the tutorial does; otherwise the sickness kept, and below a half the animal falls
// sick for a random time (the stats' range in garden hours), at a half or more it is well again; the host sends its
// health. Whether the message goes on to the pinata body comes back in passOn.
uint32_t UpdateSickness(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor, entityMsgSickness_s* msg, bool* passOn) {
  *passOn = false;
  const uint32_t mode = actor->_pinata.tagClass;
  app::appScene_s* scene = actor->scene;
  if ((mode == kTagClassWild && BodyOfActor(actor)->isWildcard != 0) || modding::variants::VariantImmune(actor, modding::variants::Immunity::kSickness)) {  // the second native only: a mod's variant
    msg->notApplied = 1;
    return 1;
  }
  if (scene != nullptr) {
    const uint32_t sub = support::supportSceneIsThisASubGardenScene(scene);
    if (sub != 0) {
      msg->notApplied = 1;
      return sub;
    }
  }
  *passOn = true;
  if (stats::statsAnimalGetNeverSick(JuiceStats(actor)) != 0) {
    return 0;
  }
  if (msg->sickness < 0.5f && support::supportPinataScriptTutorialPreventsSickness(actor->_pinata.tag, scene) != 0) {
    return 0;
  }
  if (msg->notApplied != 0) {
    return 0;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(Actor(body));
  const float sickness = msg->sickness;
  body->health = sickness;
  juice->health = sickness;
  if (body->health < 0.5f) {
    const uint32_t actorMode = actor->_pinata.tagClass;
    entityBodyPinataAnimalInst_s* pinata = BodyOfActor(actor);
    const bool heldBack = (actorMode == kTagClassWild || actorMode == kTagClassResident) && pinata != nullptr && Flags(pinata)[kFlagWantResident] == 0 && Flags(pinata)[kFlagHome] == 0;
    if (!heldBack) {
      const stats::statsCommon_s* stats = JuiceStats(actor);
      const float low = stats::statsAnimalGetSickTimeMin(stats);
      const float high = stats::statsAnimalGetSickTimeMax(stats);
      const float hours = low + (high - low) * RandomUnit();
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      const float time = (hours / garden::gardenMainGetTimeScale(garden)) * kSecondsPerHour;
      entityBodyPinataAnimalFeelingsClear(body, &body->_feelings, kFeelingDizzy, 1);
      SetFeeling(body, kFeelingSick, time);
      support::supportPinataMemoryAddExperience(actor, 4, 0, msg->experience);
    }
  } else {
    entityBodyPinataAnimalFeelingsClear(body, &body->_feelings, kFeelingSick, 1);
    Flags(body)[kFlagSick] = 0;
  }
  if (live::liveSessionInstIsHosting(0) != 0 && actor->scene != nullptr) {
    pinataactor::pinataactorNetSyncSendHealth(actor, msg->sickness, msg->fromNetwork);
  }
  return 0;
}

// Message 555: how many of the feelings the animal has (its flag set and its time running or forever).
void CountFeelings(entityBodyPinataAnimalInst_s* body, pinataactor::pinataactorMsgWords_s* msg) {
  for (uint32_t i = 0; i < kAnimalFeelings; ++i) {
    if (Flags(body)[entityBodyPinataAnimalFeelingRow(i)->flag] == 0) {
      continue;
    }
    const float time = body->_feelings.units[i].timer;
    if (time > 0.0f || time == kForever) {
      ++msg->arg[0];
    }
  }
}

// Message 627: body flag 90 set when the animal's relation with the other is of kind 1, or it is within the stats'
// distance of it.
void CheckLikes(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor, avatar::avatarInst_s* other) {
  const float distance = avatar::avatarPosGetDistanceToAvatar(actor, other);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const stats::statsCommon_s* stats = JuiceStats(actor);
  const bool near = !(distance > stats::statsAnimalGetLikesDistance(stats));
  const ds::dsList_s* relations = juice->juiceRelations.units;
  for (const uint8_t* entry = relations->base; entry < relations->top; entry += relations->blockSize) {
    const auto* unit = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(entry);
    if (unit->relative == other || unit->owner == other) {
      if (unit->type == 1) {
        Flags(body)[kFlagLikes] = 1;
        return;
      }
      break;
    }
  }
  if (near) {
    Flags(body)[kFlagLikes] = 1;
  }
}

}  // namespace

// entityBodyPinataAnimalMessageHandler(body, msg): the animal body's messages: anim events (its producer's uses reset,
// other animals checked), its scene slot, the residence check, forgetting actors, its age, its feelings set and asked,
// impacts, sickness, the questions the strategies ask about it, and the like; then the special ability's messages and
// the pinata body's handler, whose answer it returns. A message the handler answers itself returns nonzero where the
// original leaves an address in r3 (1 natively), as entityBodyPinataAnimalCheckForOtherAnimals answers, or 0.
uint32_t entityBodyPinataAnimalMessageHandler(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityBodyPinataAnimalInst_s* body = reinterpret_cast<entityBodyPinataAnimalInst_s*>(inst);
  avatar::avatarInst_s* actor = Actor(body);
  pinataactor::pinataactorMsgWords_s* words = AsMsg<pinataactor::pinataactorMsgWords_s>(msg);
  entityMsgFloat_s* value = AsMsg<entityMsgFloat_s>(msg);
  switch (msg->id) {
    case 11: {
      const actor::actorAnimEventMsg_s* event = AsMsg<actor::actorAnimEventMsg_s>(msg);
      const int32_t id = event->event->eventId;
      if (id == kEventIgnored) {
        return 1;
      }
      if (id == kEventCheckOthers) {
        if (event->phase != 0) {
          return 1;
        }
        return entityBodyPinataAnimalCheckForOtherAnimals(body);
      }
      if (id == kEventProduce) {
        if (event->phase != 0) {
          return 1;
        }
        entityBodyPinataAnimalSpecialAbility_s* ability = &body->_specialAbility;
        if (ability->hasUnlimitedUses != 0 || ability->hasSpecialAbility == 0) {
          return 1;
        }
        if (ability->hasColourDisplacement != 0) {
          entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementFadeIn);
        }
        ability->usageCount = ability->maxUses;
        return 1;
      }
      break;
    }
    case 44:
      TakeRandomSlot(body, actor);
      break;
    case 160:
    case 316:
    case 317:
      entityBodyPinataAnimalForgetActor(body, AsMsg<pinataactor::pinataactorMsgAvatar_s>(msg)->avatar);
      break;
    case 163:
      UpdateResidence(body, actor);
      break;
    case 167: {
      ds::dsHandleUnit_s* handle = body->pinataBody.landTarget;
      ds::dsHandleCompare(PinataOf(actor->scene)->targets.handleWorkspace, &handle);
      body->pinataBody.landTarget = handle;
      break;
    }
    case 173: {
      const int32_t tag = actor->_pinata.tag;
      if (tag == kTagChameleon) {
        const uint32_t colour = support::supportPinataAnimalDinosaurGetColourIndex(actor);
        support::supportPinataAnimalDinosaurSetColourIndex(actor, colour);
      } else if (tag == kTagDragon) {
        entityBodyPinataAnimalDragonApplyOverrideTextures(actor, &body->textures[kAnimalTextureDragon]);
      }
      TakeRandomSlot(body, actor);
      break;
    }
    case 255:
      value->value = actor->_pinata.age;
      break;
    case 256:
      meUpdateForAge(actor, value->value);
      break;
    case 257:
      words->arg[0] = PinataActorPart(actor)->juice.tame;
      break;
    case 258:
      Flags(body)[kFlag109] = 1;
      break;
    case 328:
      if (support::supportPinataTagIsHiredHelp(actor->_pinata.tag) != 0 && actor != AsMsg<pinataactor::pinataactorMsgAvatar_s>(msg)->avatar) {
        entityBodyPinataAddHappyMeterEvent(&body->pinataBody, &body->pinataBody._happyMeter, kHappyEventHelper, kHappyMeterPriority);
      }
      break;
    case 349:
      AsMsg<entityMsgByte_s>(msg)->value = static_cast<uint8_t>(body->_impact.hitPoints);
      break;
    case 443:
      SetFeeling(body, kFeelingDizzy, value->value);
      break;
    case 444:
      GetFeeling(body, kFeelingDizzy, value->flag == 0 ? &value->value : nullptr);
      break;
    case 445: {
      pinataactor::pinataactorMsgWords_s query{};
      query.head.id = 574;
      SendMsg(actor, &query.head);
      if (query.arg[0] == 0) {
        SetFeeling(body, kFeelingAngry, value->value);
      }
      break;
    }
    case 446:
      GetFeeling(body, kFeelingAngry, &value->value);
      break;
    case 447:
      SetFeeling(body, kFeelingOf447, value->value);
      break;
    case 448:
      GetFeeling(body, kFeelingOf447, &value->value);
      break;
    case 449: {
      const entityMsgFeelingAvatar_s* love = AsMsg<entityMsgFeelingAvatar_s>(msg);
      SetFeeling(body, kFeelingInLove, love->time);
      body->cheerTarget = love->avatar;
      break;
    }
    case 450:
      GetFeeling(body, kFeelingInLove, &value->value);
      break;
    case 451:
      SetFeeling(body, kFeelingSick, value->value);
      break;
    case 452:
      GetFeeling(body, kFeelingSick, &value->value);
      break;
    case 453:
      SetFeeling(body, kFeelingOf453, value->value);
      break;
    case 454:
      GetFeeling(body, kFeelingOf453, &value->value);
      break;
    case 455: {
      const entityMsgImpact_s* impact = AsMsg<entityMsgImpact_s>(msg);
      entityBodyPinataAnimalImpactHandleImpact(body, &body->_impact, impact->kind, impact->other, impact->player, impact->cursor);
      break;
    }
    case 457: {
      bool passOn = false;
      const uint32_t result = UpdateSickness(body, actor, AsMsg<entityMsgSickness_s>(msg), &passOn);
      if (!passOn) {
        return result;
      }
      break;
    }
    case 476:
      if (words->arg[0] != 0) {
        body->_lifecycle.mode = kLifecycleWorking;
        if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
          obj::objMsg_s pest{258};
          SendMsg(actor, &pest);
        }
      }
      break;
    case 479: {
      const uint32_t onSurface = support::supportPinataActorIsOnSurfaceWithPreference(actor, 2) == 0 ? 1u : 0u;
      for (const uint32_t slot : {1u, 2u, 3u}) {
        if (words->arg[slot] != 0) {
          words->arg[slot] = onSurface;
        }
      }
      break;
    }
    case 489: {
      entityMsgFed_s* fed = AsMsg<entityMsgFed_s>(msg);
      GetFeeling(body, kFeelingScared, &fed->time);
      fed->fed = Flags(body)[kFlagFed];
      break;
    }
    case 490: {
      const entityMsgSpadeImpact_s* scare = AsMsg<entityMsgSpadeImpact_s>(msg);
      avatar::avatarInst_s* scarer = scare->scarer;
      const uint32_t keep = scare->keep;
      SetFeeling(body, kFeelingScared, scare->time);
      if (keep == 0) {
        Flags(body)[kFlagFed] = 0;
      }
      body->scarerAvatar = scarer;
      body->scaredWp = scare->position;
      break;
    }
    case 491:
      if (stats::statsAnimalGetHasGrowth(OwnStats(actor)) != 0) {
        body->burnTimer = 0.5f;
      }
      break;
    case 510:
      body->growUpTimer = 0.0f;
      break;
    case 511:
      Flags(body)[kFlagMood] = 0;
      break;
    case 512: {
      const ml::mlVec& point = AsMsg<entityMsgPoint_s>(msg)->point;
      const float reach = stats::statsAnimalGetFarmReach(OwnStats(actor));
      ml::mlVec position;
      avatar::avatarPosGet(actor, &position);
      const float distanceSqr = DistanceSq(position, point);
      if (distanceSqr < reach * reach) {
        Flags(body)[kFlagNearPoint] = 1;
      }
      break;
    }
    case 513:
      Flags(body)[kFlagNotified] = 1;
      break;
    case 527: {
      const int32_t aggression = pinataactor::pinataactorStatsGetAggressionLevel(actor);
      const float chance = PinataOf(actor->scene)->tables.angerWeights->values[static_cast<size_t>(aggression - 1)];
      if (!(RandomUnit() > chance)) {
        Flags(body)[kFlagAggressive] = 1;
      }
      break;
    }
    case 540: {
      const entityMsgHappyMeterMode_s* change = AsMsg<entityMsgHappyMeterMode_s>(msg);
      if (actor->_pinata.tagClass == kTagClassWild) {
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
        const stats::statsCommon_s* stats = StatsOfJuice(juice);
        if (change->newMode == kHappiestMode) {
          pinatajuice::pinatajuiceSetValueMultiplier(juice, 1, stats::statsAnimalGetHappiestValue(stats));
          support::supportPinataMsg_Send_SetClearPlayerStat(kPlayerStatHappiest, 1);
        } else {
          pinatajuice::pinatajuiceSetValueMultiplier(juice, 1, 1.0f);
        }
      }
      if (actor->_pinata.tagClass == kTagClassResident && change->newMode == kHappiestMode) {
        support::supportPinataMsg_Send_SetClearPlayerStat(kPlayerStatHappiest, 1);
      }
      break;
    }
    case 544:
      Flags(body)[kFlag93] = 1;
      break;
    case 552:
      if (!(entityBodyPinataHappyMeterGetMode(&body->pinataBody) > 1)) {
        words->arg[0] = 1;
      }
      break;
    case 553:
      words->arg[0] = entityBodyPinataHappyMeterGetMode(&body->pinataBody) == kHappiestMode ? 1u : 0u;
      break;
    case 554:
      if (Flags(body)[kFlag133] != 0) {
        words->arg[0] = 1;
      }
      break;
    case 555:
      CountFeelings(body, words);
      break;
    case 557:
      support::supportPinataHelperSendHomeEarly(actor, words->arg[0] != 0 ? 2u : 0u);
      break;
    case 564: {
      const int32_t pestTag = JuiceOf(actor)->tagBeforeTransmute;
      if (pestTag != 1 && support::supportPinataTagIsPest(pestTag) != 0) {
        entityMsgPest_s* pest = AsMsg<entityMsgPest_s>(msg);
        pest->tag = pestTag;
        pest->found = 1;
      }
      break;
    }
    case 565:
      GetFeeling(body, kFeelingOf565, &value->value);
      break;
    case 566:
      SetFeeling(body, kFeelingOf565, value->value);
      break;
    case 568:
      words->arg[0] = Flags(body)[entityBodyPinataAnimalFeelingRow(kFeelingOf568)->flag];
      break;
    case 569:
      if (words->arg[0] != 0) {
        SetFeeling(body, kFeelingOf568, 0.0f);
      } else {
        entityBodyPinataAnimalFeelingsClear(body, &body->_feelings, kFeelingOf568, 1);
      }
      break;
    case 573:
      if (Flags(body)[kFlagShowIcon] != 0 && Flags(body)[kFlagOnPath] == 0) {
        entityBodyPinataInst_s* pinata = &body->pinataBody;
        const ds::dsList2_s& paths = pinata->pathList;
        entityBodyPinataPath_s* path = paths.top != paths.base ? reinterpret_cast<entityBodyPinataPath_s*>(paths.top - paths.blockSize) : nullptr;
        entityMsgAvoid_s* avoid = AsMsg<entityMsgAvoid_s>(msg);
        int32_t cache = -1;
        support::supportPinataActorPathAvoidAvatar(&pinata->pinataBody.actorBody, path, &pinata->_pathMovement, avoid->avatar, &avoid->pos, &cache);
        avoid->avoiding = pinata->_pathMovement.nextNodeIdx != -1 ? 1u : 0u;
      }
      break;
    case 579:
      Flags(body)[kFlag131] = 1;
      break;
    case 580:
      Flags(body)[kFlag132] = 1;
      break;
    case 594:
      Flags(body)[kFlag142] = 1;
      break;
    case 598: {
      support::supportPinataMsg_Send_SetHealth(actor, 1.0f, 0, 1);
      ++body->numberOfTimesHealedByDoctor;
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
      const uint32_t props = juice->props;
      const uint32_t cleared = props & ~kJuicePropsSick;
      if (cleared != props) {
        juice->props = cleared;
        if (live::liveSessionInstIsHosting(0) != 0) {
          pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, cleared);
        }
      }
      break;
    }
    case 599:
      words->arg[0] = static_cast<uint32_t>(body->numberOfTimesHealedByDoctor);
      break;
    case 608: {
      const entityMsgAbilityAuto_s* automatic = AsMsg<entityMsgAbilityAuto_s>(msg);
      if (stats::statsAnimalGetAutoAbilityId(OwnStats(Actor(body))) == automatic->ability) {
        body->_specialAbility.canUseAutomatically = automatic->value;
      }
      break;
    }
    case 622:
      AsMsg<entityMsgTargetGroup_s>(msg)->targetGroup = body->pinataBody.targetGroup;
      break;
    case 627:
      CheckLikes(body, actor, AsMsg<pinataactor::pinataactorMsgAvatar_s>(msg)->avatar);
      break;
    default:
      break;
  }
  entityBodyPinataAnimalSpecialAbilityMessage(body, msg);
  return _entityBodyPinataMessageHandler(&body->pinataBody, msg);
}
DETIP_NATIVE(sub_8237FC80, entityBodyPinataAnimalMessageHandler);

}  // namespace detip::native::entity
