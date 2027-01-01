// support_pinata_time, native: the garden clock. The time of day runs in seconds (0 to 86400) at the clock's time
// scale, shaped by an optional curve over the day; each new day makes a new batch of hidden items, the host sends the
// time to the other boxes once a minute, and a time warp eases the time scale up and down again across a part of the
// day.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "ml/ml_spline.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

constexpr uint32_t kCurveKeys = 24;
constexpr int32_t kSceneIdFrontEnd = 4;  // no time sent from the scene with this id
constexpr int32_t kModeActive = 4;       // the game session's mode while it runs

constexpr uint32_t kMsgTime = 70;
constexpr uint32_t kChannel = 6;
constexpr uint32_t kSendMode = 2;
constexpr uint32_t kSendToAll = 0xFFFFFFFFu;

constexpr float kNineTenths = std::bit_cast<float>(0x3F666666u);      // 0x82048198, 0.9
constexpr float kSecondsPerDay = std::bit_cast<float>(0x47A8C000u);   // 0x821611B0, 86400
constexpr float kDaysPerSecond = std::bit_cast<float>(0x37422E45u);   // 0x82161198, 1 / 86400
constexpr float kDaysPerHour = std::bit_cast<float>(0x3D2AAAABu);     // 0x821612BC, 1 / 24
constexpr float kTimerDone = std::bit_cast<float>(0x38D1B717u);       // 0x82161404, 0.0001
constexpr float kUpdateSeconds = std::bit_cast<float>(0x42700000u);   // 0x821611C0, 60
constexpr float kWarpSlow = std::bit_cast<float>(0x42F00000u);        // 0x821613FC, 120
constexpr float kWarpFast = std::bit_cast<float>(0x463B8000u);        // 0x82161A5C, 12000

constexpr const char* kNameTime = "time";                            // 0x8210DCE8
constexpr const char* kNameSendUpdate = "sendUpdate";                // 0x82149AE4
constexpr const char* kNameLastTime = "lastTime";                    // 0x82149AF0
constexpr const char* kNameDeltaTime = "deltaTime";                  // 0x82149AFC
constexpr const char* kNameTimeScale = "timeScale";                  // 0x82149B08
constexpr const char* kNameDaysPassed = "daysPassed";                // 0x82149B14
constexpr const char* kNameEnableTime = "enableTime";                // 0x82149B20
constexpr const char* kNameUpdateTimer = "updateTimer";              // 0x82149B2C
constexpr const char* kNameHasInitialNetSync = "hasInitialNetSync";  // 0x82149B38
constexpr const char* kNameWarp = "warp";                            // 0x82149B4C
constexpr const char* kNameActive = "active";                        // 0x8210B864
constexpr const char* kNameStartTime = "startTime";                  // 0x82149B54
constexpr const char* kNameEndTime = "endTime";                      // 0x82149B60

constexpr uint32_t kWarpStructureType = 19;

// An hour of the day (0 to 24) as seconds, clamped to the day (fsel keeps a negative at 0, a NaN goes to 0 too).
float HourSeconds(float hours) {
  const float days = hours * kDaysPerHour;
  const float clamped = days > 1.0f ? 1.0f : std::max(0.0f, days);
  return clamped * kSecondsPerDay;
}

}  // namespace

// supportPinataTimeTick(clock): the clock moved on by this frame's step (at the scene's and the clock's time scale,
// shaped by the curve), a new day started for each 86400 seconds passed, the time sent once a minute outside the front
// end, and the warp's time scale eased from 120 up to 12000 and down again across its part of the day.
void supportPinataTimeTick(pinata::pinataClockState_s* clock) {
  app::appScene_s* const scene = garden::gardenMainGetScene(clock->garden);
  float delta = 0.0f;
  if (clock->enableTime != 0) {
    const float frame = scene->timer.pauseTimer > 0.0f ? 0.0f : scene->timer.scale * app::appGetDeltaTick();
    const float scaled = clock->timeScale * frame;
    const asset::assetMiscFloats_s* const curve = clock->curve;
    float shape = 1.0f;
    if (curve != nullptr) {
      shape = ml::mlSplineCatmullRom(kCurveKeys, clock->lastTime * kDaysPerSecond, curve->values.data(), 1);
    }
    delta = shape * scaled;
  }
  const float before = clock->time;
  clock->deltaTime = delta;
  clock->lastTime = before;
  clock->time = before + delta;
  while (!(clock->time < kSecondsPerDay)) {
    const int32_t days = clock->daysPassed;
    clock->time -= kSecondsPerDay;
    clock->daysPassed = days + 1;
    garden::gardenHiddenItemsGenerateNewBatchOfItems(clock->garden);
  }
  if (game::gameLiveSessionGetTimeSyncBlocked() == 0 && SceneIdOf(scene, 0) != kSceneIdFrontEnd) {
    scene::sceneTimerCountDown(&scene->timer, &clock->updateTimer);
    if (clock->updateTimer < kTimerDone) {
      clock->updateTimer = kUpdateSeconds;
      supportPinataSendTimeAsEvent(clock);
    }
  }
  if (clock->warp.active == 0) {
    return;
  }
  float day = clock->time * kDaysPerSecond;
  const float start = clock->warp.startTime;
  if (day < start) {
    day += 1.0f;
  }
  const float progress = ml::mlMap(day, start, clock->warp.endTime, 0.0f, 1.0f);
  float scale;
  if (!(progress > 0.1f)) {
    scale = ml::mlMap(progress, 0.0f, 0.1f, kWarpSlow, kWarpFast);
  } else if (!(progress < kNineTenths)) {
    scale = ml::mlMap(progress, kNineTenths, 1.0f, kWarpFast, kWarpSlow);
  } else {
    scale = kWarpFast;
  }
  clock->timeScale = scale;
  if (!(progress < 1.0f)) {
    clock->warp.active = 0;
  }
}
DETIP_NATIVE(sub_825A45B8, supportPinataTimeTick);

