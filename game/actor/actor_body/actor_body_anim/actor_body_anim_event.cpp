// actor_body_anim_event, native: the anim events a body answers (footsteps, dirt, boosts, look at, body flags,
// impacts, breath, callouts and the current state's own), and the save of its anim event settings.
//
// The events are raw asset records of the avatar's event tables (actorAnimEvent*_s in actor_body_types.h), which a
// native loader fills from the installed tables.

#include <algorithm>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/audio/audio.h"
#include "game/fx/fx.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The event ids the body answers (the event's common head's eventId).
enum : uint16_t {
  kEventFootDown = 6,
  kEventLookAt = 8,
  kEventBoost = 9,
  kEventBoostTurned = 10,
  kEventBodyFlag = 13,
  kEventImpactFloor = 14,
  kEventImpactBody = 15,
  kEventBreath = 18,
  kEventKickedUp = 40,
  kEventInputDisable = 46,
  kEventBodyFlag2 = 58,
  kEventCallout = 62,
  kEventState = 64,
};

// The body flag byte that stops boosts (byte 8, bit 3), and the one that lets the breath show outside the scenes that
// show it (byte 1, bit 4).
constexpr uint32_t kFlagsNoBoostByte = 8;
constexpr uint8_t kFlagsNoBoostBit = 0x08;
constexpr uint32_t kFlagsBreathByte = 1;
constexpr uint8_t kFlagsBreathBit = 0x10;

// The scene's effect flag that shows the breath everywhere.
constexpr uint32_t kSceneBreathEverywhere = 1;

// The locator type the breath comes from.
constexpr uint16_t kBreathLocatorType = 5;

// The runtime flags: a position, a rotation, user data (the locator the emitter follows).
constexpr uint32_t kRunTimeHasWp = 0x1;
constexpr uint32_t kRunTimeHasPyr = 0x4;
constexpr uint32_t kRunTimeHasUserData = 0x8;

// The emitter flag that keeps an emitter on its locator.
constexpr uint32_t kEmitterFollowsLocator = 0x8;

// The structure type id of an assetId_s.
constexpr uint32_t kNodeAssetId = 1002;

// The scene emitter of a handle fxNextGenSceneExecAsset returned: the list in its high byte, the slot in its low one.
fx::fxNextGenEmitter_s* FxEmitter(fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t bits = static_cast<uint32_t>(handle);
  return workspace->lists[(bits >> 8) & 0xFF]->slots[bits & 0xFF];
}

}  // namespace

// The locator the breath emitter follows (g_actorBodyBreathLocator, 0x82C3AEE8): a native static made on first use
// (native only, unmarked).
actorBodyBreathLocator_s* actorBodyGetBreathLocator() {
  static actorBodyBreathLocator_s* locator = New<actorBodyBreathLocator_s>();
  return locator;
}

// actorBodyAnimEventHandler(body, msg): the body's answer to an anim event (the message's event, by its id). Always 0.
uint32_t actorBodyAnimEventHandler(actorBodyInst_s* body, obj::objMsg_s* msg) {
  const actorAnimEventMsg_s* event = AsMsg<actorAnimEventMsg_s>(msg);
  const actorAnimEventHead_s* info = reinterpret_cast<const actorAnimEventHead_s*>(event->event.get());
  switch (info->common.eventId) {
    case kEventFootDown:
      actorBodyAnimEventSurface_FootDown(body, event, reinterpret_cast<const actorAnimEventFootDown_s*>(info));
      break;
    case kEventKickedUp:
      actorBodyAnimEventSurface_KickedUp(body, event, reinterpret_cast<const actorAnimEventKickedUp_s*>(info));
      break;
    case kEventLookAt: {
      const uint32_t reasons = reinterpret_cast<const actorAnimEventLookAt_s*>(info)->reasons;
      if (event->phase == 0) {
        actorBodyLookAtDisable(body, reasons);
      } else {
        actorBodyLookAtEnable(body, reasons);
      }
      break;
    }
    case kEventBoost: {
      if ((BodyFlags(body)[kFlagsNoBoostByte] & kFlagsNoBoostBit) != 0) {
        break;
      }
      const int32_t boost = ml::fpu::ConvertToInt32TowardZero(reinterpret_cast<const actorAnimEventBoost_s*>(info)->boost);
      ml::mlRot_s pyr;
      avatar::avatarRotGetPYR(body->actor, &pyr);
      meApplyVelocityBoostToYaw(body, boost, pyr.y);
      break;
    }
    case kEventBoostTurned: {
      if ((BodyFlags(body)[kFlagsNoBoostByte] & kFlagsNoBoostBit) != 0) {
        break;
      }
      const actorAnimEventBoost_s* boostInfo = reinterpret_cast<const actorAnimEventBoost_s*>(info);
      const int32_t boost = ml::fpu::ConvertToInt32TowardZero(boostInfo->boost);
      const float turn = boostInfo->turnDegrees * ml::kDegreesToRadians;
      ml::mlRot_s pyr;
      avatar::avatarRotGetPYR(body->actor, &pyr);
      meApplyVelocityBoostToYaw(body, boost, pyr.y + turn);
      break;
    }
    case kEventBodyFlag:
    case kEventBodyFlag2: {
      const uint32_t id = actorBodyFlagGetFlagIdFromName(reinterpret_cast<const actorAnimEventName_s*>(info)->name);
      const uint8_t bit = static_cast<uint8_t>(1u << (id & 7));
      uint8_t& bits = BodyFlags(body)[id >> 3];
      if (event->phase == 0) {
        bits = static_cast<uint8_t>(bits | bit);
      } else {
        bits = static_cast<uint8_t>(bits & ~bit);
      }
      break;
    }
    case kEventImpactFloor:
      meGetBodyImpactCue(body, "floor");
      break;
    case kEventImpactBody:
      meGetBodyImpactCue(body, "body");
      break;
    case kEventBreath:
      meHandle_Breath(body, event, info);
      break;
    case kEventInputDisable: {
      // a random time between the info's two, which the body's input disable timer is raised to
      const actorAnimEventRange_s* range = reinterpret_cast<const actorAnimEventRange_s*>(info);
      const float random = RandomUnit();
      const float low = range->low;
      const float span = range->high - low;
      const float value = low + span * random;
      body->_input.disableTimer = std::max(body->_input.disableTimer, value);
      break;
    }
    case kEventCallout: {
      const anim::animEvent_TriggerCallout_Structure_s* callout = anim::animEventAs<anim::animEvent_TriggerCallout_Structure_s>(&info->common);
      avatar::dbOpCodeRunTime_s* runTime = nullptr;
      if (callout->extra.passAvatarRotation != 0) {
        ml::mlRot_s pyr;
        avatar::avatarRotGetPYR(body->actor, &pyr);
        runTime = avatar::avatarGetFxRunTime();
        runTime->flags = kRunTimeHasPyr;
        runTime->pyr = pyr;
      }
      avatar::avatarInst_s* avatar = body->actor;
      const int32_t id = avatar::avatarCalloutIdGetId(callout->extra.calloutId);
      avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(avatar), id, nullptr, runTime, avatar, avatar);
      break;
    }
    case kEventState: {
      actorStateInst_s* state = body->_state.controller;
      if (state != nullptr) {
        SendMsg(AsObj(state), msg);
      }
      break;
    }
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_821A0AB0, actorBodyAnimEventHandler);

