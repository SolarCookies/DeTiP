// pinataactor_body_message, native: the pinata body's message handler: the body flag queries and switches the pinata
// code sends its body, the happy and sweet and sour meter events, the push the body takes, its model's reload, and the
// rest handed to the actor body's handler.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::pinataactor {

namespace {

// The messages the pinata body handles.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgModelChanged = 37;
constexpr uint32_t kMsgInsertedInScene = 44;
constexpr uint32_t kMsgPushOut = 89;
constexpr uint32_t kMsgSetTargetIfTarget = 159;
constexpr uint32_t kMsgClearTargetIfTarget = 160;
constexpr uint32_t kMsgTakeSceneId = 173;
constexpr uint32_t kMsgPush = 203;
constexpr uint32_t kMsgCallMethod = 459;
constexpr uint32_t kMsgSetShown = 476;
constexpr uint32_t kMsgGetFlag27 = 477;
constexpr uint32_t kMsgSetFlag27 = 478;
constexpr uint32_t kMsgSetFlag92 = 483;
constexpr uint32_t kMsgClearFlag61 = 496;
constexpr uint32_t kMsgSetFlag60 = 505;
constexpr uint32_t kMsgGetFlag60 = 506;
constexpr uint32_t kMsgGetFlag68 = 507;
constexpr uint32_t kMsgSetFlag68 = 508;
constexpr uint32_t kMsgGetStateBits = 509;
constexpr uint32_t kMsgSetFlag81 = 516;
constexpr uint32_t kMsgAddHappyEvent = 517;
constexpr uint32_t kMsgRemoveHappyEvent = 518;
constexpr uint32_t kMsgAddSweetNSourEvent = 519;
constexpr uint32_t kMsgRemoveSweetNSourEvent = 520;
constexpr uint32_t kMsgClearIfBusy = 521;
constexpr uint32_t kMsgOrFlag63 = 526;
constexpr uint32_t kMsgGetFlag11 = 532;
constexpr uint32_t kMsgSetFlag95 = 533;
constexpr uint32_t kMsgGetFlag5 = 545;
constexpr uint32_t kMsgSetFlag149 = 597;
constexpr uint32_t kMsgGetFlag74 = 621;
constexpr uint32_t kMsgGetFlag82 = 623;
constexpr uint32_t kMsgAvailableForInteraction = 624;
constexpr uint32_t kMsgAvailableForCursor = 625;
constexpr uint32_t kMsgSetFlag36 = 634;

// The callouts a sweet and sour event makes the pinata say: a good one and a bad one.
constexpr int32_t kCalloutSweet = 98;
constexpr int32_t kCalloutSour = 97;

// A meter event's size as the removal walks the events, and the event value that asks for the meter's own value.
constexpr uint32_t kEventSize = 12;
constexpr int32_t kKeepEventValue = 32000;

// The highest id the scene's body counter gives before it wraps back to 1.
constexpr uint8_t kSceneIdMax = 127;

constexpr float kMaxPushScale = 50.0f;  // 0x820E74EC

// The words of the messages after their id: a value and a second word (a flag query or switch, a meter event and its
// value, the interaction query's answer and whether busy is allowed).
struct ValueMsg_s {
  obj::objMsg_s msg;
  uint32_t value;
  uint32_t second;
};

// The target messages: the avatar the body may target, and the one it targets instead.
struct TargetMsg_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> target;
  Ptr<avatar::avatarInst_s> replacement;
};

// The push message: the vector the body is pushed by.
struct PushMsg_s {
  obj::objMsg_s msg;
  ml::mlVec push;
};

// The parent handler, the actor body's. Returns its answer.
uint32_t ActorBodyHandles(pinataactorBodyInst_s* body, obj::objMsg_s* msg) {
  return actor::_actorBodyMessageHandler(AsActorBody(body), msg);
}

uint8_t FlagValue(const ValueMsg_s* msg) {
  return msg->value != 0 ? 1 : 0;
}