// supportPinataTimeGetJustPassedTime(clock, day): whether the clock passed the time of day (a fraction of the day)
// during the last tick, across midnight too.
int32_t supportPinataTimeGetJustPassedTime(const pinata::pinataClockState_s* clock, float day) {
  const float now = clock->time;
  const float last = clock->lastTime;
  const float seconds = day * kSecondsPerDay;
  if (now == last) {
    return 0;
  }
  if (now > last) {
    return !(seconds < last) && seconds < now ? 1 : 0;
  }
  if (!(seconds < last)) {
    return 1;
  }
  return seconds < now ? 1 : 0;
}
DETIP_NATIVE(sub_825A4818, supportPinataTimeGetJustPassedTime);

// supportPinataTimeIsBetweenHours(clock, from, to): whether the time of day lies from the first hour to the second,
// across midnight when the first is the later one.
int32_t supportPinataTimeIsBetweenHours(const pinata::pinataClockState_s* clock, float from, float to) {
  const float start = HourSeconds(from);
  const float end = HourSeconds(to);
  const float now = clock->time;
  if (start > end) {
    if (!(now < start)) {
      return 1;
    }
    return !(now < end) ? 0 : 1;
  }
  if (now < start) {
    return 0;
  }
  return now < end ? 1 : 0;
}
DETIP_NATIVE(sub_825A4870, supportPinataTimeIsBetweenHours);

// supportPinataSendTimeAsEvent(clock): on the host of an active session (or with no session), the time of day as a
// fraction of the day sent to every other box as message 70.
void supportPinataSendTimeAsEvent(const pinata::pinataClockState_s* clock) {
  if (game::gameLiveSessionGetMode() != kModeActive) {
    return;
  }
  const live::liveSessionInst_s* const session = game::gameLiveSessionGetSession();
  if (session != nullptr && live::liveSessionInstGetJoined(session) != 0 && live::liveSessionInstGetHosting(session) == 0) {
    return;
  }
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1u));
  const float data = clock->time * kDaysPerSecond;
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, 0u, 0u);
  live::liveSessionGroupSendMessage(live::liveSessionsGetCurrent(), kSendMode, kSendToAll, 1u, kMsgTime, kChannel, &data, buffer, bits, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825A4900, supportPinataSendTimeAsEvent);

// supportPinataTimeStaticWorkspace_Serialise(stream, sendUpdate): the one sendUpdate word.
int32_t supportPinataTimeStaticWorkspace_Serialise(serialise::serialiseStream_s* stream, uint32_t* sendUpdate) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*sendUpdate)));
  serialise::RWInt(stream, sendUpdate, kNameSendUpdate);
  return 1;
}
DETIP_NATIVE(sub_825A4A10, supportPinataTimeStaticWorkspace_Serialise);

// supportPinataTimeWorkspace_Serialise(stream, clock): the clock's fields and its warp as a sub structure; a warp a
// read could not begin is cleared and the stream fails. The warp's end result is not checked, as in the original.
int32_t supportPinataTimeWorkspace_Serialise(serialise::serialiseStream_s* stream, pinata::pinataClockState_s* clock) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinata::pinataClockState_s)));
  serialise::RWFloat(stream, &clock->time, kNameTime);
  serialise::RWFloat(stream, &clock->lastTime, kNameLastTime);
  serialise::RWFloat(stream, &clock->deltaTime, kNameDeltaTime);
  serialise::RWFloat(stream, &clock->timeScale, kNameTimeScale);
  serialise::RWInt(stream, &clock->daysPassed, kNameDaysPassed);
  serialise::RWBool(stream, &clock->enableTime, kNameEnableTime);
  serialise::RWFloat(stream, &clock->updateTimer, kNameUpdateTimer);
  serialise::RWBool(stream, &clock->hasInitialNetSync, kNameHasInitialNetSync);
  pinata::pinataClockWarp_s* const warp = &clock->warp;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, warp, kNameWarp, kWarpStructureType, 0u) == 0) {
    if (stream->streamType == serialise::kStreamRead) {
      std::memset(warp, 0, sizeof(*warp));
    }
    stream->success = 0;
    return 1;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*warp)));
  serialise::RWBool(stream, &warp->active, kNameActive);
  serialise::RWFloat(stream, &warp->startTime, kNameStartTime);
  serialise::RWFloat(stream, &warp->endTime, kNameEndTime);
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_825A4AA8, supportPinataTimeWorkspace_Serialise);

}  // namespace detip::native::support

namespace detip::native::pinata {

// The clock's fields as other modules read them (support_pinata_msg.h).

float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state) {
  return state->time;
}

float pinataClockStateGetSecondsOfDayBefore(const pinataClockState_s* state) {
  return state->lastTime;
}

float pinataClockStateGetSecondsDelta(const pinataClockState_s* state) {
  return state->deltaTime;
}

float pinataClockStateGetTickSeconds(const pinataClockState_s* state) {
  return state->deltaTime;
}

float pinataClockStateGetDayLength(const pinataClockState_s* state) {
  return state->timeScale;
}

float pinataClockStateGetTimeScale(const pinataClockState_s* clock) {
  return clock->timeScale;
}

float pinataClockStateGetGameHoursPerSecond(const pinataClockState_s* state) {
  return state->timeScale;
}

// The clock's word at +36, nonzero while the weather follows it. Native only.
uint32_t pinataClockStateGetLit(const pinataClockState_s* state) {
  return state->hasInitialNetSync;
}

}  // namespace detip::native::pinata
