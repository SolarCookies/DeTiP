// entity_state_pinata_sleep, native: the sleep state: a pinata sleeps (paddling in water), twitches and shows its zeds.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_aid.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_sleep.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kNoEmitter = 0xFFFFFFFFu;

// actorBodyFlag 37, set while the pinata sleeps: bit 5 of the actor body flag bytes' fifth.
constexpr uint32_t kSleepFlagByte = 4;
constexpr uint8_t kSleepFlagBit = 0x20;

// The pinata body flag bytes the state reads (pinataactorBodyInst_s flags, from +0x410).
constexpr uint32_t kFlagOnPerch = 5;      // +0x415
constexpr uint32_t kFlagAsleep = 0x14;    // +0x424
constexpr uint32_t kFlagOnPath = 0x34;    // +0x444

// The stats tag of a pinata whose juice flag at +0x190 sleeping raises.
constexpr int32_t kStatsTagSlept = 53;

// The garden model's sleep switch (glModelSetSwitchState(model, 36, 1), inlined): switch 36's two bits are the low
// ones of the switch states' tenth byte.
constexpr uint32_t kSleepSwitchByte = 9;
constexpr uint8_t kSleepSwitchMask = 0xFC;

constexpr uint32_t kLocatorZed = 26;
constexpr uint32_t kMsgAvatarRemoved = 167;  // the zeds go with it

constexpr const char* kNameSleepTwitch = "sleeptwitch";
constexpr const char* kNamePaddleSleepTwitch = "paddlesleeptwitch";
constexpr const char* kNamePaddleSleep = "paddlesleep";
constexpr const char* kNameEmpty = "";

// The transitions and buttons the sleep state answers a transition message with.
constexpr uint32_t kTransitionWake = 67;
constexpr uint32_t kTransitionQuery = 93;
constexpr uint32_t kTransitionStand = 125;
constexpr uint32_t kTransitionPerch = 66;
constexpr int32_t kButtonWake = 49154;
constexpr int32_t kButtonPerch = 16390;

// The serialise node type of an assetId_s.
constexpr uint32_t kNodeAssetId = 1002;

// The sleep state's table (0x83EDDC30) and its ready byte (0x83EDDCE0).
actor::ClassFuncTable<actor::actorStateFunc_s>& SleepFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataSleepInst_s* SleepOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataSleepInst_s*>(inst);
}

// The zeds' emitter let go, when there is one.
void ReleaseZeds(entityStatePinataSleepInst_s* state, avatar::avatarInst_s* actor) {
  const uint32_t emitter = state->zedsEmitter;
  if (emitter != kNoEmitter) {
    avatar::avatarEmitterReleaseFromRef(actor, emitter);
    state->zedsEmitter = kNoEmitter;
  }
}

}  // namespace

// entityStatePinataSleep_meGetSize(sizeInfo): the sizes of a sleep state and of its parameters (320 and 352 bytes on
// the guest).
void entityStatePinataSleep_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataSleepInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataSleepParams_s);
}
DETIP_NATIVE(sub_8242CF00, entityStatePinataSleep_meGetSize);

// entityStatePinataSleepClassFuncGet(): the sleep state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataSleepClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = SleepFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataSleep_meGetSize;
    funcs->obj.constructor = entityStatePinataSleep_meInstConstruct;
    funcs->obj.destructor = entityStatePinataSleep_meInstDestruct;
    funcs->obj.message = entityStatePinataSleep_meInstMessage;
    funcs->preAnim = entityStatePinataSleep_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8242CF18, entityStatePinataSleepClassFuncGet);

// entityStatePinataSleep_meInitNextTwitch(state): a random delay to the next twitch, a random twitch anim and its label
// (the paddling twitches in water).
void entityStatePinataSleep_meInitNextTwitch(entityStatePinataSleepInst_s* state) {
  state->twitchTimer = support::supportPinataActorStateAnimRandomGetTime(state->twitchMinDelay, state->twitchMaxDelay);
  const int32_t index = support::supportPinataActorStateAnimRandomGetNew(state->numTwitches, &state->twitchCounter, 0);
  const char* twitch = state->isInWater != 0 ? kNamePaddleSleepTwitch : kNameSleepTwitch;
  state->twitchIndex = index;
  avatar::avatarAnimTableGetLabel(twitch, index, kNameEmpty, state->twitchLabel);
}
DETIP_NATIVE(sub_8242CFA8, entityStatePinataSleep_meInitNextTwitch);

