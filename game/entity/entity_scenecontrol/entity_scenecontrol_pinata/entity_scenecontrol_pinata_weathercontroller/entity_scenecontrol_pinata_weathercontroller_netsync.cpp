// entity_scenecontrol_pinata_weathercontroller_netsync, native: the weather controller's net sync: its create message
// (the weather's blends, the rainbow and the weather's forced flag), the weather state sent to the other boxes and
// received, and the weather change the host announces.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_weathercontroller.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/fx/fx_types.h"
#include "game/weather/weather_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataWeatherControllerInst_s;
using CreateParams = entitySceneControlPinataWeatherControllerNetSyncCreateParams_s;

constexpr uint32_t kCreateFields = 17;
constexpr uint32_t kMsgWeatherState = 256;
constexpr uint32_t kMsgWeatherChange = 257;

// A blend's value, its target and the time it has left (0 when none is due).
entitySceneControlPinataWeatherBlend_s BlendValues(const ml::mlFloatBlend_s* blend) {
  entitySceneControlPinataWeatherBlend_s values;
  values.value = blend->value;
  values.target = blend->to;
  float left = 0.0f;
  const float due = blend->blendTime - blend->elapsedTime;
  if (due > 0.0f) {
    left = due;
  }
  values.timeLeft = left;
  return values;
}

// Whether the controller runs in the active scene.
bool InActiveScene(const Inst* inst) {
  return inst->base.scene.get() == app::appSceneGetSceneById(1);
}

}  // namespace

// entitySceneControlPinataWeatherControllerNetSyncGetCreateSize(inst): the create message's bits, the create pack's.
uint32_t entitySceneControlPinataWeatherControllerNetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return net::netPackInstGetSizeInBits(net::netPackWeatherGetCreatePack());
}
DETIP_NATIVE(sub_82412760, entitySceneControlPinataWeatherControllerNetSyncGetCreateSize);

// entitySceneControlPinataWeatherControllerNetSyncPackCreate(inst, buffer, bit): with a scene, the weather's four
// blends (value, target, time left each), then whether there is a rainbow, its fade, the forced rainbow, the weather's
// forced flag and the rainbow's angle (wrapped to 0 and up) packed; the message's bit moves past its fields.
void entitySceneControlPinataWeatherControllerNetSyncPackCreate(obj::objInst_s* object, uint8_t* buffer, uint32_t* bit) {
  Inst* const inst = reinterpret_cast<Inst*>(object);
  net::netPackInst_s* const pack = net::netPackWeatherGetCreatePack();
  app::appScene_s* const scene = inst->base.scene;
  if (scene != nullptr) {
    weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
    uint32_t index = 0;
    for (const ml::mlFloatBlend_s* blend : {&weather->cloudCover, &weather->precipitationLevel, &weather->windSpeed, &weather->windDirection}) {
      const entitySceneControlPinataWeatherBlend_s values = BlendValues(blend);
      net::netPackInstCompressTo(pack, buffer, &values.value, index++, *bit);
      net::netPackInstCompressTo(pack, buffer, &values.target, index++, *bit);
      net::netPackInstCompressTo(pack, buffer, &values.timeLeft, index++, *bit);
    }
    fx::effectPinataRainbow* const rainbow = inst->rainbow;
    const uint32_t hasRainbow = rainbow != nullptr ? 1u : 0u;
    const float fade = rainbow != nullptr ? rainbow->endHour : 0.0f;
    float angle = rainbow != nullptr ? rainbow->yaw : 0.0f;
    while (angle < 0.0f) {
      angle += ml::kTwoPi;
    }
    net::netPackInstCompressTo(pack, buffer, &hasRainbow, 12, *bit);
    net::netPackInstCompressTo(pack, buffer, &fade, 13, *bit);
    net::netPackInstCompressTo(pack, buffer, &inst->isForcedRainbow, 14, *bit);
    net::netPackInstCompressTo(pack, buffer, &weather->isMistOverrideActive, 15, *bit);
    net::netPackInstCompressTo(pack, buffer, &angle, 16, *bit);
  }
  *bit += net::netPackInstGetSizeInBits(pack);
}
DETIP_NATIVE(sub_824121D8, entitySceneControlPinataWeatherControllerNetSyncPackCreate);

// entitySceneControlPinataWeatherControllerNetSyncUnpackCreate(inst, params, buffer, bit): the create message's 17
// fields unpacked into the parameters; the message's bit moves past them.
void entitySceneControlPinataWeatherControllerNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bit) {
  net::netPackInst_s* const pack = net::netPackWeatherGetCreatePack();
  CreateParams* const create = reinterpret_cast<CreateParams*>(params);
  float* const blends = &create->blends[0].value;
  for (uint32_t index = 0; index < 12; ++index) {
    net::netPackInstCompressFrom(pack, buffer, &blends[index], index, *bit);
  }
  net::netPackInstCompressFrom(pack, buffer, &create->hasRainbow, 12, *bit);
  net::netPackInstCompressFrom(pack, buffer, &create->rainbowFade, 13, *bit);
  net::netPackInstCompressFrom(pack, buffer, &create->forcedRainbow, 14, *bit);
  net::netPackInstCompressFrom(pack, buffer, &create->sceneWeather, 15, *bit);
  net::netPackInstCompressFrom(pack, buffer, &create->rainbowShowAt, kCreateFields - 1, *bit);
  *bit += net::netPackInstGetSizeInBits(pack);
}
DETIP_NATIVE(sub_82412590, entitySceneControlPinataWeatherControllerNetSyncUnpackCreate);

