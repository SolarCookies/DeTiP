// bif_part_group_branch, native: the branch part group: its construction and destruction, its modes, its progress
// through its anim, and the ticking of its extremity at an interval.
//
#include <cstdint>
#include <cstring>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// Joints up to this one are not ticked, and the bone of a joint that has none.
constexpr int32_t kNoJoint = 30;
constexpr uint32_t kNoBone = 255;

// The owner's plant type (avatarInst_s +136): a bifplant's or a biftree's stunted alert.
constexpr uint32_t kTypeBifPlant = 5;
constexpr uint32_t kTypeBifTree = 6;
constexpr uint32_t kAlertTable = 383;
constexpr uint32_t kAlertStunted = 132;
constexpr float kPlantAlertDelay = 10.0f;  // 0x8210A9F4
constexpr float kTreeAlertDelay = 20.0f;   // 0x8215C718

// The owner's tag classes whose extremity tests stunt, and the collision kinds each tests.
constexpr int32_t kTagClassPlant = 5;
constexpr int32_t kTagClassTree = 6;
constexpr uint32_t kStuntingMaskPlant = 7;
constexpr uint32_t kStuntingMaskTree = 0x200007;

constexpr uint32_t kMsgStageReached = 393;
constexpr uint32_t kMsgGetCatchUpProgress = 391;  // the progress the other branches reached in arg 0
constexpr uint32_t kMsgCatchUp = 388;             // arg 0: whether to catch up
constexpr uint32_t kMsgBranchGrown = 373;         // arg 0: 1 less the anim's last position
constexpr uint32_t kMsgGetBlendMode = 402;

constexpr int32_t kStageGrown = 5;

// The anim's speed set from one of the branch's speeds.
void SetAnimSpeed(bifPartGroupBranchInst_s* branch, float speed) {
  bifAnimSetAnimSpeed(&branch->anim, speed);
}

// A message of id with the branch's uid and growth stage (the pair the owner matches the other branches by), and the
// pass flag set.
void InitCatchUpMessage(bifMsg_s* msg, uint32_t id, uint32_t uid, int32_t growthStage) {
  MsgInit(msg, id);
  msg->value.u = uid;
  msg->pass = 1;
  msg->growthStage.i = growthStage;
}

// The stunted alert of the owner's type (a bifplant's or a biftree's) shown again once its timer has run out and the
// last one was seen.
void ShowStuntedAlert(avatar::avatarInst_s* owner, float* timer, uint32_t* handle, float delay) {
  if (*timer > 0.0f) {
    return;
  }
  if (ui::uiGameAlertCheckViewed(*handle) == 0) {
    return;
  }
  *handle = game::gameEventSendCharacterFromTable(kAlertTable, kAlertStunted, owner, 0, nullptr, 1);
  *timer = delay;
}

// Mode 3 entered: when the branch has a growth stage, the owner asked how far the other branches of its stage are; past
// this branch it catches up (its target kept, the owner told, its anim sped up and unpaused), else it just grows (mode
// 2).
void EnterCatchUp(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  bifPartInst_s* part = &branch->__bifPartGroup.__bifPart;
  const int32_t growthStage = part->growthStage;
  avatar::avatarInst_s* target = part->owner;
  const uint32_t uid = part->uid;
  if (growthStage == -1) {
    _bifPartGroupBranchInstSetMode(branch, kBranchModeGrowing);
    return;
  }
  bifMsg_s ask;
  InitCatchUpMessage(&ask, kMsgGetCatchUpProgress, uid, growthStage);
  SendObjMessage(target, &ask);
  const float reached = ask.arg[0].f;
  if (!(reached > part->progress)) {
    _bifPartGroupBranchInstSetMode(branch, kBranchModeGrowing);
    return;
  }
  branch->progressToCatchUpTo = reached;
  bifMsg_s tell;
  InitCatchUpMessage(&tell, kMsgCatchUp, part->uid, part->growthStage);
  tell.arg[0].u = 1;
  SendObjMessage(owner, &tell);
  SetAnimSpeed(branch, branch->growSpeed);
  bifAnimUnPause(&branch->anim);
}