// entityStatePinataSleep_meInstConstruct(inst, params, fromStream): a new sleep state takes its twitch delays and its
// anims (the paddling sleep in water, when the body has it), times the first twitch, finds the zeds' locator and
// effect (none without either), marks the body asleep (both flags, look at off) and notes a body on a path; a garden
// pinata whose stats' tag is 53 raises its juice's flag at +0x190. The garden model's sleep switch is turned on either
// way. Always succeeds.
int32_t entityStatePinataSleep_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataSleepInst_s* state = SleepOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  avatar::avatarInst_s* actor = BodyActor(body);
  if (fromStream == 0) {
    const auto* own = reinterpret_cast<const entityStatePinataSleepParams_s*>(params);
    state->twitchMinDelay = own->twitchMinDelay;
    state->isInWater = 0;
    state->twitchMaxDelay = own->twitchMaxDelay;
    const char* twitch = kNameSleepTwitch;
    if (actorBody->_hit.water.isUnderWater != 0 && actor::actorBodyAnimGetAnimTableEntry(actorBody, kNamePaddleSleep) != nullptr) {
      libcmt::strncpy_s(state->anim2Stand.animLabel, kAnim2StandLabelSize, kNamePaddleSleep, kAnim2StandLabelSize - 1);
      state->isInWater = 1;
      twitch = kNamePaddleSleepTwitch;
    }
    // supportPinataActorStateAnimRandomSetup, inlined (its counter's address is never null).
    state->numTwitches = avatar::avatarAnimTableGetAnimCount(actor, twitch);
    state->twitchCounter = 1;
    if (state->numTwitches > 0) {
      entityStatePinataSleep_meInitNextTwitch(state);
    }
    state->zedsEmitter = kNoEmitter;
    const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(actor, kLocatorZed);
    const uint16_t zedLocator = static_cast<uint16_t>(locator != nullptr ? kLocatorZed : 0u);
    state->zedLocator = zedLocator;
    if (zedLocator != 0) {
      // statsActorCommonGetSleepAid(pinataobjGetStats(actor)), inlined; no zeds without an effect.
      const uint8_t* source = stats::statsActorCommonGetSleepAid(JuiceStats(actor));
      if (state->zedsAid != source) {
        std::memcpy(state->zedsAid, source, kSleepAidSize);
      }
      if (!asset::AidIsSet(state->zedsAid)) {
        state->zedLocator = 0;
      }
    }
    uint8_t* flags = actor::BodyFlags(actorBody);
    flags[kSleepFlagByte] = static_cast<uint8_t>(flags[kSleepFlagByte] | kSleepFlagBit);
    BodyFlag(body, kFlagAsleep) = 1;
    AddLookAtDisables(actorBody, 1);
    if (BodyFlag(body, kFlagOnPath) != 0) {
      state->hitResolverDisabled = 1;
    }
    if (actor->_pinata.tagClass == 0) {
      if (ActorStats(actor)->ownTag == kStatsTagSlept) {  // read without a null check, as the original does
        JuiceOf(actor)->floaticons.isBaseJointOverrideActive = 1;
      }
    }
    state->mode = kSleepModeNormal;
  }
  uint8_t& sleepSwitch = gl::glModelGetSwitchStates(actor->_model.draw)[kSleepSwitchByte];
  sleepSwitch = static_cast<uint8_t>((sleepSwitch & kSleepSwitchMask) | 1);
  return 1;
}
DETIP_NATIVE(sub_8242D030, entityStatePinataSleep_meInstConstruct);