// meHandle_Breath(body, event, info): when the event starts and the breath shows (the scene shows it, or the body's
// breath flag is set), the breath emitter started at the avatar's breath locator, following it; its life set to the
// info's span of the anim stream's cycle time when the span ends past 0.
void meHandle_Breath(actorBodyInst_s* body, const actorAnimEventMsg_s* event, const actorAnimEventHead_s* info) {
  if (event->phase != 0) {
    return;
  }
  avatar::avatarInst_s* avatar = body->actor;
  if ((app::appSceneGetEffectFlags(avatar::avatarInstGetScene(avatar)) & kSceneBreathEverywhere) == 0) {
    if ((BodyFlags(body)[kFlagsBreathByte] & kFlagsBreathBit) == 0) {
      return;
    }
  }
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(avatar, kBreathLocatorType);
  if (locator == nullptr) {
    return;
  }
  actorBodyBreathLocator_s* follow = actorBodyGetBreathLocator();
  follow->inUse = 1;
  follow->avatar = avatar;
  follow->type = kBreathLocatorType;
  ml::mlVec position;
  ml::mlRot_s rotation;
  avatar::avatarModelLocatorGetPosition(avatar, locator, &position);
  avatar::avatarModelLocatorGetRotation(avatar, locator, &rotation);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = kRunTimeHasWp | kRunTimeHasPyr | kRunTimeHasUserData;
  runTime->wp = position;
  runTime->userData = follow;
  runTime->pyr = rotation;
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(avatar::avatarInstGetScene(avatar));
  const int16_t handle = static_cast<int16_t>(fx::fxNextGenSceneExecAsset(workspace, body->_animEvent.breathEmitterAid, runTime));
  if (handle == -1) {
    return;
  }
  fx::fxNextGenEmitter_s* emitter = FxEmitter(workspace, handle);
  emitter->flags |= kEmitterFollowsLocator;
  if (info->common.cycleEnd == 0.0f) {
    return;
  }
  const float cycleTime = avatar::avatarAnimGetStreamCycleTime(avatar, event->stream);
  emitter->life = (info->common.cycleEnd - info->common.cycle) * cycleTime;
}
DETIP_NATIVE(sub_821A0F08, meHandle_Breath);

// actorBodyAnimEvent_Serialise(stream, animEvent): a body's anim event settings (8 bytes): breathEmitterAid.
int32_t actorBodyAnimEvent_Serialise(serialise::serialiseStream_s* stream, actorBodyAnimEvent_s* animEvent) {
  SetSize<actorBodyAnimEvent_s>(stream);
  SerialiseMember(stream, animEvent, "breathEmitterAid", kNodeAssetId, 1, [&] { audio::assetId_Serialise(stream, animEvent->breathEmitterAid); });
  return 1;
}
DETIP_NATIVE(sub_821A1078, actorBodyAnimEvent_Serialise);

}  // namespace detip::native::actor
