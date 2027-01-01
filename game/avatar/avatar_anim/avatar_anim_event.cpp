// avatar_anim_event, native: what an avatar does with its animations' events: model masks, sound effects, effects,
// camera shakes, rumbles, switches, colour displacements, callouts, and the run time state effect op codes are given.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/cam/cam.h"
#include "game/fx/fx.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rnd.h"

namespace detip::native::avatar {

namespace {

// The event ids the handler answers (animEvent_Common_Structure_s.eventId).
constexpr uint16_t kEventModelMask = 4;
constexpr uint16_t kEventEffect = 12;
constexpr uint16_t kEventEffectHalf = 17;  // its id in a half word
constexpr uint16_t kEventCamShake = 22;
constexpr uint16_t kEventSound = 28;
constexpr uint16_t kEventSoundUnit = 29;
constexpr uint16_t kEventSoundA = 30;
constexpr uint16_t kEventSoundUnitRelease = 31;
constexpr uint16_t kEventSoundB = 32;
constexpr uint16_t kEventSoundC = 33;
constexpr uint16_t kEventEffectPlain = 36;
constexpr uint16_t kEventSwitchBlink = 37;
constexpr uint16_t kEventEffectB = 38;
constexpr uint16_t kEventEffectMixer = 39;
constexpr uint16_t kEventRumble = 41;
constexpr uint16_t kEventSoundIfIdle = 47;
constexpr uint16_t kEventOneShot = 48;
constexpr uint16_t kEventSwitch = 49;
constexpr uint16_t kEventColour = 60;
constexpr uint16_t kEventCallout = 62;
constexpr uint16_t kEventFlag = 90;

// The phases past running are not events' own.
constexpr uint32_t kPhaseCount = 3;

// The skeleton effect bit the flag event holds while it runs.
constexpr uint32_t kEventFlagEffect = 0x20;

// The sound channel the idle sound event waits on.
constexpr uint32_t kIdleSoundChannel = 1;

// _netsync.properties bit 2: the avatar belongs to another box.
constexpr uint32_t kPropertyOwnedRemotelyShift = 2;

// An effect's lifetime when the event does not span (flt_82161104).
constexpr float kDefaultLifetime = -2.0f;

// The user data an effect's op codes are given (the static at 0x82C3AEE8).
avatarAnimEffectUserData_s gEffectUserData;

template <typename Event>
const Event* As(const anim::animEvent_Common_Structure_s* event) {
  return reinterpret_cast<const Event*>(event);
}

// The avatar's scale for events that ask for the model's too: the model's x scale times its own, else its z scale.
float EventScale(const avatarInst_s* avatar, int32_t flag) {
  return flag != 0 ? avatar->_model.scale.x * avatar->scale.x : avatar->scale.z;
}

// The sound unit of one of the avatar's channels.
scene::sceneSfxUnit_s* SfxUnit(avatarInst_s* avatar, uint32_t channel) {
  return &avatar->_sfx.channelData[channel].sfxUnit;
}

scene::sceneSfx_s* Sfx(avatarInst_s* avatar) {
  return app::appSceneGetSfx(avatar->scene);
}

// An effect event (12, 17, 38, 39) started: on its chance, the effect run with the avatar's op code state (kind, the
// avatar and the event's id as its user data), lasting the event's span times the stream's cycle time (or the
// default), then its sound when it names one.
void ExecEffect(avatarInst_s* avatar, const anim::animEvent_Common_Structure_s* common, uint32_t kind) {
  const anim::animEventExtra_FxNextGen_CreateEmitter_s* event = &As<avatarAnimEventEffect_s>(common)->extra;
  if (!ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), event->prob)) {
    return;
  }
  app::appScene_s* scene = avatar->scene;
  gEffectUserData.kind = kind;
  gEffectUserData.avatar = avatar;
  if (kind == 1) {
    gEffectUserData.idHalf = event->locatorId;
  } else {
    gEffectUserData.id = event->volumeMask;  // the joint id of event 39, the same word
  }
  const dbOpCodeRunTime_s* runTime = meGetOpCodeRuntime(avatar, &gEffectUserData, event->adjustForModelScale, event->passOnAvatarRotation, event->scale);
  if (fx::fxNextGenSceneExecAsset(app::appSceneGetFxNextGen(scene), event->emitterAid, runTime) != -1) {
    float lifetime;
    if (event->useEventDuration != 0) {
      const float span = common->cycleEnd - common->cycle;
      const float cycle = avatarAnimGetStreamCycleTime(avatar, 0);
      lifetime = cycle * span;
    } else {
      lifetime = kDefaultLifetime;
    }
    support::supportFxNextGenIfMadeThenSetEmitterQuick(scene, lifetime);
  }
  if (static_cast<int8_t>(event->cue[0]) != 0) {
    avatarSfxRequestExecDefault(avatar, static_cast<uint32_t>(event->channel), event->cue, 0, 0, 0, 1.0f);
  }
}

