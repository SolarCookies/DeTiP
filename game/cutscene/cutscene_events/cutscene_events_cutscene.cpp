// cutscene_events_cutscene, native: the events that change the cutscene's own objects (switches, grayscale, explosions,
// the scene's depth of field, the screen's desaturation) and two vector helpers the compiler placed with them (stage 1
// game/cutscene/cutscene_events/cutscene_events_cutscene.cpp).

#include <bit>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_pending.h"
#include "game/db/db_types.h"
#include "game/gl/gl_model_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_core.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cutscene {

namespace {

constexpr float kOneOver255 = std::bit_cast<float>(0x3B808081u);  // 0x82161114
constexpr float k255 = 255.0f;                                    // 0x82161110

// The avatar of a cutscene object by index (cutsceneInstGetAvatar, inlined).
avatar::avatarInst_s* ObjectAvatar(const cutsceneStackNode_s* cutInst, int8_t index) {
  return cutInst->objects[index].avInst;
}

// A tint channel as the original stores it: the float's integer part, toward zero, as a byte.
uint8_t ChannelByte(float value) {
  return static_cast<uint8_t>(static_cast<int32_t>(value));
}

// A byte channel as a float.
float ChannelFloat(int32_t value) {
  return static_cast<float>(value);
}

}  // namespace

// meVecAdd(out, a, b): out = a + b. out may be either input (name proposed).
void meVecAdd(ml::mlVec* out, const ml::mlVec* a, const ml::mlVec* b) {
  *out = *a + *b;
}
DETIP_NATIVE(sub_821F4F80, meVecAdd);

// meVecSub(out, a, b): out = a - b. Both inputs are read before out is written, so out may be either (name proposed).
void meVecSub(ml::mlVec* out, const ml::mlVec* a, const ml::mlVec* b) {
  *out = *a - *b;
}
DETIP_NATIVE(sub_821F4FD0, meVecSub);

// cutsceneEventsCutscene_ActivateObject(cutInst, node, events, avatar, startEndFlag): the tagged object is active from
// the event's start to its end. The tag is read as a short and used as its low byte.
void cutsceneEventsCutscene_ActivateObject(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_ActivateObject_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  const uint32_t flag = static_cast<uint32_t>(startEndFlag);
  if (flag > static_cast<uint32_t>(kEventEnd)) {
    return;
  }
  const int8_t index = cutsceneInstGetIndex(cutInst, static_cast<uint8_t>(events->tag));
  if (index == -1) {
    return;
  }
  cutInst->objects[index].isActive = flag == static_cast<uint32_t>(kEventStart) ? 1u : 0u;
}
DETIP_NATIVE(sub_821F50B8, cutsceneEventsCutscene_ActivateObject);

// cutsceneEventsCutscene_OverlayCamera(cutInst, node, events): the cutscene workspace's camera overlay opened from the
// event's asset, a cutscene, starting at its length (the startEndFlag is not read).
void cutsceneEventsCutscene_OverlayCamera(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_OverlayCamera_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  cutsceneMainWorkspace_s* ws = cutInst->ws;
  auto* const overlay = static_cast<db::dbCutscene_s*>(asset::assetManOpen_821D1CD0(events->overlayAid));
  ws->cameraOverlay = overlay;
  ws->cameraOverlayValue = overlay->duration;
}
DETIP_NATIVE(sub_821F5168, cutsceneEventsCutscene_OverlayCamera);

// cutsceneEventsCutscene_SetGrayscaleRemapping(cutInst, node, events, avatar, startEndFlag): at its start and while it
// runs, the tagged avatar's model's grayscale remapping follows the cutscene's time from startValue to endValue.
void cutsceneEventsCutscene_SetGrayscaleRemapping(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetGrayscaleRemapping_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart && startEndFlag != kEventDuring) {
    return;
  }
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index == -1) {
    return;
  }
  model::modelInst_s* const model = ObjectAvatar(cutInst, index)->_model.draw;
  if (model == nullptr) {
    return;
  }
  const float value = ml::mlMap(cutInst->localTimer, events->common.startSeconds, events->common.endSeconds, events->startValue, events->endValue);
  model->sgInst.grayscaleRemappingValue = value;
}
DETIP_NATIVE(sub_821F51A8, cutsceneEventsCutscene_SetGrayscaleRemapping);

// cutsceneEventsCutscene_SetSwitch(cutInst, node, events, avatar, startEndFlag): at its start, the tagged avatar's model
// switch takes the event's state, when the model has it.
void cutsceneEventsCutscene_SetSwitch(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetSwitch_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index == -1) {
    return;
  }
  avatar::avatarInst_s* const target = ObjectAvatar(cutInst, index);
  model::modelInst_s* const model = target->_model.draw;
  if (model == nullptr) {
    return;
  }
  const uint32_t id = events->id;
  if (avatar::avatarModelIsSwitchPresent(model, id) == 0) {
    return;
  }
  avatar::avatarModelSetSwitchState(target, id, events->state);
}
DETIP_NATIVE(sub_821F5238, cutsceneEventsCutscene_SetSwitch);