// The branch grown (modes 8 and 9): its anim stopped (its progress left at -1) or paused, the owner told it is fully
// grown and of its vertex path.
void FinishGrowth(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner, bool stop) {
  if (stop) {
    bifAnimStop(&branch->anim);
    branch->__bifPartGroup.__bifPart.progress = -1.0f;
  } else {
    PauseAnimStream(&branch->anim);
  }
  _bifPartInstNotifyOwnerIsFullyGrown(&branch->__bifPartGroup.__bifPart);
  support::supportPinataMsg_Send_NotifyOwnerToExposePerchPath(owner, branch->vertexPathBifUID);
}

// The owner given the branch's value, when it has one.
void AddToOwnersValue(const bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  const int32_t value = branch->ownersValue;
  if (value != 0) {
    support::supportPinataMsg_Send_AddToOwnersValue(owner, value);
  }
}

// Mode 8 entered: the anim played to its end (cycle 1), the branch grown and at stage 5.
void EnterGrown(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  if (bifAnimIsStarted(&branch->anim) == 0) {
    bifAnimStart(&branch->anim);
  }
  avatar::animMixerSetStreamCycle(branch->anim.mixer, branch->anim.animStreamId, 1.0f);
  FinishGrowth(branch, owner, branch->stopWhenGrown != 0);
  branch->progressStage = kStageGrown;
  AddToOwnersValue(branch, owner);
}

// Mode 9 entered: the branch grown (a client stops the anim only when it does not keep it), and with a growth stage
// the owner told how much of the anim was left (1 less the stream's last position, 0 when another anim plays).
void EnterGrownCatchUp(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  const int32_t growthStage = branch->__bifPartGroup.__bifPart.growthStage;
  uint32_t stop = branch->stopWhenGrown;
  if (IsClient()) {
    stop &= branch->keepAnimOnClient == 0 ? 1u : 0u;
  }
  FinishGrowth(branch, owner, stop != 0);
  if (growthStage >= 0) {
    const anim::animCtrl_s* stream = MixerStream(branch->anim.mixer, branch->anim.animStreamId);
    float last = 0.0f;
    if (stream != nullptr && AidEqual(stream->state.animAid, branch->anim.animationAid)) {
      const anim::animCtrl_s* again = MixerStream(branch->anim.mixer, branch->anim.animStreamId);
      if (again != nullptr) {
        last = again->lastCycle;
      }
    }
    bifMsg_s msg;
    InitCatchUpMessage(&msg, kMsgBranchGrown, branch->__bifPartGroup.__bifPart.uid, growthStage);
    msg.arg[0].f = 1.0f - last;
    SendObjMessage(owner, &msg);
  }
  AddToOwnersValue(branch, owner);
}

