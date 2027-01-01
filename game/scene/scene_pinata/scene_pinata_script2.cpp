// scene_pinata_script2, native: the pinata garden's own scene script commands (the garden's size and width, its flags,
// its time spline and time of day, the ui master scene and the pinata scripts it queues), and the auto save's wait for
// the player's cursor to keep still.

#include "game/scene/scene_region.h"

#include <cstring>

#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_region_pending.h"
#include "game/scene/scene_types.h"
#include "game/script/script_types.h"
#include "ml/ml_vec_b3.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float kTimerEpsilon = 0.001f;       // 0x8204A4A0
constexpr float kStillEpsilon = 0.0001f;      // 0x82161404
constexpr float kSecondsPerHour = 3600.0f;    // 0x8216144C
constexpr float kSecondsPerMinute = 60.0f;    // 0x821611C0

// The app's scene units, and the type of a running one.
constexpr uint32_t kAppSceneUnitCount = 5;
constexpr int32_t kUnitTypeRunning = 1;

// The serialise manager's stage from which a save is being loaded; the ui master scene is pushed only before it.
constexpr int32_t kStageLoading = 2;

// The ui master scene's app id and how it is pushed: started in mode 1, loaded at once, not made active, ticking while
// inactive.
constexpr int32_t kUIMasterSceneId = 2;
constexpr int32_t kUIMasterSceneStartMode = 1;

// The tag whose usability picks the profile command's width asset.
constexpr int32_t kTagWorldWidth = 26;

// The most pinata scripts that wait to run.
constexpr uint32_t kQueuedScriptsMax = 10;

// The bytes of an aid's text a scene label holds.
constexpr uint32_t kLabelSize = 128;

// The commands of scenePinataScript2Execute: the level script ops 0xB8 to 0xC3 less 0xB8, by the beta's dbScript
// structures (docs/re/level_scripts.md, game/script/script_types.h). Retail's 0xBA does nothing, and 0xC3 (the time of day) is retail's own.
enum Command : uint32_t {
  kSetGardenSize = 0,
  kSetHaveDiggableSurface = 1,
  kSetDefaultGardenDesc = 2,
  kSetTimeSpline = 3,
  kUIMasterScene = 4,
  kUnlockStuff = 5,
  kSetGardenWidthFromProfile = 6,
  kSetHaveTables = 7,
  kRunTutorialOnSceneBegin = 8,
  kSetGrowthAnims = 9,
  kRunPinataScript = 10,
  kSetTimeOfDay = 11,
};

// What every command returns: done.
constexpr uint32_t kCommandDone = 2;

// A countdown timer less the frame's seconds, held at 0 once it runs out. True when it ran out this frame.
bool CountDown(float* timer) {
  const float left = *timer - app::appGetDeltaTick();
  *timer = left;
  if (left > 0.0f) {
    return false;
  }
  *timer = 0.0f;
  return true;
}

}  // namespace