// cutsceneEventsCutscene_SetBackgroundSwitch(cutInst, node, events, avatar, startEndFlag): at its start, the scene
// background's model switch takes the event's state, when the model has it. The background is the first of the scene's
// background list (supportBackgroundGetFirstBackgroundInst, inlined).
void cutsceneEventsCutscene_SetBackgroundSwitch(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetBackgroundSwitch_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  avatar::avatarInst_s* const target = support::supportBackgroundGetFirstBackgroundInst(cutInst->ws->scene);
  if (target == nullptr) {
    return;
  }
  model::modelInst_s* const model = target->_model.draw;
  if (model == nullptr) {
    return;
  }
  const uint32_t id = events->id;
  if (avatar::avatarModelIsSwitchPresent(model, id) == 0) {
    return;
  }
  avatar::avatarModelSetSwitchState(target, id, events->state);
}
DETIP_NATIVE(sub_821F52B0, cutsceneEventsCutscene_SetBackgroundSwitch);

// cutsceneEventsCutscene_Explode(cutInst, node, events, avatar, startEndFlag): at its start, the tagged avatar explodes
// from the event's origin and leaves the cutscene.
void cutsceneEventsCutscene_Explode(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Explode_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  const int8_t index = cutsceneInstGetIndex(cutInst, events->tag);
  if (index == -1) {
    return;
  }
  avatar::avatarInst_s* const target = ObjectAvatar(cutInst, index);
  support::supportAvatarFxExplodeFrom(target, events->preStopTimeToFade, events->timeFromTopToFade, 0, events->waitUntilLandedToFade, &events->explodeOrigin, 0);
  cutsceneInstRemoveObject(cutInst, index);
}
DETIP_NATIVE(sub_821F5318, cutsceneEventsCutscene_Explode);

// cutsceneEventsCutscene_SetDepthOfField(cutInst, node, events, avatar, startEndFlag): at the event's start, the scene's
// depth of field distances set from the event, in the order the level script's Set_DepthOfField sets them (name
// proposed; the IDB has no function at 0x821F5CF8).
void cutsceneEventsCutscene_SetDepthOfField(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetDepthOfField_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  float* const params = cutInst->ws->scene->dof.params;
  params[0] = events->nearBoundDistance;
  params[2] = events->nearFocusDistance;
  params[1] = events->farBoundDistance;
  params[3] = events->farFocusDistance;
}
DETIP_NATIVE(sub_821F5CF8, cutsceneEventsCutscene_SetDepthOfField);

// cutsceneEventsCutscene_SetDesaturation(cutInst, node, events, avatar, startEndFlag): while it runs, the screen's
// desaturation, gain and tint blend from the initial to the final values over the event (out and back when fadeOut);
// at its end they are left at the initial values with fadeOut, else at the final ones. The tint keeps its three
// channels apart while blending, but the end sets all three from the red channel, as the original does.
void cutsceneEventsCutscene_SetDesaturation(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetDesaturation_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  draw::drawDesaturation_s* desaturation = draw::drawGetDesaturation();
  if (startEndFlag == kEventEnd) {
    float grey;
    desaturation->enabled = 1;
    if (events->fadeOut != 0) {
      desaturation->gain = events->initialGainScalar;
      desaturation->desaturate = events->initialDesaturateScalar;
      grey = ChannelFloat(events->initialRgb[0]) * kOneOver255;
    } else {
      desaturation->gain = events->finalGainScalar;
      desaturation->desaturate = events->finalDesaturateScalar;
      grey = ChannelFloat(events->finalRgb[0]) * kOneOver255;
    }
    const uint8_t green = ChannelByte(grey * k255);
    const uint8_t blue = ChannelByte(grey * k255);
    const uint8_t red = ChannelByte(grey * k255);
    desaturation->rgb[2] = blue;
    desaturation->rgb[1] = green;
    desaturation->rgb[0] = red;
    return;
  }
  if (startEndFlag != kEventDuring) {
    return;
  }
  float t = ml::mlMap(cutInst->localTimer, events->common.startSeconds, events->common.endSeconds, 0.0f, 1.0f);
  if (events->fadeOut != 0) {
    t *= 2.0f;
    if (t > 1.0f) {
      t = 2.0f - t;
    }
  }
  const float initialRed = ChannelFloat(events->initialRgb[0]);
  const float initialGreen = ChannelFloat(events->initialRgb[1]);
  const float initialBlue = ChannelFloat(events->initialRgb[2]);
  const float deltaRed = ChannelFloat(static_cast<int32_t>(events->finalRgb[0]) - static_cast<int32_t>(events->initialRgb[0]));
  const float deltaGreen = ChannelFloat(static_cast<int32_t>(events->finalRgb[1]) - static_cast<int32_t>(events->initialRgb[1]));
  const float deltaBlue = ChannelFloat(static_cast<int32_t>(events->finalRgb[2]) - static_cast<int32_t>(events->initialRgb[2]));
  const float initialDesaturate = events->initialDesaturateScalar;
  const float initialGain = events->initialGainScalar;
  const float deltaGain = events->finalGainScalar - initialGain;
  const float deltaDesaturate = events->finalDesaturateScalar - initialDesaturate;
  desaturation->enabled = 1;
  desaturation->gain = initialGain + deltaGain * t;
  const float blue = initialBlue + deltaBlue * t;
  const float green = initialGreen + deltaGreen * t;
  desaturation->desaturate = initialDesaturate + deltaDesaturate * t;
  const float red = initialRed + deltaRed * t;
  const uint8_t redByte = ChannelByte((red * kOneOver255) * k255);
  const uint8_t blueByte = ChannelByte((blue * kOneOver255) * k255);
  const uint8_t greenByte = ChannelByte((green * kOneOver255) * k255);
  desaturation->rgb[0] = redByte;
  desaturation->rgb[2] = blueByte;
  desaturation->rgb[1] = greenByte;
}
DETIP_NATIVE(sub_821F5388, cutsceneEventsCutscene_SetDesaturation);

}  // namespace detip::native::cutscene
