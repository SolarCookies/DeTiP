// bif_part_group_branch_message, native: a plant branch's message handler: its growth, stunting, catch up and catalyst
// messages, its anim's speed and cycle, and the lookups of a branch by its anim aid or its vertex path; every message
// but three then goes on to the part group.

#include <bit>
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

constexpr int32_t kNoJoint = 30;
constexpr int32_t kStageGrown = 5;

// The messages the branch answers (names proposed from what it does with them; the message table's names in brackets).
constexpr uint32_t kMsgReleaseEmitter = 167;      // (Scene_End)
constexpr uint32_t kMsgOwnerMood = 372;           // happy: the extremity ticked and growth wanted; else it wilts
constexpr uint32_t kMsgCheckProgress = 373;       // arg 0 a progress: stunted unless within 0.001 of a whole stage
constexpr uint32_t kMsgSetCycleMode = 374;
constexpr uint32_t kMsgFindByAid = 382;           // the branch playing the aid answers, pass cleared
constexpr uint32_t kMsgFindByVertexPath = 383;    // the branch of the uid answers, pass cleared
constexpr uint32_t kMsgIsGrown = 384;             // value: whether the stage is 5
constexpr uint32_t kMsgCheckStunted = 387;        // stunted outside 0.9 to 1.1 of progress
constexpr uint32_t kMsgPause = 390;               // value: paused; pass 0: not passed on
constexpr uint32_t kMsgCatchingUp = 392;          // pass cleared, arg 0 set while catching up
constexpr uint32_t kMsgStageReached = 393;
constexpr uint32_t kMsgCatalyst = 398;            // bifMsgCatalyst_s
constexpr uint32_t kMsgSpeed = 413;               // value: the hidden speed, else the grow speed
constexpr uint32_t kMsgSetCycle = 414;            // arg 0 the cycle
constexpr uint32_t kMsgRandomStunt = 415;         // arg 0 the chance, arg 1 the growth stage it applies to
constexpr uint32_t kMsgScaleSpeeds = 416;         // arg 0 the factor, arg 1 also for a grown branch or a remote owner's
constexpr uint32_t kMsgSetCycleAndPause = 420;    // value: the cycle (-1 or 0: nothing), pass: paused
constexpr uint32_t kMsgStunt = 429;               // arg 0 0: stunted when it has no growth stage or needs a catalyst
constexpr uint32_t kMsgGetAnim = 433;             // bifMsgReply_s: the anim
constexpr uint32_t kMsgWilt = 435;                // arg 0 nonzero: growing branches wilt
constexpr uint32_t kMsgIsWaiting = 436;           // value: whether it is in mode 6; not passed on
constexpr uint32_t kMsgPlayHidden = 437;

constexpr double kStageTolerance = std::bit_cast<double>(0x3F50624DD2F1A9FCull);  // 0x821614B8, 0.001 (a double)
constexpr float kStuntLow = std::bit_cast<float>(0x3F666666u);                    // 0x82048198, 0.9
constexpr float kStuntHigh = std::bit_cast<float>(0x3F8CCCCDu);                   // 0x8212E10C, 1.1

bifPartInst_s* Part(bifPartGroupBranchInst_s* branch) {
  return &branch->__bifPartGroup.__bifPart;
}

bool NotGrownOrStunted(const bifPartGroupBranchInst_s* branch) {
  const bifPartInst_s& part = branch->__bifPartGroup.__bifPart;
  return part.isFullyGrown == 0 && part.isStunted == 0;
}

// The owner told the branch is stunted, and the branch stops (mode 10).
void Stunt(bifPartGroupBranchInst_s* branch) {
  _bifPartInstNotifyOwnerIsStunted(Part(branch));
  _bifPartGroupBranchInstSetMode(branch, kBranchModeStunted);
}

void SetCycle(const bifPartGroupBranchInst_s* branch, float cycle) {
  avatar::animMixerSetStreamCycle(branch->anim.mixer, branch->anim.animStreamId, cycle);
}

// Message 372: with a happy owner in a scene the extremity is ticked and, when it is not blocked and the branch needs
// no catalyst, growth is wanted (mode 2); otherwise a branch that needs no catalyst wilts (mode 4, back to 2).
void OwnerMood(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner) {
  if (support::supportPinataMsg_Send_IsHappy(owner) != 0) {
    if (avatar::avatarInstGetScene(owner) != nullptr && static_cast<int32_t>(branch->extremity.jointRef) > kNoJoint) {
      bifPartGroupBranchExtremityTick(&branch->extremity, branch->extremity.parentAvatar);
    }
    if (branch->extremity.isBlocked == 0 && branch->needsCatalyst == 0) {
      branch->wantedMode = kBranchModeGrowing;
      return;
    }
  }
  if (branch->needsCatalyst != 0) {
    return;
  }
  branch->prevMode = kBranchModeGrowing;
  _bifPartGroupBranchInstSetMode(branch, kBranchModeWilting);
}