// A new branch's state from its params: its modes and stage cleared, the extremity's stunting mask by the owner's tag
// class, its anim set up (its names, its variant, its speed, the owner's blend mode) and started paused unless it
// starts on demand, its extremity on the owner's joint, and the first mode.
void ConstructNew(bifPartGroupBranchInst_s* branch, const bifPartGroupBranchParams_s* params, avatar::avatarInst_s* owner) {
  branch->shouldIgnoreProgressUpdate = 0;
  branch->visibleMsgReceived = 0;
  branch->shouldExposePerchPath = 0;
  branch->progressStage = 0;
  branch->mode = 0;
  branch->wantedMode = 0;
  branch->progressFinish = 0.0f;
  branch->modeLastTick = 0;
  branch->extremityTimer = 0.0f;
  branch->progressStart = 0.0f;
  branch->progressToCatchUpTo = 0.0f;
  const int32_t tagClass = support::supportPinataTagClassify(avatar::avatarInstGetOwnJuice(owner)->tag);
  if (tagClass == kTagClassPlant) {
    branch->extremity.stuntingMask = kStuntingMaskPlant;
  } else if (tagClass == kTagClassTree) {
    branch->extremity.stuntingMask = kStuntingMaskTree;
  }
  bifAnim_s& anim = branch->anim;
  anim.mixer = params->anim.mixer;
  anim.animStreamId = params->anim.animStreamId;
  bifAnimSetAnimAid(&anim, params->anim.animationAid, params->anim.animationEventAid);
  CopyName(anim.ownerAvatarName, params->anim.ownerAvatarName);
  CopyName(anim.animAidStem, params->anim.animAidStem);
  const char* variant = bifAnimGetVariantPartOfAid(anim.animationAid, anim.animAidStem, anim.ownerAvatarName);
  libcmt::strncpy_s(branch->idDescriptor, sizeof(branch->idDescriptor), variant, sizeof(branch->idDescriptor) - 1);
  const float speed = branch->hiddenSpeed;
  branch->extremityTickInterval = params->extremityTickInterval;
  branch->vertexPathBifUID = params->vertexPathBifUID;
  if (speed > 0.0f) {
    anim.animCycleDurationScale = speed;
  }
  anim.useRandomVariation = 0;
  const uint32_t checkSurface = branch->checkDiggableSurfaceHits;
  anim.startAnimsOnDemand = params->anim.startAnimsOnDemand;
  const db::dbModel_s* model = avatar::avatarInstGetDbModel(owner);
  bifPartGroupBranchExtremity_s& extremity = branch->extremity;
  extremity.parentAvatar = owner;
  extremity.isBlocked = 0;
  extremity.checkDiggableSurfaceHits = checkSurface;
  const int16_t joint = params->jointRef;
  extremity.jointRef = joint;
  extremity.databaseModel = model;
  uint32_t bone = kNoBone;
  if (joint > kNoJoint) {
    const uint8_t* bones = db::dbModelGetBoneMap(model);
    if (bones != nullptr) {
      bone = bones[joint];
    }
  }
  extremity.jointId = bone;
  bifMsg_s msg;
  MsgInit(&msg, kMsgGetBlendMode);
  SendObjMessage(branch->__bifPartGroup.__bifPart.owner.get(), &msg);
  anim.blendMode = msg.value.u;
  if (anim.startAnimsOnDemand == 0) {
    bifAnimStart(&anim);
    PauseAnimStream(&anim);
  }
  _bifPartGroupBranchInstSetMode(branch, kBranchModeStart);
}

}  // namespace

// _bifPartGroupBranchInstDestruct(branch): its anim stopped and its emitter released.
void _bifPartGroupBranchInstDestruct(bifPartGroupBranchInst_s* branch) {
  if (bifAnimIsStarted(&branch->anim) != 0) {
    bifAnimStop(&branch->anim);
  }
  bifPartGroupBranchEmitterRelease(&branch->emitter);
}
DETIP_NATIVE(sub_822B5028, _bifPartGroupBranchInstDestruct);

// _bifPartGroupBranchInstCalculateProgress(part): how far the branch has grown: its anim's progress while it grows
// (modes 2 to 6, 10 and 11), 1 once grown (8 and 9), 0 otherwise.
float _bifPartGroupBranchInstCalculateProgress(bifPartInst_s* part) {
  const bifPartGroupBranchInst_s* branch = AsPart<bifPartGroupBranchInst_s>(part);
  switch (branch->mode) {
    case kBranchModeGrowing:
    case kBranchModeCatchUp:
    case kBranchModeWilting:
    case kBranchModePaused:
    case kBranchModeWaiting:
    case kBranchModeStunted:
    case kBranchModeSetCycle:
      return bifAnimGetNormalisedProgress(&branch->anim);
    case kBranchModeGrown:
    case kBranchModeGrownCatchUp:
      return 1.0f;
    default:
      return 0.0f;
  }
}
DETIP_NATIVE(sub_822B5700, _bifPartGroupBranchInstCalculateProgress);