// meScenePinataSavingCursorIdle(ready) (name proposed; the source map lists it under script2, but it is the saving
// code's): once the running scene's delay ran out, the time the player's cursor keeps still is counted down; when it
// runs out *ready is set. A cursor that moved starts the count again.
void meScenePinataSavingCursorIdle(int32_t* ready) {
  app::appScene_s* const scene = app::appSceneGetReallyActiveScene();
  if (scene == nullptr) {
    return;
  }
  uint32_t unit = 0;
  while (scene != app::appSceneWorkspaceGetUnitScene(unit)) {
    ++unit;
    if (!(unit < kAppSceneUnitCount)) {
      return;
    }
  }
  if (app::appSceneWorkspaceGetUnitType(unit) != kUnitTypeRunning) {
    return;
  }
  // The saving workspace's still test (0x83DBEDA0): its delay timer (+36), the time left (+48), the cursor's last
  // position (+52) and whether the count was started (+76).
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  float* const delay = &saving->timers[kSavingTimerStillDelay];
  const float waited = *delay;
  bool delayOver = false;
  if (waited > 0.0f) {
    delayOver = CountDown(delay);
  }
  if (!delayOver && *delay > kTimerEpsilon) {
    return;
  }
  const float stillTime = scenePinataSavingGetSettings().stillTime;
  float* const timeLeft = &saving->stillTime;
  int32_t* const started = &saving->stillStarted;
  if (*started == 0) {
    *timeLeft = stillTime;
    *started = 1;
  }
  cursor::cursorInst_s* cursor = scene->game->cursorTargets.cursorShown;
  if (cursor::cursorInstHasPartner(cursor) != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  ml::mlVec pos;
  avatar::avatarPosGet(cursor::cursorInstGetAvatar(cursor), &pos);
  ml::mlVec* const lastPos = &saving->stillPosition;
  const bool still = ml::mlVecIsNearlyEqual(&pos, lastPos, kStillEpsilon);
  *lastPos = pos;
  if (still) {
    const float left = *timeLeft;
    if (left > 0.0f && CountDown(timeLeft)) {
      *ready = 1;
    } else if (!(*timeLeft > kTimerEpsilon)) {
      *ready = 1;
    }
  } else {
    *timeLeft = stillTime;
  }
  *started = 1;
}
DETIP_NATIVE(sub_82544D28, meScenePinataSavingCursorIdle);

// scenePinataScript2Execute(op, scene, command): one of the pinata scene script's commands on the scene's garden, its
// parameters the operands of the script's op record (the original is given the script entry, whose first word points
// at the op). Returns 2 (done).
uint32_t scenePinataScript2Execute(const script::scriptOp_s* op, app::appScene_s* scene, uint32_t command) {
  // Each command reads the garden when it needs it.
  const auto gardenMain = [scene] { return scene->game->garden.get(); };
  switch (command) {
    case kSetGardenSize: {
      // The garden's width is the largest one when just for fun, else the one in the width asset.
      const script::scriptOpPinataSetGardenSize_s* const data = &op->pinataSetGardenSize;
      if (player::playerInstGetJustForFunFlag() != 0) {
        garden::gardenMainSetParameters(gardenMain(), data->maxWidthOfGarden, data->widthOfPerimeter, data->depth, static_cast<uint32_t>(data->maxWidthOfGarden));
        return kCommandDone;
      }
      const void* const asset = asset::assetManOpen_821D1CD0(data->gardenWidth);
      garden::gardenMainSetParameters(gardenMain(), data->maxWidthOfGarden, data->widthOfPerimeter, data->depth, static_cast<uint32_t>(static_cast<const garden::gardenWidthLevel_s*>(asset)->width));
      asset::assetManCloseData(asset);
      return kCommandDone;
    }
    case kSetHaveDiggableSurface:
      *garden::gardenMainGetHaveDiggableSurface(gardenMain()) = op->pinataSetHaveDiggableSurface.haveDiggableSurface;
      return kCommandDone;
    case kSetDefaultGardenDesc:
      return kCommandDone;
    case kSetTimeSpline:
      asset::CopyAid(garden::gardenMainGetTimeSplineAid(gardenMain()), op->pinataSetTimeSpline.timeSplineAid);
      return kCommandDone;
    case kUIMasterScene: {
      if (!(serialise::serialiseManagerGetStage() < kStageLoading)) {
        return kCommandDone;
      }
      char label[kLabelSize];
      asset::assetDbFindByHash(label, op->pinataUIMasterScene.scriptAid);
      app::appScenePush(scene, label, kUIMasterSceneId, kUIMasterSceneStartMode, 1, 0, 1);
      return kCommandDone;
    }
    case kUnlockStuff:
      if (op->pinataUnlockStuff.unlockBasicsOnly != 0) {
        *garden::gardenMainGetUnlockBasics(gardenMain()) = 1;
      } else {
        *garden::gardenMainGetUnlockAll(gardenMain()) = 1;
      }
      return kCommandDone;
    case kSetGardenWidthFromProfile: {
      // Unless just for fun or the profile gives the garden's width: the width in the fallback asset when the world width
      // tag is usable, else the one in the second.
      if (player::playerInstGetJustForFunFlag() != 0) {
        return kCommandDone;
      }
      const script::scriptOpPinataSetGardenWidthFromProfile_s* const data = &op->pinataSetGardenWidthFromProfile;
      if (garden::gardenMainUpdateGardenWidthFromProfile(gardenMain()) != 0) {
        return kCommandDone;
      }
      const uint8_t* const aid = support::supportPinataTagIsUsable(kTagWorldWidth) != 0 ? data->fallbackWidth : data->secondWidth;
      const void* const asset = asset::assetManOpen_821D1CD0(aid);
      garden::gardenMainUpdateGardenWidth(gardenMain(), static_cast<const garden::gardenWidthLevel_s*>(asset)->width);
      asset::assetManCloseData(asset);
      return kCommandDone;
    }
    case kSetHaveTables:
      *garden::gardenMainGetHaveTables(gardenMain()) = op->pinataSetHaveTables.haveTables;
      return kCommandDone;
    case kRunTutorialOnSceneBegin:
      *entity::entitySceneControlPinataScriptGetStartTutorial() = 1;
      return kCommandDone;
    case kSetGrowthAnims:
      *garden::gardenMainGetGrowthAnims(gardenMain()) = 1;
      return kCommandDone;
    case kRunPinataScript: {
      // A host or a single player game queues the pinata script to run, up to ten.
      if (live::liveSessionInstIsClient(0u) != 0) {
        return kCommandDone;
      }
      const uint8_t* const src = op->pinataRunPinataScript.scriptAid;
      uint32_t* const count = entity::entitySceneControlPinataScriptGetQueuedScriptCount();
      if (!(*count < kQueuedScriptsMax)) {
        return kCommandDone;
      }
      asset::CopyAid(entity::entitySceneControlPinataScriptGetQueuedScriptAid(*count), src);
      ++*count;
      return kCommandDone;
    }
    case kSetTimeOfDay: {
      // Hours, minutes and seconds as seconds.
      const script::scriptOpPinataSetTimeOfDay_s* const data = &op->pinataSetTimeOfDay;
      const float hours = static_cast<float>(data->hours);
      const float minutes = static_cast<float>(data->minutes);
      const float seconds = static_cast<float>(data->seconds);
      *garden::gardenMainGetTimeOfDay(gardenMain()) = minutes * kSecondsPerMinute + hours * kSecondsPerHour + seconds;
      return kCommandDone;
    }
    default:
      // The original jumps through its table without a range check.
      __builtin_trap();
  }
}
DETIP_NATIVE(sub_82544EF0, scenePinataScript2Execute);

}  // namespace detip::native::scene
