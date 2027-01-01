// bif_part_group_branch_tick, native: a plant branch's tick (its modes' steps), its children by growth stage, its
// stage from its anim's progress (telling the children of a newly reached stage), whether the other branches are
// catching up, and its water effect.

#include <algorithm>
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "ml/ml_scalar.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

constexpr int32_t kStageCount = 5;
constexpr int32_t kStageGrown = 5;

constexpr uint32_t kMsgCatchingUp = 392;
constexpr uint32_t kMsgStageReached = 393;
constexpr uint32_t kMsgGetWaterLevel = 283;  // value: the owner's water level
constexpr uint32_t kMsgCatchUp = 388;

constexpr float kStagesNegated = -4.0f;  // 0x821611B8

bifPartInst_s* Part(bifPartGroupBranchInst_s* branch) {
  return &branch->__bifPartGroup.__bifPart;
}

// The first child of a stage and the child after one, through the branch's class.
bifPartInst_s* FirstChild(bifPartInst_s* branch, int32_t stage) {
  return PartFuncs(branch)->getFirstChild(branch, static_cast<uint32_t>(stage));
}

bifPartInst_s* NextChild(bifPartInst_s* branch, bifPartInst_s* child) {
  return PartFuncs(branch)->getNextChild(branch, child);
}

// The stage a progress above 0 reaches: 1 and the whole quarters of it (fctiwz of -4 times it, taken from 1).
int32_t StageOf(float progress) {
  return 1 - fpu::ConvertToInt32TowardZero(static_cast<double>(progress * kStagesNegated));
}

bool IsHappy(avatar::avatarInst_s* owner) {
  return support::supportPinataMsg_Send_IsHappy(owner) != 0;
}

// The extremity ticked by its interval; whether it is blocked.
bool TickExtremity(bifPartGroupBranchInst_s* branch) {
  _bifPartGroupBranchInstTickExtremitiesByInterval(branch);
  return branch->extremity.isBlocked != 0;
}

// The owner told to catch the other branches up (message 388 with the branch's uid and growth stage and arg 0
// cleared).
void TellOwnerToCatchUp(bifPartGroupBranchInst_s* branch) {
  bifPartInst_s* part = Part(branch);
  const uint32_t uid = part->uid;
  const int32_t growthStage = part->growthStage;
  avatar::avatarInst_s* owner = part->owner;
  bifMsg_s msg;
  MsgInit(&msg, kMsgCatchUp);
  msg.value.u = uid;
  msg.pass = 1;
  msg.growthStage.i = growthStage;
  msg.arg[0].u = 0;
  SendObjMessage(owner, &msg);
}

// Mode 3 (catching up): once the extremity is blocked it waits (mode 6), and the owner is told to catch the others up
// when they are not; otherwise once the progress reaches the target the anim is set there at the hidden speed and it
// grows on (mode 5 while the others still catch up, else mode 2 and the owner told).
void TickCatchUp(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  bifPartGroupBranch_meTickWaterFX(branch, owner);
  if (TickExtremity(branch)) {
    _bifPartGroupBranchInstSetMode(branch, kBranchModeWaiting);
    if (bifPartGroupBranch_meCheckIfOtherBranchesAreCatchingUp(branch) == 0) {
      TellOwnerToCatchUp(branch);
    }
    return;
  }
  const float target = branch->progressToCatchUpTo;
  if (Part(branch)->progress < target) {
    return;
  }
  avatar::animMixerSetStreamCycle(branch->anim.mixer, branch->anim.animStreamId, target);
  bifAnimSetAnimSpeed(&branch->anim, branch->hiddenSpeed);
  if (bifPartGroupBranch_meCheckIfOtherBranchesAreCatchingUp(branch) != 0) {
    _bifPartGroupBranchInstSetMode(branch, kBranchModePaused);
    return;
  }
  _bifPartGroupBranchInstSetMode(branch, kBranchModeGrowing);
  TellOwnerToCatchUp(branch);
}

}  // namespace

// _bifPartGroupBranchInstTickChildren(part): once the branch has reached a stage, the children of all five stages
// ticked.
void _bifPartGroupBranchInstTickChildren(bifPartInst_s* part) {
  if (AsPart<bifPartGroupBranchInst_s>(part)->progressStage <= 0) {
    return;
  }
  for (int32_t stage = 0; stage < kStageCount; ++stage) {
    for (bifPartInst_s* child = FirstChild(part, stage); child != nullptr; child = NextChild(part, child)) {
      PartFuncs(child)->tick(child);
    }
  }
}
DETIP_NATIVE(sub_822B4858, _bifPartGroupBranchInstTickChildren);

