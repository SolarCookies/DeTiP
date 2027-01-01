// entity_body_pinata_animal_specialability, native: an animal's special ability: its uses, its colour displacement
// modes and the producers among them: the producer's delay and its signal, the displacement's pulse and fades each
// update, and the messages that set the ability's target and the animal's readiness to produce.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_specialability.h"

#include "core/native.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/serialise/serialise.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr float kDisplacementTime = 2.5f;                     // 0x820E75DC

constexpr uint32_t kMsgProduce = 567;
constexpr uint32_t kMsgReadyCheck = 163;
constexpr uint32_t kMsgReadyIfProducing = 173;
constexpr int32_t kLifecycleOldAged = 3;

// A resident or wild animal whose body has its want resident flag clear (a body without one counts as set).
bool IsHeldBack(avatar::avatarInst_s* actor) {
  const uint32_t mode = actor->_pinata.tagClass;
  if (mode != kTagClassWild && mode != kTagClassResident) {
    return false;
  }
  entityBodyPinataAnimalInst_s* pinata = BodyOfActor(actor);
  return pinata != nullptr && Flags(pinata)[kFlagWantResident] == 0;
}

}  // namespace

// meSetDisplacementMode(ability, mode): the colour displacement's mode set, with its blend and timers: 1 fully on for
// a while, 2 off, 3 off with its timer running, 4 a fade out from the current blend (straight to off when there is
// none).
void entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(entityBodyPinataAnimalSpecialAbility_s* ability, int32_t mode) {
  if (ability->displacementMode == mode) {
    return;
  }
  for (;;) {
    ability->displacementMode = mode;
    switch (mode) {
      case kDisplacementPulse:
        ability->displacementOnOffTimer = 0.0f;
        ability->displacementPulseTimer = kDisplacementTime;
        ability->displacementBlend = 1.0f;
        return;
      case kDisplacementOff:
        ability->displacementOnOffTimer = 0.0f;
        ability->displacementBlend = 0.0f;
        return;
      case kDisplacementFadeIn:
        ability->displacementBlend = 0.0f;
        ability->displacementOnOffTimer = kDisplacementTime;
        return;
      case kDisplacementFadeOut: {
        const float blend = ability->displacementBlend;
        ability->displacementPulseStartingBlend = blend;
        if (blend > 0.0f) {
          ability->displacementOnOffTimer = kDisplacementTime;
          ability->displacementBlend = 1.0f;
          return;
        }
        if (ability->displacementMode == kDisplacementOff) {
          return;
        }
        mode = kDisplacementOff;
        break;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_82381DC0, entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode);

// entityBodyPinataAnimalSpecialAbility_Serialise(stream, specialAbility): the specialAbility (60 bytes):
// hasSpecialAbility, hasUnlimitedUses, maxUses, usageCount, canUseAutomatically, displacementMode,
// hasColourDisplacement, displacementBlend, displacementOnOffTimer, displacementPulseStartingBlend,
// displacementPulseTimer, potentialTarget, delayTimer, isProducer, canProduceNow.
int32_t entityBodyPinataAnimalSpecialAbility_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalSpecialAbility_s* specialAbility) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalSpecialAbility_s>(stream);
  RWBool(stream, &specialAbility->hasSpecialAbility, "hasSpecialAbility");
  RWBool(stream, &specialAbility->hasUnlimitedUses, "hasUnlimitedUses");
  RWInt(stream, &specialAbility->maxUses, "maxUses");
  RWInt(stream, &specialAbility->usageCount, "usageCount");
  RWBool(stream, &specialAbility->canUseAutomatically, "canUseAutomatically");
  RWIntLeaveSuccess(stream, &specialAbility->displacementMode, "displacementMode");
  RWBool(stream, &specialAbility->hasColourDisplacement, "hasColourDisplacement");
  RWFloat(stream, &specialAbility->displacementBlend, "displacementBlend");
  RWFloat(stream, &specialAbility->displacementOnOffTimer, "displacementOnOffTimer");
  RWFloat(stream, &specialAbility->displacementPulseStartingBlend, "displacementPulseStartingBlend");
  RWFloat(stream, &specialAbility->displacementPulseTimer, "displacementPulseTimer");
  RWPointer(stream, &specialAbility->potentialTarget, "potentialTarget");
  RWFloat(stream, &specialAbility->delayTimer, "delayTimer");
  RWBool(stream, &specialAbility->isProducer, "isProducer");
  RWBool(stream, &specialAbility->canProduceNow, "canProduceNow");
  return 1;
}
DETIP_NATIVE(sub_82381E98, entityBodyPinataAnimalSpecialAbility_Serialise);

// entityBodyPinataAnimalSpecialAbilityPreAnimUpdate(body): a producer's delay counted down, then (when the animal can
// produce) the produce message sent to it; the colour displacement's mode run: 1 a pulse of 2.5 seconds (and to mode 4
// when the stats show displacements and it is not ready, or it is held back), 2 off (to 3 when ready and shown), 3
// fading in and 4 fading out over their timers.
void entityBodyPinataAnimalSpecialAbilityPreAnimUpdate(entityBodyPinataAnimalInst_s* body) {
  entityBodyPinataAnimalSpecialAbility_s* ability = &body->_specialAbility;
  avatar::avatarInst_s* actor = Actor(body);
  if (ability->hasSpecialAbility == 0) {
    return;
  }
  if (ability->isProducer != 0 && body->readyToProduce == 0 && ability->canUseAutomatically != 0 && ability->potentialTarget == nullptr && BodyOfActor(actor)->_specialAbility.canProduceNow == 0) {
    if (IsSet(ability->delayTimer)) {
      RunDown(ability->delayTimer, actor);
    }
    if (!(ability->delayTimer > 0.0f) && !IsHeldBack(actor) && support::supportPinataSpecialAbilityCanProduceRequirementsCheck(actor, 1) != 0) {
      obj::objMsg_s msg{kMsgProduce};
      SendMsg(actor, &msg);
    }
  }
  if (ability->hasColourDisplacement == 0) {
    return;
  }
  switch (ability->displacementMode) {
    case kDisplacementPulse: {
      if (IsSet(ability->displacementPulseTimer) && RunDown(ability->displacementPulseTimer, actor) == 0.0f) {
        ability->displacementPulseTimer = kDisplacementTime;
      }
      const float phase = ml::mlMap(ability->displacementPulseTimer, kDisplacementTime, 0.0f, 0.0f, ml::kTwoPi);
      const float cosine = math::mathCos(phase);
      ability->displacementBlend = 1.0f - (0.5f - cosine * 0.5f);
      if (body->readyToProduce == 0 && stats::statsAnimalGetShowsDisplacements(OwnStats(actor)) != 0) {
        entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementFadeOut);
      }
      if (IsHeldBack(actor)) {
        entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementFadeOut);
      }
      return;
    }
    case kDisplacementOff:
      if (body->readyToProduce != 0 && stats::statsAnimalGetShowsDisplacements(OwnStats(actor)) != 0) {
        entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementFadeIn);
      }
      return;
    case kDisplacementFadeIn:
      if (IsSet(ability->displacementOnOffTimer) && RunDown(ability->displacementOnOffTimer, actor) == 0.0f) {
        entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementPulse);
        return;
      }
      ability->displacementBlend = ml::mlMap(ability->displacementOnOffTimer, kDisplacementTime, 0.0f, 0.0f, 1.0f);
      return;
    case kDisplacementFadeOut:
      if (IsSet(ability->displacementOnOffTimer) && RunDown(ability->displacementOnOffTimer, actor) == 0.0f) {
        entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementOff);
        return;
      }
      ability->displacementBlend = ml::mlMap(ability->displacementOnOffTimer, kDisplacementTime, 0.0f, ability->displacementPulseStartingBlend, 0.0f);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82381538, entityBodyPinataAnimalSpecialAbilityPreAnimUpdate);