// _bifPartGroupBranchInstTickExtremitiesByInterval(branch): the interval timer counted down; when it runs out the
// extremity is ticked (when its joint is past 30) and the timer starts again.
void _bifPartGroupBranchInstTickExtremitiesByInterval(bifPartGroupBranchInst_s* branch) {
  const float timer = branch->extremityTimer;
  if (timer > 0.0f) {
    if (!WordIsSet(branch->extremityTimer)) {
      return;
    }
    const float left = CountDown(timer, TickTime(branch->__bifPartGroup.__bifPart.owner));
    branch->extremityTimer = left;
    if (!(left == 0.0f)) {
      return;
    }
  }
  if (static_cast<int32_t>(branch->extremity.jointRef) > kNoJoint) {
    bifPartGroupBranchExtremityTick(&branch->extremity, branch->extremity.parentAvatar);
  }
  branch->extremityTimer = branch->extremityTickInterval;
}
DETIP_NATIVE(sub_822B5770, _bifPartGroupBranchInstTickExtremitiesByInterval);

// _bifPartGroupBranchInstSetMode(branch, mode): a new mode. Leaving the hidden mode (7) plays the main anim at the
// hidden speed and lets progress updates through again; then the new mode starts: the parent told of a stage (1), the
// anim started on demand and unpaused (2), a catch up with the other branches (3), the anim paused (4, 5, 10, 11), the
// stunted alert (6), the grow speed (7), the branch grown (8, 9).
void _bifPartGroupBranchInstSetMode(bifPartGroupBranchInst_s* branch, int32_t mode) {
  const int32_t oldMode = branch->mode;
  avatar::avatarInst_s* owner = branch->__bifPartGroup.__bifPart.owner;
  if (oldMode == mode) {
    return;
  }
  if (oldMode == kBranchModeHidden) {
    bifAnimSetAnimAid(&branch->anim, branch->afterHiddenAid, nullptr);
    SetAnimSpeed(branch, branch->hiddenSpeed);
    bifAnimStart(&branch->anim);
    branch->shouldIgnoreProgressUpdate = 0;
  }
  branch->mode = mode;
  switch (mode) {
    case kBranchModeStart: {
      bifPartInst_s* parent = branch->__bifPartGroup.__bifPart.parent;
      if (parent == nullptr) {
        return;
      }
      bifMsg_s msg;
      MsgInit(&msg, kMsgStageReached);
      SendObjMessage(parent, &msg);
      return;
    }
    case kBranchModeGrowing:
      if (branch->anim.startAnimsOnDemand != 0 && bifAnimIsStarted(&branch->anim) == 0) {
        bifAnimStart(&branch->anim);
      }
      bifAnimUnPause(&branch->anim);
      return;
    case kBranchModeCatchUp:
      EnterCatchUp(branch, owner);
      return;
    case kBranchModeWaiting: {
      PauseAnimStream(&branch->anim);
      const uint32_t type = avatar::avatarInstGetType(owner);
      if (type == kTypeBifPlant) {
        ShowStuntedAlert(owner, avatar::avatarInstGetBifPlantAlertTimer(owner), avatar::avatarInstGetBifPlantAlertHandle(owner), kPlantAlertDelay);
      } else if (type == kTypeBifTree) {
        ShowStuntedAlert(owner, avatar::avatarInstGetBifTreeAlertTimer(owner), avatar::avatarInstGetBifTreeAlertHandle(owner), kTreeAlertDelay);
      }
      return;
    }
    case kBranchModeHidden:
      SetAnimSpeed(branch, branch->growSpeed);
      bifAnimUnPause(&branch->anim);
      branch->shouldIgnoreProgressUpdate = 1;
      return;
    case kBranchModeGrown:
      EnterGrown(branch, owner);
      return;
    case kBranchModeGrownCatchUp:
      EnterGrownCatchUp(branch, owner);
      return;
    case kBranchModeStunted:
      PauseAnimStream(&branch->anim);
      branch->shouldIgnoreProgressUpdate = 1;
      return;
    case kBranchModeSetCycle:
      PauseAnimStream(&branch->anim);
      avatar::animMixerSetStreamCycle(branch->anim.mixer, branch->anim.animStreamId, branch->__bifPartGroup.__bifPart.progress);
      return;
    case kBranchModeWilting:
    case kBranchModePaused:
      PauseAnimStream(&branch->anim);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822B5078, _bifPartGroupBranchInstSetMode);

// _bifPartGroupBranchInstConstruct(branch, params, fromStream): the branch's speeds, flags, value and main anim from its
// params, a new branch's whole state (above), and its water emitter: its count, its owner, its two release rates, no
// rate set yet, its effect aid (cleared when it has none) and no effect.
int32_t _bifPartGroupBranchInstConstruct(bifPartGroupBranchInst_s* branch, const bifPartGroupBranchParams_s* params, int32_t fromStream) {
  branch->growSpeed = params->growSpeed;
  avatar::avatarInst_s* owner = branch->__bifPartGroup.__bifPart.owner;
  branch->hiddenSpeed = params->anim.animSpeed;
  branch->stopWhenGrown = params->stopWhenGrown;
  branch->keepAnimOnClient = params->keepAnimOnClient;
  branch->needsCatalyst = params->needsCatalyst;
  branch->ownersValue = params->ownersValue;
  branch->checkDiggableSurfaceHits = params->checkDiggableSurfaceHits;
  CopyAid(branch->afterHiddenAid, params->afterHiddenAid);
  if (fromStream == 0) {
    ConstructNew(branch, params, owner);
  }
  bifPartGroupBranchEmitter_s& emitter = branch->emitter;
  emitter.rateDry = params->rateDry;
  emitter.avatar = owner;
  const uint16_t count = params->effectCount;
  emitter.count = count;
  emitter.rateWet = params->rateWet;
  emitter.rate = -1.0f;
  if (count == 0) {
    std::memset(emitter.effectAid, 0, kAidSize);
  } else {
    CopyAid(emitter.effectAid, params->effectAid);
  }
  emitter.handle = -1;
  return 1;
}
DETIP_NATIVE(sub_822B4C70, _bifPartGroupBranchInstConstruct);

// bifPartGroupBranchInst_Serialise(stream, branch): a branch (552 bytes): its anim, the four modes (their results not
// kept), idDescriptor, the progress, the catalyst, its extremity and its timers, the surface hits flag, its emitter,
// its vertex path uid, the progress range and the perch, update and visible flags. Always 1.
int32_t bifPartGroupBranchInst_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchInst_s* branch) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartGroupBranchInst_s)));
  RWStructure(stream, &branch->anim, "anim", kNodeBifAnim, 1, bifAnim_Serialise);
  RWIntLeaveSuccess(stream, &branch->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &branch->mode, "mode");
  RWIntLeaveSuccess(stream, &branch->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &branch->modeLastTick, "modeLastTick");
  serialiseStreamRW_StringX(stream, branch->idDescriptor, "idDescriptor", sizeof(branch->idDescriptor));
  RWInt(stream, &branch->progressStage, "progressStage");
  RWFloat(stream, &branch->progressToCatchUpTo, "progressToCatchUpTo");
  RWBool(stream, &branch->receivedCatalyst, "receivedCatalyst");
  RWStructure(stream, &branch->extremity, "extremity", kNodeBifExtremity, 1, bifPartGroupBranchExtremity_Serialise);
  RWFloat(stream, &branch->extremityTimer, "extremityTimer");
  RWFloat(stream, &branch->extremityTickInterval, "extremityTickInterval");
  RWBool(stream, &branch->checkDiggableSurfaceHits, "checkDiggableSurfaceHits");
  RWStructure(stream, &branch->emitter, "emitter", kNodeBifEmitter, 1, bifPartGroupBranchEmitter_Serialise);
  RWInt(stream, &branch->vertexPathBifUID, "vertexPathBifUID");
  RWFloat(stream, &branch->progressStart, "progressStart");
  RWFloat(stream, &branch->progressFinish, "progressFinish");
  RWBool(stream, &branch->shouldExposePerchPath, "shouldExposePerchPath");
  RWBool(stream, &branch->shouldIgnoreProgressUpdate, "shouldIgnoreProgressUpdate");
  RWBool(stream, &branch->visibleMsgReceived, "visibleMsgReceived");
  return 1;
}
DETIP_NATIVE(sub_822B5800, bifPartGroupBranchInst_Serialise);

}  // namespace detip::native::bif