// bifPartGroupBranchInstTickCalculateProgressStage(branch): the growth stage by mode: 0 before growing (modes 0, 1 and
// 7, progress 0), 5 once grown (8 and 9, progress 1), else 1 and the whole quarters of the anim's progress (mode 11
// keeps the last progress). Never below the stage already reached.
int32_t bifPartGroupBranchInstTickCalculateProgressStage(bifPartGroupBranchInst_s* branch) {
  int32_t stage = 0;
  bifPartInst_s* part = Part(branch);
  switch (branch->mode) {
    case 0:
    case kBranchModeStart:
    case kBranchModeHidden:
      part->progress = 0.0f;
      break;
    case kBranchModeGrown:
    case kBranchModeGrownCatchUp:
      stage = kStageGrown;
      part->progress = 1.0f;
      break;
    case kBranchModeSetCycle: {
      const float progress = part->progress;
      if (!(progress <= 0.0f)) {
        stage = StageOf(progress);
      }
      break;
    }
    case kBranchModeGrowing:
    case kBranchModeCatchUp:
    case kBranchModeWilting:
    case kBranchModePaused:
    case kBranchModeWaiting:
    case kBranchModeStunted: {
      const float progress = bifAnimGetNormalisedProgress(&branch->anim);
      part->progress = progress;
      if (!(progress <= 0.0f)) {
        stage = StageOf(progress);
      }
      break;
    }
    default:
      break;
  }
  const int32_t reached = branch->progressStage;
  return std::max(reached, stage);
}
DETIP_NATIVE(sub_822B48E8, bifPartGroupBranchInstTickCalculateProgressStage);

// bifPartGroupBranch_meCheckIfOtherBranchesAreCatchingUp(branch): message 392 (the branch's uid and growth stage) sent
// to the branch's owner; what the owner answers in arg 0.
uint32_t bifPartGroupBranch_meCheckIfOtherBranchesAreCatchingUp(bifPartGroupBranchInst_s* branch) {
  bifPartInst_s* part = Part(branch);
  bifMsg_s msg;
  const uint32_t uid = part->uid;
  const int32_t growthStage = part->growthStage;
  avatar::avatarInst_s* owner = part->owner;
  MsgInit(&msg, kMsgCatchingUp);
  msg.value.u = uid;
  msg.growthStage.i = growthStage;
  msg.pass = 1;
  msg.arg[0].u = 0;
  SendObjMessage(owner, &msg);
  return msg.arg[0].u;
}
DETIP_NATIVE(sub_822B4B18, bifPartGroupBranch_meCheckIfOtherBranchesAreCatchingUp);

// bifPartGroupBranch_meTickUpdateBranchProgressStage(branch): unless progress updates are ignored, the stage worked out
// again; when it went up, message 393 is sent to every child of the stage below the new one.
void bifPartGroupBranch_meTickUpdateBranchProgressStage(bifPartGroupBranchInst_s* branch) {
  if (branch->shouldIgnoreProgressUpdate != 0) {
    return;
  }
  const float before = static_cast<float>(branch->progressStage);
  const int32_t stage = bifPartGroupBranchInstTickCalculateProgressStage(branch);
  branch->progressStage = stage;
  if (!(before < static_cast<float>(stage))) {
    return;
  }
  bifPartInst_s* part = Part(branch);
  bifMsg_s msg;
  for (bifPartInst_s* child = FirstChild(part, stage - 1); child != nullptr; child = NextChild(part, child)) {
    MsgInit(&msg, kMsgStageReached);
    SendObjMessage(child, &msg);
  }
}
DETIP_NATIVE(sub_822B4B80, bifPartGroupBranch_meTickUpdateBranchProgressStage);

// bifPartGroupBranch_meTickWaterFX(branch, owner): the branch's water effect's release rate from the owner's water
// level (message 283): between the dry and the wet rate by the level while it has water, -1 when dry. Nothing when the
// effect is missing or its rate was never set.
void bifPartGroupBranch_meTickWaterFX(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  bifPartGroupBranchEmitter_s* emitter = &branch->emitter;
  if (emitter->count == 0) {
    return;
  }
  if (emitter->handle == -1 || emitter->rate == -1.0f) {
    return;
  }
  bifMsg_s msg;
  MsgInit(&msg, kMsgGetWaterLevel);
  msg.value.f = 0.0f;
  SendObjMessage(owner, &msg);
  const float level = msg.value.f;
  const uint16_t count = emitter->count;
  if (level > 0.0f) {
    if (count == 0) {
      return;
    }
    const float dry = emitter->rateDry;
    const float wet = emitter->rateWet;
    meSetFxEmitterReleaseRate(emitter, dry + (wet - dry) * level);
    return;
  }
  if (count == 0 || emitter->handle == -1 || emitter->rate == -1.0f) {
    return;
  }
  meSetFxEmitterReleaseRate(emitter, -1.0f);
}
DETIP_NATIVE(sub_822B4A10, bifPartGroupBranch_meTickWaterFX);

