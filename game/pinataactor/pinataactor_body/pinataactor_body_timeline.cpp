// pinataactor_body_timeline, native: the pinata body's time line, the time control that runs its daily routine.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "game/stats/stats.h"
#include "core/native.h"

namespace detip::native::pinataactor {

namespace {

constexpr int32_t kTagClassNone = 46;  // the class without a name in the class names, named "Unknown" (0x8213F5FC)
constexpr char kNoName[] = "Unknown";
constexpr char kNameFormat[] = "aid_animevents_pinata_actor_%s_%s_timeline";  // 0x8213AF88
constexpr char kNameSuffix[] = "%s";                                           // 0x8212E204: kept for statsCommonGetAid

constexpr float kSecondsToDays = std::bit_cast<float>(0x37422E45u);  // 0x82161198, 1 / 86400
constexpr float kHoursToDays = std::bit_cast<float>(0x3D2AAAABu);    // 0x821612BC, 1 / 24

// The bytes of the time line's aid and of the buffer its format is built in.
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kNameBufferSize = 2048;

// The buffer the time line asset's format is built in (0x83E9ECB0, a file static the guest shares with the mind's
// meFindScriptTableEntryWithFilter; nothing reads it after the call).
char* NameBuffer() {
  static char buffer[kNameBufferSize];
  return buffer;
}

}  // namespace

// pinataactorBodyTimeLineConstruct(body, scene): the body's time control from the time line asset of its actor's class
// (the class name and a suffix): cleared, set up from the asset, started at a random point between the stats' two
// start hours and caught up to the scene's time of day. Without the asset the time control is only cleared.
void pinataactorBodyTimeLineConstruct(pinataactorBodyInst_s* body, app::appScene_s* scene) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  const int32_t tagClass = static_cast<int32_t>(avatar::avatarInstGetType(actor));
  const char* name = tagClass == kTagClassNone ? kNoName : support::supportPinataTagClassName(tagClass);
  char* format = NameBuffer();
  libcmt::sprintf_s(format, kNameBufferSize, kNameFormat, name, kNameSuffix);
  char aid[kAidTextSize];
  const stats::statsCommon_s* actorStats = ActorStats(actor);
  if (actorStats == nullptr || stats::statsCommonGetAid(actorStats, aid, format) == 0) {
    std::memset(&body->timeCtrl, 0, sizeof(body->timeCtrl));
    return;
  }
  const stats::statsCommon_s* stats = JuiceStats(actor);
  const float earliest = stats::statsCommonGetTimeLineEarliestHour(stats);
  const float latest = stats::statsCommonGetTimeLineLatestHour(stats);
  const pinata::pinataClockState_s* clock = app::appSceneGetClockState(scene);
  const float timeOfDay = pinata::pinataClockStateGetSecondsOfDay(clock) * kSecondsToDays;
  std::memset(&body->timeCtrl, 0, sizeof(body->timeCtrl));
  support::supportPinataTimeCtrlInit(&body->timeCtrl, aid, body);
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  const float earliestDays = earliest * kHoursToDays;
  const float latestDays = latest * kHoursToDays;
  const float t = random - 1.0f;
  const float rest = 1.0f - t;
  body->timeCtrl.offset = latestDays * rest + earliestDays * t;
  support::supportPinataTimeCtrlAlloc(&body->timeCtrl, timeOfDay);
}
DETIP_NATIVE(sub_82505408, pinataactorBodyTimeLineConstruct);

}  // namespace detip::native::pinataactor