// Message 373: a branch below the grown stage whose progress is not within 0.001 of the message's stage (on either
// side of 1 from it) is stunted, unless grown or stunted already.
void CheckProgress(bifPartGroupBranchInst_s* branch, const bifMsg_s* msg) {
  if (branch->progressStage >= kStageGrown) {
    return;
  }
  const float stage = static_cast<float>(static_cast<double>(msg->arg[0].f) + kStageTolerance);
  const float progress = Part(branch)->progress;
  if (!(progress < 1.0f - stage) && !(progress > stage + 1.0f)) {
    return;
  }
  if (NotGrownOrStunted(branch)) {
    Stunt(branch);
  }
}

// Message 398: a branch that needs a catalyst and has none yet, not grown or stunted, takes one for its stage (the
// owner's current one, else the message's): it starts the hidden anim (mode 7) when it has a main anim to follow, else
// catches up (3). Returns false: the message is not passed on once taken.
bool TakeCatalyst(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner, bifMsgCatalyst_s* msg) {
  if (branch->needsCatalyst == 0 || branch->receivedCatalyst != 0 || !NotGrownOrStunted(branch)) {
    return true;
  }
  const int32_t stage = Part(branch)->growthStage;
  if (stage != support::supportPinataMsg_Send_GetCurrentGrowthStage(owner)) {
    const int32_t wanted = msg->stage;
    if (Part(branch)->growthStage != wanted || wanted < 0) {
      return true;
    }
  }
  _bifPartGroupBranchInstSetMode(branch, AidIsSet(branch->afterHiddenAid) ? kBranchModeHidden : kBranchModeCatchUp);
  msg->pass = 0;
  branch->receivedCatalyst = 1;
  msg->mask = 1;
  return false;
}

// Message 416: the anim scale (sped up at once when it plays) and the hidden speed scaled by the factor, for a growing
// branch of a local owner or when the message says so (arg 1); the extremity's interval and timer always. The anim
// manager animates a registered plant every other tick and sends it the factor 0.5, so its growing branches keep their
// speed; a remote owner's branches follow the host's progress instead.
void ScaleSpeeds(bifPartGroupBranchInst_s* branch, avatar::avatarInst_s* owner, const bifMsg_s* msg) {
  const float scale = branch->anim.animCycleDurationScale;
  const bool localGrowing = NotGrownOrStunted(branch) && IsLocal(owner);
  if (localGrowing || msg->arg[1].i != 0) {
    const float factor = msg->arg[0].f;
    if (scale > 0.0f && factor > 0.0f) {
      if (bifAnimIsStarted(&branch->anim) != 0) {
        bifAnimSetAnimSpeed(&branch->anim, factor * scale);
      } else {
        const float scaled = factor * scale;
        if (scaled > 0.0f) {
          branch->anim.animCycleDurationScale = scaled;
        }
      }
    }
    branch->hiddenSpeed *= msg->arg[0].f;
  }
  const float timer = branch->extremityTimer;
  branch->extremityTickInterval *= msg->arg[0].f;
  branch->extremityTimer = msg->arg[0].f * timer;
}

// Message 429: with arg 0 cleared, a branch of no growth stage (-1) or one that needs a catalyst is stunted (unless it
// is already) and its children told; otherwise it is grown (mode 8).
void StuntOrGrow(bifPartGroupBranchInst_s* branch, const bifMsg_s* msg) {
  const bool stop = msg->arg[0].i == 0;
  bool stunt = Part(branch)->growthStage == -1 && stop;
  if (!stunt) {
    stunt = branch->needsCatalyst != 0 && msg->arg[0].i == 0;
  }
  if (!stunt) {
    _bifPartGroupBranchInstSetMode(branch, kBranchModeGrown);
    return;
  }
  if (Part(branch)->isStunted != 0) {
    return;
  }
  Stunt(branch);
  bifPartGroupSendStuntedMsg(Part(branch));
}