// A camera shake event: the shake made with the event's strength (scaled) and decay, local to the avatar when it asks.
void ExecCamShake(avatarInst_s* avatar, const avatarAnimEventCamShake_s* shakeEvent) {
  const anim::animEventExtra_InsertCameraShake_s* event = &shakeEvent->extra;
  const float scale = EventScale(avatar, event->adjustForModelScale);
  const float strength = event->power * scale;
  const float decay = event->decay;
  cam::camShake_s* shake = cam::camShakeAlloc(avatar->scene, static_cast<uint32_t>(event->dir));
  shake->power = strength;
  shake->decay = decay;
  if (event->setSource == 0) {
    return;
  }
  mlVec pos;
  avatarPosGet(avatar, &pos);
  shake->source = pos;
  shake->local = 1;
  const float rangeB = event->radiusOuter * scale;
  const float rangeA = event->radiusInner * scale;
  shake->radius[0] = rangeA;
  shake->radius[1] = rangeB;
}

// A rumble event: the pad rumble run at the avatar (on its joint when the event asks and it has one), unless the
// avatar is not this box's.
void ExecRumble(avatarInst_s* avatar, const avatarAnimEventRumble_s* rumble) {
  const anim::animEventExtra_InsertRumble_s* event = &rumble->extra;
  const float scale = EventScale(avatar, event->adjustForModelScale);
  if (asset::LoadAid(event->rumbleAid) == 0) {
    return;
  }
  mlVec pos;
  avatarPosGet(avatar, &pos);
  int32_t joint = -1;
  if (event->privateFlag != 0) {
    joint = avatar->_callout.padPort;
    if (joint == -1) {
      return;
    }
  }
  const uint32_t flags = avatar->objectInstance._netsync.properties >> kPropertyOwnedRemotelyShift;
  if ((flags & 1) != 0) {
    return;
  }
  pad::padHardwareRumbleExecAsset(event->rumbleAid, &pos, scale, joint, ~flags & 1u, avatar->scene);
}

// A colour displacement event: the model's target set to the event's progress (0 to 1 through the stream's time) while
// it runs, and to 1 when it ends.
void ExecColour(avatarInst_s* avatar, const avatarAnimEventMsg_s* msg, const anim::animEvent_SetColourDisplacement_Structure_s* event) {
  const uint32_t phase = msg->phase;
  if (phase >= kPhaseCount) {
    return;
  }
  float amount = 1.0f;
  if (phase != kAnimEventPhaseEnd) {
    const float start = event->unit.common.cycle;
    const float end = event->unit.common.cycleEnd;
    if (end != start) {
      const float progress = (msg->cycle - start) / (end - start);
      if (!(progress > amount)) {
        amount = std::max(0.0f, progress);
      }
    }
  }
  model::modelInst_s* model = avatar->_model.draw;
  if (model == nullptr) {
    return;
  }
  gl::glModelSetColourDisplacementInBaseTargetFormat(model, static_cast<uint32_t>(event->extra.base) & 0xFFu, static_cast<uint32_t>(event->extra.target) & 0xFFu, amount);
}

// A callout event: the callout of the event's id run, with the avatar's rotation when it asks.
void ExecCallout(avatarInst_s* avatar, const avatarAnimEventCallout_s* event) {
  dbOpCodeRunTime_s* runTime = nullptr;
  if (event->extra.passAvatarRotation != 0) {
    mlRot_s pyr;
    avatarRotGetPYR(avatar, &pyr);
    dbOpCodeRunTime_s* rt = avatarGetFxRunTime();
    rt->flags = kRunTimeHasPYR;
    rt->pyr.p = pyr.p;
    rt->pyr.y = pyr.y;
    rt->pyr.r = pyr.r;
    runTime = rt;
  }
  const int32_t id = avatarCalloutIdGetId(event->extra.calloutId);
  avatarCalloutExec(&avatar->_callout, id, nullptr, runTime, avatar, avatar);
}