// An event of a meter's dsList2_s removed by id (the blocks after it moved down, the list one shorter), then the meter
// recalculated when any was. Retail quirk: the walk steps 12 bytes but removes the list's block size. Returns the
// recalculation's answer, 0 when nothing was removed.
uint32_t RemoveEvents(pinataactorBodyInst_s* body, entity::entityHappyMeter_s* meter, int32_t id, void (*recalc)(const void*, entity::entityHappyMeter_s*)) {
  ds::dsList2_s* events = reinterpret_cast<ds::dsList2_s*>(meter);
  bool removed = false;
  uint8_t* event = events->base;
  uint8_t* top = events->top;
  while (event < top) {
    int32_t eventId;
    std::memcpy(&eventId, event, sizeof(eventId));
    if (eventId != id) {
      event += kEventSize;
      continue;
    }
    const uint32_t blockSize = events->blockSize;
    uint8_t* last = events->top.get() - blockSize;
    if (event < last) {
      std::memmove(event, event + blockSize, static_cast<size_t>(last - event));
    }
    events->listSize = static_cast<uint16_t>(events->listSize + 0xFFFFu);
    top = events->top.get() - events->blockSize;
    events->top = top;
    removed = true;
  }
  if (!removed) {
    return 0;
  }
  recalc(ActorOfBody(body), meter);
  return 0;
}

// The scene's body counter given to the body the first time (wrapping from 127 back to 1). The original works out the
// counter's address before it tests the body's id; natively the scene is only reached when the id is taken.
void TakeSceneId(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor) {
  if (body->sceneId != 0) {
    return;
  }
  uint8_t* counter = scene::scenePinataGetBodyIdCounter(app::appSceneGetPinata(avatar::avatarInstGetScene(actor)));
  body->sceneId = *counter;
  const uint8_t next = static_cast<uint8_t>(*counter + 1);
  *counter = next;
  if (next > kSceneIdMax) {
    *counter = 1;
  }
}

// The push added to the body's wanted position, its length limited to the actor's step times 50.
void Push(pinataactorBodyInst_s* body, const PushMsg_s* msg) {
  ml::mlVec push = msg->push;
  const float limit = avatar::avatarInstGetTimerSecs(ActorOfBody(body)) * kMaxPushScale;
  if (Length(push) > limit) {
    ml::mlVecMeSetLength(&push, limit);
  }
  body->actorBody.position.wanted += push;
}

// Message 519: a sweet and sour event added (unless flag 77 blocks it) with its value (the meter's own for 32000),
// and the pinata calls out 98 for a good one, 97 for a bad one.
uint32_t AddSweetNSourEvent(pinataactorBodyInst_s* body, const ValueMsg_s* msg) {
  const int32_t value = static_cast<int32_t>(msg->second);
  const uint32_t event = msg->value;
  if (body->flags[77] != 0) {
    return 0;
  }
  avatar::avatarInst_s* actor = ActorOfBody(body);
  int32_t amount = support::supportPinataSweetNSourMeterGetEventValue(avatar::avatarInstGetTag(actor), event);
  if (value != kKeepEventValue) {
    amount = value;
  }
  // entityBodyPinata_meFixupEventList returns nothing; the original passes on what its r3 held, natively 0.
  entity::entityBodyPinata_meFixupEventList(actor, entity::entityBodyGetSweetNSourMeter(AsEntityBody(body)), event, amount);
  if (amount > 0) {
    return static_cast<uint32_t>(avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(actor), kCalloutSweet, nullptr, nullptr, actor, actor));
  }
  if (amount < 0) {
    return static_cast<uint32_t>(avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(actor), kCalloutSour, nullptr, nullptr, actor, actor));
  }
  return 0;
}

