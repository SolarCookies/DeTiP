// cutscene_events_fx, native: the events that start effects (stage 1 game/cutscene/cutscene_events/
// cutscene_events_fx.cpp): rumble, camera shakes, motion blur, the scene light and colour displacement.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cutscene/cutscene.h"
#include "game/gl/gl_model.h"
#include "game/pad/pad.h"
#include "game/scene/scene_types.h"
#include "ml/ml_rotate.h"

namespace detip::native::cutscene {

namespace {

constexpr float kOneOver255 = std::bit_cast<float>(0x3B808081u);  // 0x82161114

// The shake mode of an enveloped shake, and the envelope's keys.
constexpr uint8_t kShakeModeEnvelope = 2;
constexpr uint32_t kEnvelopeKeys = 8;

// The rumble's pad (-1, every pad) and that it has a source.
constexpr int32_t kRumbleAllPads = -1;

avatar::avatarInst_s* ObjectAvatar(const cutsceneStackNode_s* cutInst, int8_t index) {
  return cutInst->objects[index].avInst;
}

// The scale a shake from avatar takes: its model's scale with adjustForModelScale, else its own.
float ShakeScale(const avatar::avatarInst_s* avatar, uint32_t adjustForModelScale) {
  if (adjustForModelScale != 0) {
    return avatar->_model.scale.x * avatar->scale.x;
  }
  return avatar->scale.z;
}

}  // namespace

// cutsceneEventsFx_InsertRumble(cutInst, node, events, avatar, startEndFlag): at its start, the event's rumble played
// at the tagged avatar, or at the camera when the tag names none.
void cutsceneEventsFx_InsertRumble(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertRumble_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  uint64_t aid = 0;
  std::memcpy(&aid, events->rumbleAid, sizeof(aid));
  if (startEndFlag != kEventStart || aid == 0) {
    return;
  }
  ml::mlVec pos;
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index != -1) {
    avatar::avatarPosGet(ObjectAvatar(cutInst, index), &pos);
  } else {
    cam::camMainGetPos(&pos);
  }
  pad::padHardwareRumbleExecAsset(events->rumbleAid, &pos, 1.0f, kRumbleAllPads, 1, cutInst->ws->scene);
}
DETIP_NATIVE(sub_821F5650, cutsceneEventsFx_InsertRumble);

// cutsceneEventsFx_InsertCameraShake(cutInst, node, events, avatar, startEndFlag): at its start, a camera shake whose
// power and radii scale with the tagged avatar (the cutscene's scale without one), coming from the avatar with
// setSource.
void cutsceneEventsFx_InsertCameraShake(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertCameraShake_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  float scale = cutInst->scale.z;
  ml::mlVec pos = {};
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index != -1) {
    avatar::avatarInst_s* const target = ObjectAvatar(cutInst, index);
    avatar::avatarPosGet(target, &pos);
    scale = ShakeScale(target, events->adjustForModelScale);
  }
  const float power = events->power * scale;
  const float decay = events->decay;
  cam::camShake_s* const shake = cam::camShakeAlloc(cutInst->ws->scene, events->dir);
  shake->power = power;
  shake->decay = decay;
  if (events->setSource == 0) {
    return;
  }
  if (index != -1) {
    shake->source = pos;
    shake->local = 1;
  }
  const float outer = events->radiusOuter * scale;
  const float inner = events->radiusInner * scale;
  shake->radius[0] = inner;
  shake->radius[1] = outer;
}
DETIP_NATIVE(sub_821F56F0, cutsceneEventsFx_InsertCameraShake);

// cutsceneEventsFx_InsertCameraShakeEnvelope(cutInst, node, events, avatar, startEndFlag): at its start, a camera
// shake that follows the event's eight key envelope over the event's length, scaled and placed as InsertCameraShake.
void cutsceneEventsFx_InsertCameraShakeEnvelope(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertCameraShakeEnvelope_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  float scale = cutInst->scale.z;
  ml::mlVec pos = {};
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index != -1) {
    avatar::avatarInst_s* const target = ObjectAvatar(cutInst, index);
    avatar::avatarPosGet(target, &pos);
    scale = ShakeScale(target, events->adjustForModelScale);
  }
  const ml::mlVec* source = events->setSource != 0 ? &pos : nullptr;
  const float duration = events->common.endSeconds - events->common.startSeconds;
  const float power = events->power * scale;
  cam::camShake_s* const shake = cam::camShakeAlloc(cutInst->ws->scene, events->dir);
  shake->noKeys = kEnvelopeKeys;
  std::memcpy(shake->env, events->envelope, sizeof(shake->env));
  shake->max = power;
  shake->clock = duration;
  shake->mode = kShakeModeEnvelope;
  shake->time = 0.0f;
  shake->sign = power >= 0.0f ? 1.0f : -1.0f;
  if (source != nullptr) {
    shake->source = *source;
    shake->local = 1;
  }
  if (events->setSource == 0) {
    return;
  }
  const float outer = events->radiusOuter * scale;
  const float inner = events->radiusInner * scale;
  shake->radius[0] = inner;
  shake->radius[1] = outer;
}
DETIP_NATIVE(sub_821F57E8, cutsceneEventsFx_InsertCameraShakeEnvelope);