// entitySceneControlPinataWeatherControllerNetSyncCreateExecute(scene, params): the weather controller made from the
// net: the default controller's asset id set in the parameters, the controller created and the received weather
// copied in (its blends' values, targets and times, the rainbow and the forced flag). The controller.
obj::objInst_s* entitySceneControlPinataWeatherControllerNetSyncCreateExecute(obj::objInst_s* scene, obj::objNetSyncCreateParams_s* params) {
  CreateParams* const create = reinterpret_cast<CreateParams*>(params);
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag("aid_objparams_pinata_scenecontrol_weather_defaultcontroller", aid);
  CopyAssetId(create->base.objParamsAid, aid);
  obj::objInst_s* const object = scene::_sceneControlNetSyncCreateExecute(scene, params);
  if (object == nullptr) {
    return nullptr;
  }
  Inst* const inst = reinterpret_cast<Inst*>(object);
  inst->cloud = create->blends[0];
  inst->rain = create->blends[1];
  inst->windSpeed = create->blends[2];
  inst->windDirection = create->blends[3];
  inst->hasRainbow = create->hasRainbow;
  inst->rainbowFade = create->rainbowFade;
  inst->forcedRainbow = create->forcedRainbow;
  inst->sceneWeather = create->sceneWeather;
  inst->rainbowShowAt = create->rainbowShowAt;
  return object;
}
DETIP_NATIVE(sub_82412770, entitySceneControlPinataWeatherControllerNetSyncCreateExecute);

// The weather state of the controller's scene sent to every connected box (message 256): its game id, the setting
// periods and the weather values kept to send (the four targets, instant and quick). Only in the active scene.
void entitySceneControlPinataWeatherControllerNetSync_meSendState(Inst* inst) {
  if (!InActiveScene(inst)) {
    return;
  }
  net::netPackInst_s* const pack = net::netPackWeatherGetStatePack();
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  const uint32_t bit = net::netPackCommonAvatarTo(buffer, &inst->base.objInstance._id.complete, 0, 1);
  const void* const fields[] = {&inst->periodsToKeepSameSetting, &inst->cloud.target, &inst->rain.target, &inst->windSpeed.target, &inst->windDirection.target, &inst->instant, &inst->quick};
  for (uint32_t i = 0; i < 7; ++i) {
    net::netPackInstCompressTo(pack, buffer, fields[i], i + 1, bit);
  }
  SendToSessionMembers(kMsgWeatherState, buffer, net::netPackInstGetSizeInBits(pack) + bit);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824128A8, entitySceneControlPinataWeatherControllerNetSync_meSendState);

// A weather state from the host (message 256) for the controller of the active scene: the periods, the four weather
// values, the instant flag and quick unpacked and set (meSetWeather).
void entitySceneControlPinataWeatherControllerNetSync_meHandleState(Inst* inst, live::liveMsg_s* msg, uint32_t size) {
  weather::weatherObject_s* const weather = app::appSceneGetWeather(inst->base.scene);
  if (!InActiveScene(inst)) {
    return;
  }
  net::netPackInst_s* const pack = net::netPackWeatherGetStatePack();
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  const uint32_t bit = net::netPackInstGetSizeInBits(net::liveMsgsGetGameIdPack());
  int32_t periods = 0;
  float cloud = 0.0f;
  float rain = 0.0f;
  float windSpeed = 0.0f;
  float windDirection = 0.0f;
  uint32_t instant = 0;
  uint32_t quick = 0;
  void* const fields[] = {&periods, &cloud, &rain, &windSpeed, &windDirection, &instant, &quick};
  for (uint32_t i = 0; i < 7; ++i) {
    net::netPackInstCompressFrom(pack, buffer, fields[i], i + 1, bit);
  }
  entitySceneControlPinataWeatherController_meSetWeather(inst, weather, periods, instant, cloud, rain, windSpeed, windDirection, quick);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82412AE8, entitySceneControlPinataWeatherControllerNetSync_meHandleState);

// The weather change the host announces to every connected box (message 257): its game id, whether it is forced,
// then (forced) the three flags, and with a timer its length (the seconds times 10.625, whole).
void entitySceneControlPinataWeatherControllerNetSync_meSendChange(Inst* inst, uint32_t forced, uint32_t first, uint32_t second, uint32_t timed, float seconds) {
  constexpr float kTimerScale = 10.625f;  // 0x821619FC
  net::netPackInst_s* const boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  net::netPackInst_s* const bytePack = net::netPackPinataGetPack(net::kPinataPackByte);
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  uint32_t bit = net::netPackCommonAvatarTo(buffer, &inst->base.objInstance._id.complete, 0, 1);
  uint32_t value = forced != 0 ? 1u : 0u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bit);
  bit += net::netPackInstGetFirstEntryBits(boolPack);
  if (forced != 0) {
    bit += net::netPackPinataCompressBoolTo(buffer, first, bit);
    bit += net::netPackPinataCompressBoolTo(buffer, second, bit);
    bit += net::netPackPinataCompressBoolTo(buffer, timed, bit);
    if (timed != 0) {
      const float scaled = seconds * kTimerScale;
      value = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(scaled));
      net::netPackInstCompressTo(bytePack, buffer, &value, 0, bit);
      bit += net::netPackInstGetSizeInBits(bytePack);
    }
  }
  SendToSessionMembers(kMsgWeatherChange, buffer, bit);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82412C90, entitySceneControlPinataWeatherControllerNetSync_meSendChange);

}  // namespace detip::native::entity::scenecontrol