// The switch blink event: the blur timer reset on its start; while it runs the switch it names is set and put back as
// it was (the original sets it twice when the event names one).
void ExecSwitchBlink(avatarInst_s* avatar, uint32_t phase, const avatarAnimEventSwitchBlink_s* event) {
  if (phase == kAnimEventPhaseStart) {
    avatar->_fx.blurTimer = 0.0f;
    return;
  }
  if (phase != kAnimEventPhaseRunning) {
    return;
  }
  uint32_t previous = 0;
  if (event->hasSwitch != 0) {
    const uint32_t index = event->switchIndex;
    previous = avatarModelGetSwitchState(avatar, index) & 0xFFu;
    avatarModelSetSwitchState(avatar, index, event->switchState);
  }
  if (event->hasSwitch != 0) {
    avatarModelSetSwitchState(avatar, event->switchIndex, previous);
  }
}

}  // namespace

// avatarAnimEventHandler(avatar, msg): what an avatar does with an event of its animation: model masks, effects, camera
// shakes, sounds, switches, colour displacements, rumbles, callouts and a flag.
void avatarAnimEventHandler(avatarInst_s* avatar, const avatarAnimEventMsg_s* msg) {
  const anim::animEvent_Common_Structure_s* event = msg->event;
  const uint32_t phase = msg->phase;
  switch (event->eventId) {
    case kEventModelMask: {
      model::modelInst_s* model = avatar->_model.draw;
      if (model == nullptr) {
        return;
      }
      const avatarAnimEventModelMask_s* mask = As<avatarAnimEventModelMask_s>(event);
      uint32_t& word = gl::glModelGetMaskWords(model)[mask->extra.label];
      word = phase == 0 ? (word & ~mask->extra.mask) : (mask->extra.mask | word);
      return;
    }
    case kEventEffect:
    case kEventEffectB:
      if (phase == kAnimEventPhaseStart) {
        ExecEffect(avatar, event, 0);
      }
      return;
    case kEventEffectHalf:
      if (phase == kAnimEventPhaseStart) {
        ExecEffect(avatar, event, 1);
      }
      return;
    case kEventEffectMixer: {
      if (phase != kAnimEventPhaseStart) {
        return;
      }
      const anim::animMixer_s* mixer = avatar->_anim.mixer;
      if (mixer == nullptr || mixer->streamUnits[0].anCtrl == nullptr) {
        return;
      }
      ExecEffect(avatar, event, 2);
      return;
    }
    case kEventCamShake:
      ExecCamShake(avatar, As<avatarAnimEventCamShake_s>(event));
      return;
    case kEventSoundIfIdle:
      if (scene::sceneSfxUnitIsActive(Sfx(avatar), SfxUnit(avatar, kIdleSoundChannel)) != 0) {
        return;
      }
      [[fallthrough]];
    case kEventSound:
    case kEventSoundA:
    case kEventSoundB:
    case kEventSoundC:
      meHandleSoundEffect(avatar, As<avatarAnimEventSound_s>(event));
      return;
    case kEventSoundUnit: {
      const avatarAnimEventSound_s* sound = As<avatarAnimEventSound_s>(event);
      const uint32_t channel = static_cast<uint32_t>(sound->extra.channel);
      if (scene::sceneSfxUnitIsActive(Sfx(avatar), SfxUnit(avatar, channel)) != 0) {
        return;
      }
      avatarSfxRequestExec(avatar, channel, &sound->extra.cue.hash, nullptr, 0, 0, 1.0f);
      return;
    }
    case kEventSoundUnitRelease: {
      const uint32_t channel = static_cast<uint32_t>(As<anim::animEvent_KillCue_Looping_Structure_s>(event)->channel);
      if (scene::sceneSfxUnitIsActive(Sfx(avatar), SfxUnit(avatar, channel)) == 0) {
        return;
      }
      scene::sceneSfxUnitRelease(Sfx(avatar), SfxUnit(avatar, channel));
      return;
    }
    case kEventOneShot:
      scene::sceneSfxOneShotHash(avatar->scene, &As<avatarAnimEventSound_s>(event)->extra.cue.hash, nullptr, nullptr, 1.0f);
      return;
    case kEventSwitchBlink:
      ExecSwitchBlink(avatar, phase, As<avatarAnimEventSwitchBlink_s>(event));
      return;
    case kEventEffectPlain:
      // animEvent_ExecAsset, which no retail event table holds: its aid where an effect event's is.
      fx::fxNextGenSceneExecAsset(app::appSceneGetFxNextGen(avatar->scene), As<avatarAnimEventEffect_s>(event)->extra.emitterAid, nullptr);
      return;
    case kEventSwitch: {
      const anim::animEvent_SetSwitch_Structure_s* setSwitch = As<anim::animEvent_SetSwitch_Structure_s>(event);
      avatarModelSetSwitchState(avatar, static_cast<uint32_t>(setSwitch->extra.switchId) & 0xFFu, static_cast<uint32_t>(setSwitch->extra.state) & 0xFFu);
      return;
    }
    case kEventRumble:
      if (phase == kAnimEventPhaseStart) {
        ExecRumble(avatar, As<avatarAnimEventRumble_s>(event));
      }
      return;
    case kEventColour:
      ExecColour(avatar, msg, As<anim::animEvent_SetColourDisplacement_Structure_s>(event));
      return;
    case kEventCallout:
      ExecCallout(avatar, As<avatarAnimEventCallout_s>(event));
      return;
    case kEventFlag: {
      const uint32_t flags = avatar->_skeleton.wantedEffectsMask;
      if (phase == kAnimEventPhaseEnd) {
        avatar->_skeleton.wantedEffectsMask = flags & ~kEventFlagEffect;
      } else if (phase < kPhaseCount) {
        avatar->_skeleton.wantedEffectsMask = flags | kEventFlagEffect;
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_821DC440, avatarAnimEventHandler);

// meHandleSoundEffect(inst, event): the event's sound effect requested, when a step of the global random generator
// falls at or under its chance.
void meHandleSoundEffect(avatarInst_s* inst, const avatarAnimEventSound_s* event) {
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const float chance = event->extra.prob;
  const float roll = ml::mlRndInstStepOneToTwo(seed) - 1.0f;
  if (!(roll > chance)) {
    avatarSfxRequestExec(inst, static_cast<uint32_t>(event->extra.channel), &event->extra.cue.hash, nullptr, 0, 0, 1.0f);
  }
}
DETIP_NATIVE(sub_821DCE08, meHandleSoundEffect);

// meGetOpCodeRuntime(inst, userData, adjustForModelScale, passOnRotation, scale): the static op code run time state,
// reset and given the avatar's position, its rotation when asked, userData and its x scale (times the model's with
// adjustForModelScale) times scale.
dbOpCodeRunTime_s* meGetOpCodeRuntime(avatarInst_s* inst, void* userData, int32_t adjustForModelScale, int32_t passOnRotation, float scale) {
  dbOpCodeRunTime_s* rt = avatarGetFxRunTime();
  rt->flags = 0;
  mlVec local;
  avatarPosGet(inst, &local);
  uint32_t flags = rt->flags;
  rt->userData = userData;
  flags |= kRunTimeHasUserData | kRunTimeHasWp;
  rt->wp = local;
  rt->flags = flags;
  if (passOnRotation != 0) {
    mlRot_s pyr;
    avatarRotGetPYR(inst, &pyr);
    flags = rt->flags | kRunTimeHasPYR;
    rt->pyr.p = pyr.p;
    rt->flags = flags;
    rt->pyr.y = pyr.y;
    rt->pyr.r = pyr.r;
  }
  flags |= kRunTimeHasScale;
  if (adjustForModelScale != 0) {
    rt->flags = flags;
    const float withModel = inst->_model.scale.x * inst->scale.x;
    rt->scale = withModel * scale;
  } else {
    rt->flags = flags;
    rt->scale = inst->scale.x * scale;
  }
  return rt;
}
DETIP_NATIVE(sub_821DCEB8, meGetOpCodeRuntime);

}  // namespace detip::native::avatar