// _bifPartGroupBranchInstTick(part): the stage worked out, then the mode's step: the wanted mode taken (1), growing
// with its water effect until grown (9), wilting while the owner is unhappy (4, back to the mode before), waiting for
// the extremity (2, 3, 6), the hidden anim (7), the perch path shown once grown (8, 9) and the progress eased between
// the owner's net updates (11: mapped from the time since its last update over the time between its last two). The
// branch is marked changed when its progress moved, and its children are ticked.
void _bifPartGroupBranchInstTick(bifPartInst_s* part) {
  bifPartGroupBranchInst_s* branch = AsPart<bifPartGroupBranchInst_s>(part);
  const int32_t mode = branch->mode;
  const float progressBefore = part->progress;
  part->hasChanged = 0;
  avatar::avatarInst_s* owner = part->owner;
  branch->modeLastTick = mode;
  bifPartGroupBranch_meTickUpdateBranchProgressStage(branch);
  switch (branch->mode) {
    case kBranchModeStart: {
      const int32_t wanted = branch->wantedMode;
      if (wanted != 0) {
        _bifPartGroupBranchInstSetMode(branch, wanted);
      }
      break;
    }
    case kBranchModeGrowing: {
      avatar::avatarInst_s* current = part->owner;
      bifPartGroupBranch_meTickWaterFX(branch, current);
      if (branch->progressStage == kStageGrown) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeGrownCatchUp);
      } else if (!IsHappy(current)) {
        branch->prevMode = branch->mode;
        _bifPartGroupBranchInstSetMode(branch, kBranchModeWilting);
      } else if (TickExtremity(branch)) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeWaiting);
      }
      break;
    }
    case kBranchModeCatchUp:
      TickCatchUp(branch, owner);
      break;
    case kBranchModeWilting: {
      avatar::avatarInst_s* current = part->owner;
      bifPartGroupBranch_meTickWaterFX(branch, current);
      if (IsHappy(current) && !TickExtremity(branch)) {
        bifAnimUnPause(&branch->anim);
        branch->mode = branch->prevMode;
      }
      break;
    }
    case kBranchModePaused:
      bifPartGroupBranch_meTickWaterFX(branch, owner);
      break;
    case kBranchModeWaiting: {
      avatar::avatarInst_s* current = part->owner;
      bifPartGroupBranch_meTickWaterFX(branch, current);
      if (IsHappy(current) && !TickExtremity(branch)) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeCatchUp);
      }
      break;
    }
    case kBranchModeHidden:
      if (branch->visibleMsgReceived != 0 && bifAnimIsComplete(&branch->anim) != 0) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeCatchUp);
      }
      break;
    case kBranchModeGrown:
    case kBranchModeGrownCatchUp:
      bifPartGroupBranch_meTickWaterFX(branch, part->owner);
      if (branch->shouldExposePerchPath != 0) {
        support::supportPinataMsg_Send_NotifyOwnerToExposePerchPath(part->owner, branch->vertexPathBifUID);
        branch->shouldExposePerchPath = 0;
      }
      break;
    case kBranchModeSetCycle: {
      const float finish = branch->progressFinish;
      if (!(part->progress < finish)) {
        break;
      }
      const obj::objNetSyncInst_s& netsync = AsObjInst(part->owner.get())->_netsync;
      const float mapped = ml::mlMap(netsync.timeSinceLastReceivedUpdate, 0.0f, netsync.timeSinceLastReceivedUpdatePrev, branch->progressStart, finish);
      part->progress = mapped;
      avatar::animMixerSetStreamCycle(branch->anim.mixer, branch->anim.animStreamId, mapped);
      break;
    }
    default:
      break;
  }
  if (!(progressBefore == part->progress)) {
    part->hasChanged = 1;
  }
  GroupFuncs(part)->tickChildren(part);
}
DETIP_NATIVE(sub_822B44C8, _bifPartGroupBranchInstTick);

}  // namespace detip::native::bif