// Message 624: whether the pinata is available for interaction: on this box no when flag 88 is set, when it is busy
// (flag 52, unless the asker allows it and flag 5 is clear), when it cannot interact, when flag 116 is set or when it
// is a decoy; otherwise the actor body answers. On the other box the live answer.
uint32_t AvailableForInteraction(pinataactorBodyInst_s* body, ValueMsg_s* msg, avatar::avatarInst_s* actor) {
  const uint32_t local = LocalAnswer(actor::AsObj(actor));
  if (!IsLocalAnswer(local)) {
    msg->value = body->availableForInteractionUseOnlyForLive;
    return local;
  }
  uint8_t busy = body->flags[52];
  if (msg->second != 0 && body->flags[5] != 0) {
    busy = 0;
  }
  if (body->flags[88] != 0 || busy != 0) {
    msg->value = 0;
    return local;
  }
  const uint32_t possible = pinataobj::pinataobjGetInteractionPossible(actor);
  if (possible == 0 || body->flags[116] != 0) {
    msg->value = 0;
    return possible;
  }
  const uint32_t decoy = support::supportPinataObjIsDecoy(actor);
  if (decoy == 0) {
    return ActorBodyHandles(body, &msg->msg);
  }
  msg->value = 0;
  return decoy;
}

// Message 625: whether the cursor may interact with the pinata: on this box no when flag 88 or 11 is set, when flag
// 52 is set without flag 5, when it cannot interact or when flag 116 is set; otherwise the actor body answers. On the
// other box the live answer.
uint32_t AvailableForCursor(pinataactorBodyInst_s* body, ValueMsg_s* msg, avatar::avatarInst_s* actor) {
  const uint32_t local = LocalAnswer(actor::AsObj(actor));
  if (!IsLocalAnswer(local)) {
    msg->value = body->availableForCursorInteractionUseOnlyForLive;
    return local;
  }
  if (body->flags[88] != 0 || body->flags[11] != 0 || (body->flags[52] != 0 && body->flags[5] == 0)) {
    msg->value = 0;
    return local;
  }
  const uint32_t possible = pinataobj::pinataobjGetInteractionPossible(actor);
  if (possible == 0) {
    msg->value = 0;
    return possible;
  }
  if (body->flags[116] == 0) {
    return ActorBodyHandles(body, &msg->msg);
  }
  msg->value = 0;
  return possible;
}

}  // namespace