// entityBodyPinataAnimalSpecialAbilityMessage(body, msg): the special ability's messages: its produce signal (the
// target becomes the animal itself), the readiness checks (on the host, ready when grown, not old aged, its stats
// producing and it is not held back, then the produce message; on a client as the body says), and the messages that
// pick or drop the ability's target (only when it can be used automatically).
void entityBodyPinataAnimalSpecialAbilityMessage(entityBodyPinataAnimalInst_s* body, obj::objMsg_s* msg) {
  if (body->_specialAbility.hasSpecialAbility == 0) {
    return;
  }
  entityBodyPinataAnimalSpecialAbility_s* ability = &body->_specialAbility;
  const uint32_t id = msg->id;
  if (id == kMsgProduce) {
    avatar::avatarInst_s* actor = Actor(body);
    ability->potentialTarget = actor;
    BodyOfActor(actor)->_specialAbility.canProduceNow = 1;
  } else if (id == kMsgReadyIfProducing) {
    avatar::avatarInst_s* actor = Actor(body);
    if (BodyOfActor(actor)->readyToProduce != 0) {
      support::supportPinataAnimalSetReadyToProduce(actor, 1);
    }
  } else if (id == kMsgReadyCheck) {
    avatar::avatarInst_s* actor = Actor(body);
    const stats::statsCommon_s* stats = OwnStats(actor);
    const bool notGrown = actor->_pinata.isMature == 0;
    const uint32_t mode = actor->_pinata.tagClass;
    uint32_t allowed = 1;
    if (mode == kTagClassWild || mode == kTagClassResident) {
      entityBodyPinataAnimalInst_s* pinata = BodyOfActor(actor);
      if (pinata != nullptr) {
        allowed = Flags(pinata)[kFlagWantResident];
      }
    }
    if (live::liveSessionInstIsClient(0) != 0) {
      const uint32_t ready = BodyOfActor(actor)->readyToProduce != 0 ? 1u : 0u;
      support::supportPinataAnimalSetReadyToProduce(actor, ready);
    } else if (!notGrown && BodyOfActor(actor)->_lifecycle.mode != kLifecycleOldAged && stats::statsAnimalGetCanProduce(stats) != 0 && allowed != 0) {
      support::supportPinataAnimalSetReadyToProduce(actor, 1);
      obj::objMsg_s produce{kMsgProduce};
      SendMsg(actor, &produce);
    } else {
      support::supportPinataAnimalSetReadyToProduce(actor, 0);
    }
  }
  if (ability->canUseAutomatically == 0) {
    return;
  }
  const avatar::avatarInst_s* target = ability->potentialTarget;
  switch (msg->id) {
    case 160:
    case 316:
    case 317:
      if (target == AsMsg<pinataactor::pinataactorMsgAvatar_s>(msg)->avatar) {
        ability->potentialTarget = nullptr;
      }
      return;
    case 327: {
      avatar::avatarInst_s* actor = Actor(body);
      const entityMsgAvatarFlag_s* fit = AsMsg<entityMsgAvatarFlag_s>(msg);
      avatar::avatarInst_s* other = fit->avatar;
      if (live::liveSessionInstIsClient(0) != 0) {
        return;
      }
      if (fit->flag != 0) {
        if (support::supportPinataSpecialAbilityIsTargetSuitable(actor, other) != 0) {
          ability->potentialTarget = other;
        }
      } else if (ability->potentialTarget == other) {
        ability->potentialTarget = nullptr;
      }
      return;
    }
    case 331:
    case 333:
    case 334: {
      const int32_t wanted = msg->id == 331 ? 6 : (msg->id == 333 ? 7 : 8);
      if (support::supportPinataSpecialAbilityGetAbilityId(Actor(body)) == wanted) {
        ability->potentialTarget = AsMsg<pinataactor::pinataactorMsgAvatar_s>(msg)->avatar;
      }
      return;
    }
    case 332: {
      const actor::actorMsgAvatars_s* pair = AsMsg<actor::actorMsgAvatars_s>(msg);
      if (target == pair->avatar || target == pair->other) {
        ability->potentialTarget = nullptr;
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82381890, entityBodyPinataAnimalSpecialAbilityMessage);

}  // namespace detip::native::entity