// entityStatePinataSleep_meInstDestruct(inst): the body awake again (both flags, look at back on), the zeds stopped, the
// garden model's sleep switch off and the juice's flag at +0x190 dropped.
void entityStatePinataSleep_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataSleepInst_s* state = SleepOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  uint8_t* flags = actor::BodyFlags(actorBody);
  avatar::avatarInst_s* actor = BodyActor(body);
  flags[kSleepFlagByte] = static_cast<uint8_t>(flags[kSleepFlagByte] & ~kSleepFlagBit);
  BodyFlag(body, kFlagAsleep) = 0;
  AddLookAtDisables(actorBody, 0xFF);
  ReleaseZeds(state, actor);
  uint8_t& sleepSwitch = gl::glModelGetSwitchStates(actor->_model.draw)[kSleepSwitchByte];
  sleepSwitch = static_cast<uint8_t>(sleepSwitch & kSleepSwitchMask);
  JuiceOf(actor)->floaticons.isBaseJointOverrideActive = 0;
}
DETIP_NATIVE(sub_8242D258, entityStatePinataSleep_meInstDestruct);

// entityStatePinataSleep_meInstPreAnim(state, pad): the anim to stand state's pre anim step (inlined), the wanted
// rotation cleared again but the yaw, then the twitches and the zeds.
void entityStatePinataSleep_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  auto* own = reinterpret_cast<entityStatePinataSleepInst_s*>(state);
  entityBodyPinataInst_s* body = StateBody(state);
  PreAnimStep(&own->anim2Stand, pad);
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(ActorBodyOf(body));
  entityStatePinataSleep_meUpdateAnimation(own, body);
}
DETIP_NATIVE(sub_8242D300, entityStatePinataSleep_meInstPreAnim);

// entityStatePinataSleep_meProcessTransitionMsg(state, msg): the buttons of a transition while asleep: on a perch (body
// flag 5) the waking transitions (33, 67, 99) become 67 and the rest 66; transition 93 is not taken (125). Nonzero when
// the sleep state answered; otherwise the anim to stand state's code does.
uint32_t entityStatePinataSleep_meProcessTransitionMsg(entityStatePinataSleepInst_s* state, entityMsgStateTransition_s* msg) {
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  switch (msg->transition) {
    case 33:
    case 67:
    case 99:
      if (BodyFlag(body, kFlagOnPerch) == 0) {
        return 0;
      }
      msg->transition = kTransitionWake;
      msg->value = kButtonWake;
      return 1;
    case kTransitionQuery:
      msg->transition = kTransitionStand;
      msg->value = 0;
      return 1;
    default:
      if (BodyFlag(body, kFlagOnPerch) == 0) {
        return 0;
      }
      msg->transition = kTransitionPerch;
      msg->value = kButtonPerch;
      return 1;
  }
}
DETIP_NATIVE(sub_8242D368, entityStatePinataSleep_meProcessTransitionMsg);

// entityStatePinataSleep_meInstMessage(inst, msg): the zeds stop when their avatar goes; a transition message the sleep
// state does not answer goes to the anim to stand state's code. The original returns nothing.
uint32_t entityStatePinataSleep_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataSleepInst_s* state = SleepOf(inst);
  const uint32_t id = msg->id;
  auto* transition = reinterpret_cast<entityMsgStateTransition_s*>(msg);
  if (id == kMsgAvatarRemoved) {
    ReleaseZeds(state, StateActor(&state->anim2Stand.state));
  } else if (id == kMsgStateTransition && entityStatePinataSleep_meProcessTransitionMsg(state, transition) != 0) {
    return 0;
  }
  if (msg->id == kMsgStateTransition) {
    entityStatePinataAnim2Stand_meProcessTransitionMsg(&state->anim2Stand, transition);
  }
  return 0;
}
DETIP_NATIVE(sub_8242D510, entityStatePinataSleep_meInstMessage);