// The branch's own handling of a message; false when it must not go on to the part group.
bool HandleBranchMessage(bifPartGroupBranchInst_s* branch, obj::objMsg_s* header, avatar::avatarInst_s* owner) {
  bifMsg_s* msg = AsBifMsg(header);
  switch (header->id) {
    case kMsgReleaseEmitter:
      bifPartGroupBranchEmitterRelease(&branch->emitter);
      return true;
    case kMsgStageReached:
      if (branch->mode == kBranchModeHidden) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeCatchUp);
      } else if (branch->needsCatalyst == 0) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeGrowing);
      }
      branch->visibleMsgReceived = 1;
      return true;
    case kMsgOwnerMood:
      OwnerMood(branch, owner);
      return true;
    case kMsgIsGrown:
      msg->value.u = branch->progressStage == kStageGrown ? 1u : 0u;
      return true;
    case kMsgFindByAid: {
      bifMsgFindByAid_s* find = AsMsg<bifMsgFindByAid_s>(header);
      if (AidEqual(branch->anim.animationAid, find->aid) || AidEqual(branch->afterHiddenAid, find->aid)) {
        find->branch = Part(branch);
        find->pass = 0;
      }
      return true;
    }
    case kMsgFindByVertexPath: {
      bifMsgFindByVertexPath_s* find = AsMsg<bifMsgFindByVertexPath_s>(header);
      if (branch->vertexPathBifUID == find->vertexPathBifUID) {
        find->branch = Part(branch);
        find->pass = 0;
      }
      return true;
    }
    case kMsgCheckProgress:
      CheckProgress(branch, msg);
      return true;
    case kMsgCheckStunted: {
      if (!NotGrownOrStunted(branch)) {
        return true;
      }
      const float progress = Part(branch)->progress;
      if (progress < kStuntLow || progress > kStuntHigh) {
        Stunt(branch);
      }
      return true;
    }
    case kMsgPause: {
      const int32_t mode = branch->mode;
      if (msg->value.i != 0) {
        if (mode == kBranchModeGrowing || mode == kBranchModeWilting) {
          _bifPartGroupBranchInstSetMode(branch, kBranchModePaused);
        }
      } else if (mode == kBranchModePaused) {
        _bifPartGroupBranchInstSetMode(branch, kBranchModeGrowing);
      }
      return msg->pass != 0;
    }
    case kMsgCatchingUp:
      if (branch->mode == kBranchModeCatchUp) {
        msg->pass = 0;
        msg->arg[0].u = 1;
      }
      return true;
    case kMsgSetCycleMode:
      _bifPartGroupBranchInstSetMode(branch, kBranchModeSetCycle);
      return true;
    case kMsgCatalyst:
      return TakeCatalyst(branch, owner, AsMsg<bifMsgCatalyst_s>(header));
    case kMsgSpeed:
      bifAnimSetAnimSpeed(&branch->anim, msg->value.i != 0 ? branch->hiddenSpeed : branch->growSpeed);
      return true;
    case kMsgSetCycle:
      SetCycle(branch, msg->arg[0].f);
      return true;
    case kMsgRandomStunt: {
      if (!NotGrownOrStunted(branch)) {
        return true;
      }
      const float random = RandomUnit();
      if (random < msg->arg[0].f && msg->arg[1].i == Part(branch)->growthStage) {
        Stunt(branch);
      }
      return true;
    }
    case kMsgScaleSpeeds:
      ScaleSpeeds(branch, owner, msg);
      return true;
    case kMsgSetCycleAndPause: {
      const float cycle = msg->value.f;
      if (cycle == -1.0f || cycle == 0.0f) {
        return true;
      }
      if (bifAnimIsStarted(&branch->anim) == 0) {
        bifAnimStart(&branch->anim);
      }
      SetCycle(branch, msg->value.f);
      if (msg->pass != 0) {
        PauseAnimStream(&branch->anim);
      }
      return true;
    }
    case kMsgStunt:
      StuntOrGrow(branch, msg);
      return true;
    case kMsgGetAnim:
      AsMsg<bifMsgReply_s<bifAnim_s>>(header)->reply = &branch->anim;
      return true;
    case kMsgWilt: {
      const int32_t mode = branch->mode;
      if (msg->arg[0].i != 0 && (mode == kBranchModeGrowing || mode == kBranchModeCatchUp)) {
        branch->prevMode = mode;
        _bifPartGroupBranchInstSetMode(branch, kBranchModeWilting);
      }
      return true;
    }
    case kMsgIsWaiting:
      msg->value.u = branch->mode == kBranchModeWaiting ? 1u : 0u;
      return false;
    case kMsgPlayHidden:
      if (AidIsSet(branch->afterHiddenAid)) {
        SetCycle(branch, 1.0f);
        avatar::avatarAnimPostAttachUpdate(owner);
        bifAnimSetAnimAid(&branch->anim, branch->afterHiddenAid, nullptr);
        bifAnimStart(&branch->anim);
        SetCycle(branch, 1.0f);
      }
      return true;
    default:
      return true;
  }
}

}  // namespace

// _bifPartGroupBranchMessageHandler(part, msg): the branch's messages (above), then the part group's handling of every
// message but 390 with its pass flag cleared, a taken catalyst (398) and 436.
void _bifPartGroupBranchMessageHandler(bifPartInst_s* part, obj::objMsg_s* msg) {
  bifPartGroupBranchInst_s* branch = AsPart<bifPartGroupBranchInst_s>(part);
  avatar::avatarInst_s* owner = part->owner;
  if (HandleBranchMessage(branch, msg, owner)) {
    bifPartGroupInstMessage(part, msg);
  }
}
DETIP_NATIVE(sub_822B3818, _bifPartGroupBranchMessageHandler);

}  // namespace detip::native::bif