// _pinataactorBodyMessageHandler(body, msg): the pinata body's messages (flag queries answer in the message's first
// word, switches set a flag byte), anything else the actor body's. The original returns whatever its path's last call
// left; natively a path returns its last call's answer where one means something, else 0.
uint32_t _pinataactorBodyMessageHandler(pinataactorBodyInst_s* body, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  ValueMsg_s* value = reinterpret_cast<ValueMsg_s*>(msg);
  uint8_t* flags = body->flags;
  switch (msg->id) {
    case kMsgAnimEvent:
      pinataactorBodyAnimEventHandler(body, msg);
      return ActorBodyHandles(body, msg);
    case kMsgModelChanged: {
      pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
      const char* aid = avatar::avatarModelGetDbModelAid(actor);
      *avatar::avatarInstGetHitIgnore(actor) = 0;
      *avatar::avatarInstGetHitIgnore(actor) = 0;
      avatar::avatarHit_meInitialiseHits(actor);
      avatar::avatarExtentReset(actor);
      pinataactorBody_meDestroyCylinders(body);
      pinataactorBody_meInitialiseCylinders(body);
      const int32_t version = pinatajuice::pinatajuiceSetModelVersion(aid);
      juice->modelVersionId = version;
      return static_cast<uint32_t>(version);
    }
    case kMsgInsertedInScene:
      ActorBodyHandles(body, msg);
      if (body->actorBody._hit.hitResolverDisabled == 0) {
        pinataactorBodyResolveHitsSceneInsertionPushOut(body);
      }
      pinataactorBodyUpdateResidency(body);
      TakeSceneId(body, actor);
      return 0;
    case kMsgPushOut:
      if (body->actorBody._hit.hitResolverDisabled == 0) {
        pinataactorBodyResolveHitsSceneInsertionPushOut(body);
      }
      return 0;
    case kMsgTakeSceneId:
      TakeSceneId(body, actor);
      return 0;
    case kMsgClearTargetIfTarget: {
      const TargetMsg_s* target = reinterpret_cast<const TargetMsg_s*>(msg);
      if (target->target == body->targetAvatar) {
        body->targetAvatar = nullptr;
      }
      return ActorBodyHandles(body, msg);
    }
    case kMsgSetTargetIfTarget: {
      const TargetMsg_s* target = reinterpret_cast<const TargetMsg_s*>(msg);
      if (target->target == body->targetAvatar) {
        body->targetAvatar = target->replacement;
      }
      return 0;
    }
    case kMsgPush:
      Push(body, reinterpret_cast<const PushMsg_s*>(msg));
      return 0;
    case kMsgCallMethod: {
      // The body's own move query (its table's getMovePosRot slot) with the message's five arguments.
      pinataactorBodyCallMethodMsg_s* call = reinterpret_cast<pinataactorBodyCallMethodMsg_s*>(msg);
      const pinataactorBodyFunc_s* funcs = actor::FuncsOf<pinataactorBodyFunc_s>(actor::AsObj(AsActorBody(body)));
      const uint32_t result = funcs->getMovePosRot(AsActorBody(body), call->args[0], call->args[1], call->args[2], call->args[3], call->args[4]);
      call->result = result;
      return result;
    }
    case kMsgSetShown:
      AsPinataBody(ActorBodyOf(actor))->flags[73] = 1;
      flags[80] = FlagValue(value);
      return 0;
    case kMsgGetFlag27:
      value->value = flags[27];
      return 0;
    case kMsgSetFlag27:
      flags[27] = FlagValue(value);
      return 0;
    case kMsgSetFlag92:
      flags[92] = 1;
      return 0;
    case kMsgClearFlag61:
      flags[61] = 0;
      return 0;
    case kMsgSetFlag60:
      flags[60] = FlagValue(value);
      return 0;
    case kMsgGetFlag60:
      value->value = flags[60];
      return 0;
    case kMsgGetFlag68:
      value->value = flags[68];
      return 0;
    case kMsgSetFlag68:
      flags[68] = FlagValue(value);
      return 0;
    case kMsgGetStateBits:
      if (flags[69] != 0) {
        value->value |= 1u;
      }
      if (flags[54] != 0) {
        value->value |= 2u;
      }
      if (flags[83] != 0) {
        value->value |= 4u;
      }
      return 0;
    case kMsgSetFlag81:
      flags[81] = 1;
      return 0;
    case kMsgAddHappyEvent:
      entity::entityBodyPinataAddHappyMeterEvent(AsEntityBody(body), entity::entityBodyGetHappyMeter(AsEntityBody(body)), value->value, value->second);
      return 0;
    case kMsgRemoveHappyEvent:
      return RemoveEvents(body, entity::entityBodyGetHappyMeter(AsEntityBody(body)), static_cast<int32_t>(value->value), entity::meRecalcHappyMeterValue);
    case kMsgAddSweetNSourEvent:
      return AddSweetNSourEvent(body, value);
    case kMsgRemoveSweetNSourEvent:
      return RemoveEvents(body, entity::entityBodyGetSweetNSourMeter(AsEntityBody(body)), static_cast<int32_t>(value->value), entity::meRecalcSweetNSourMeterValue);
    case kMsgClearIfBusy:
      if (flags[8] != 0) {
        value->value = 0;
      }
      if (flags[26] != 0) {
        value->value = 0;
      }
      if (flags[11] != 0) {
        value->value = 0;
      }
      return 0;
    case kMsgOrFlag63:
      value->value |= static_cast<uint32_t>(flags[63]);
      return 0;
    case kMsgGetFlag11:
      value->value = flags[11];
      return 0;
    case kMsgSetFlag95:
      flags[95] = 1;
      return 0;
    case kMsgGetFlag5:
      value->value = flags[5];
      return 0;
    case kMsgSetFlag149:
      flags[149] = 1;
      return 0;
    case kMsgGetFlag74:
      value->value = flags[74];
      return 0;
    case kMsgGetFlag82:
      if (flags[82] != 0) {
        value->value = 1;
      }
      return 0;
    case kMsgAvailableForInteraction:
      return AvailableForInteraction(body, value, actor);
    case kMsgAvailableForCursor:
      return AvailableForCursor(body, value, actor);
    case kMsgSetFlag36:
      flags[36] = 1;
      return 0;
    default:
      return ActorBodyHandles(body, msg);
  }
}
DETIP_NATIVE(sub_82502420, _pinataactorBodyMessageHandler);

}  // namespace detip::native::pinataactor