// entityStatePinataSleep_meUpdateAnimation(state, body): a pinata sleeping on a perch (body flag 5) is held at the
// perch's position and rotation; while the anim to stand state runs the zeds start (once) and the twitch timer counts
// down to a twitch; a twitch ends with its anim; once the state leaves, the zeds stop.
void entityStatePinataSleep_meUpdateAnimation(entityStatePinataSleepInst_s* state, entityBodyPinataInst_s* body) {
  ml::mlRot_s rot;
  ml::mlVec pos;
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  avatar::avatarInst_s* actor = BodyActor(body);
  const int32_t mode = state->anim2Stand.mode;
  if ((mode == kAnim2StandModeRunning || mode == kAnim2StandModeCustom) && BodyFlag(body, kFlagOnPerch) != 0) {
    if (support::supportPinataActorPathGetTargetPerchPosRot(actorBody, &pos, &rot) != 0) {
      avatar::avatarRotSetPYR(actor, &rot);
      actor::actorBodyInst_s* own = actor::ActorOf(actor)->body;
      if (own != nullptr) {
        actor::actorBodyRotationClearWantedRotation(own);
      }
      actor::actorPosSet(actor, &pos);
    }
  }
  switch (state->anim2Stand.mode) {
    case kAnim2StandModeRunning:
      if (state->zedsEmitter == kNoEmitter && state->zedLocator != 0) {
        avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
        runTime->flags = 0;  // the exec parameters cleared, then given their flags
        const float scale = stats::statsGetFxScale(ActorStats(actor)) * actor->_model.scale.x;
        runTime->flags = avatar::kRunTimeHasScale;
        runTime->scale = scale * actor->scale.x;
        state->zedsEmitter = avatar::avatarCalloutExecAttachedEmitter(actor, state->zedsAid, kLocatorZed, 1, runTime);
      }
      if (avatar::avatarTimerCountDown(actor, &state->twitchTimer) != 0) {
        if (state->mode == kSleepModeTwitch) {
          entityStatePinataSleep_meInitNextTwitch(state);
        }
        state->mode = kSleepModeTwitch;
        entityStatePinataAnim2Stand_meSetMode(&state->anim2Stand, kAnim2StandModeCustom);
        actor::actorBodyAnimSetAnim(actorBody, state->twitchLabel);
      }
      return;
    case kAnim2StandModeCustom:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
        return;
      }
      if (state->mode == kSleepModeTwitch) {
        entityStatePinataSleep_meInitNextTwitch(state);
      }
      state->mode = kSleepModeNormal;
      entityStatePinataAnim2Stand_meSetMode(&state->anim2Stand, kAnim2StandModeRunning);
      return;
    case kAnim2StandModeOutOf:
    case kAnim2StandModeOutOfQuick:
      ReleaseZeds(state, actor);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8242D5A0, entityStatePinataSleep_meUpdateAnimation);

// entityStatePinataSleepInst_Serialise(stream, state): a sleep state instance (320 bytes on the guest): mode, zedsAid,
// zedLocator, twitchLabel, numTwitches, twitchCounter, twitchIndex, twitchTimer, twitchMinDelay, twitchMaxDelay,
// hitResolverDisabled, isInWater. A read state has no zeds running yet.
int32_t entityStatePinataSleepInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSleepInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataSleepInst_s>(stream);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  actor::SerialiseMember(stream, &state->zedsAid, "zedsAid", kNodeAssetId, 1, [&] { audio::assetId_Serialise(stream, state->zedsAid); });
  RWShort(stream, &state->zedLocator, "zedLocator");
  state->zedsEmitter = stream->streamType == kStreamRead ? kNoEmitter : state->zedsEmitter;
  RWString(stream, state->twitchLabel, kAnim2StandLabelSize, "twitchLabel");
  RWInt(stream, &state->numTwitches, "numTwitches");
  RWInt(stream, &state->twitchCounter, "twitchCounter");
  RWInt(stream, &state->twitchIndex, "twitchIndex");
  RWFloat(stream, &state->twitchTimer, "twitchTimer");
  RWFloat(stream, &state->twitchMinDelay, "twitchMinDelay");
  RWFloat(stream, &state->twitchMaxDelay, "twitchMaxDelay");
  RWBool(stream, &state->hitResolverDisabled, "hitResolverDisabled");
  RWBool(stream, &state->isInWater, "isInWater");
  return 1;
}
DETIP_NATIVE(sub_8242D7A8, entityStatePinataSleepInst_Serialise);

}  // namespace detip::native::entity