// cutsceneEventsFx_InsertMotionBlur(cutInst, node, events, avatar, startEndFlag): at its start the tagged avatar's
// motion blur is cleared; while it runs, with switch1 enabled, its model switch is set to the event's state and put
// straight back (the original sets and restores it in one go).
void cutsceneEventsFx_InsertMotionBlur(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertMotionBlur_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index == -1) {
    return;
  }
  avatar::avatarInst_s* const target = ObjectAvatar(cutInst, index);
  if (target == nullptr) {
    return;
  }
  if (startEndFlag == kEventStart) {
    target->_fx.blurTimer = 0.0f;
    return;
  }
  if (startEndFlag != kEventDuring) {
    return;
  }
  uint32_t state = 0;
  if (events->switchEnabled != 0) {
    const uint32_t id = events->switchId;
    state = avatar::avatarModelGetSwitchState(target, id) & 0xFF;
    avatar::avatarModelSetSwitchState(target, id, events->switchState);
  }
  if (events->switchEnabled != 0) {
    avatar::avatarModelSetSwitchState(target, events->switchId, state);
  }
}
DETIP_NATIVE(sub_821F5970, cutsceneEventsFx_InsertMotionBlur);

// cutsceneEventsFx_LightDirectional(cutInst, node, events): the scene's light takes the event's colour and points along
// z turned by the event's rotation. The startEndFlag is not read.
void cutsceneEventsFx_LightDirectional(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LightDirectional_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  app::appScene_s* const scene = cutInst->ws->scene;
  ml::mlVec direction;
  const float red = static_cast<float>(events->colour[0]);
  const float green = static_cast<float>(events->colour[1]);
  const float blue = static_cast<float>(events->colour[2]);
  ml::mlVec axis{0.0f, 0.0f, 1.0f};
  const float blueScaled = blue * kOneOver255;
  const float greenScaled = green * kOneOver255;
  const float redScaled = red * kOneOver255;
  ml::mlVecRotateByRot(&direction, &events->rotation, &axis);
  scene::sceneLightDirectional_s& light = scene->light.directional;
  light.colour = {redScaled, greenScaled, blueScaled, 1.0f};
  light.dir = direction;
}
DETIP_NATIVE(sub_821F5AB0, cutsceneEventsFx_LightDirectional);

namespace {

// An ambient light event's colour, its bytes over 255 and alpha 1.
void SetLightColour(scene::sceneLightColour_s& light, const cutsceneEvent_LightColour_Structure_s* events) {
  const float red = static_cast<float>(events->colour[0]);
  const float green = static_cast<float>(events->colour[1]);
  const float blue = static_cast<float>(events->colour[2]);
  light.colour = {red * kOneOver255, green * kOneOver255, blue * kOneOver255, 1.0f};
}

}  // namespace

// cutsceneEventsFx_LightAmbient(cutInst, node, events) (name proposed; event 7): the scene's ambient light takes the
// event's colour. No retail cutscene has the event.
void cutsceneEventsFx_LightAmbient(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LightColour_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  SetLightColour(cutInst->ws->scene->light.ambient, events);
}
DETIP_NATIVE(sub_821F5B98, cutsceneEventsFx_LightAmbient);

// cutsceneEventsFx_LightModelAmbient(cutInst, node, events) (name proposed; event 5): the models' ambient light takes
// the event's colour. No retail cutscene has the event.
void cutsceneEventsFx_LightModelAmbient(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LightColour_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  SetLightColour(cutInst->ws->scene->light.modelAmbient, events);
}
DETIP_NATIVE(sub_821F5A30, cutsceneEventsFx_LightModelAmbient);

// cutsceneEvents_SetColourDisplacement(cutInst, node, events, avatar, startEndFlag): blends the tagged avatar's model
// towards targetState: a new target restarts the blend at 1 from the previous one, and the blend runs down to 0 over
// the event's length, after which the event stops. enable is set at the start.
void cutsceneEvents_SetColourDisplacement(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetColourDisplacement_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  avatar::avatarInst_s* const target = cutsceneInstGetAvatarFromTag(cutInst, events->tag);
  if (startEndFlag == kEventStart) {
    events->enable = 1;
  }
  if (events->enable == 0) {
    return;
  }
  const uint32_t previousFrame = events->previousFrameTargetState;
  const uint32_t targetState = events->targetState;
  if (previousFrame != targetState) {
    events->previousTargetState = previousFrame;
    events->blend = 1.0f;
  } else {
    const float blend = events->blend;
    if (blend > 0.0f) {
      const float start = events->common.startSeconds;
      const float progress = (cutInst->localTimer - start) / (events->common.endSeconds - start);
      events->blend = blend - progress;
    }
    if (events->blend < 0.0f) {
      events->blend = 0.0f;
      events->enable = 0;
    }
  }
  // The original reads the avatar's model without checking the avatar was found.
  model::modelInst_s* const model = target->_model.draw;
  if (model != nullptr) {
    gl::glModelSetColourDisplacementInBaseTargetFormat(model, targetState & 0xFF, events->previousTargetState & 0xFF, events->blend);
  }
  events->previousFrameTargetState = events->targetState;
}
DETIP_NATIVE(sub_821F5C18, cutsceneEvents_SetColourDisplacement);

}  // namespace detip::native::cutscene
