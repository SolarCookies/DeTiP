// bif_part_group_bud, native: the bud part group: a bud avatar grown at one of the plant's locators, paused while the
// owner is unhappy, scaled with its parent branch's progress, and its children ticked only once it has opened. Also its
// modes (the garden budget decides whether a bud may grow) and its message handler.
//
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/bif/bif.h"
#include "game/budget/budget.h"
#include "game/bif/bif_support.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// What the bud avatar's mode request becomes when the bud loses it: 10 while the avatar is in its mode 2, else 1; and
// the mode it is told to remove itself with.
constexpr int32_t kAvatarModeGrowing = 2;
constexpr int32_t kAvatarRequestWhileGrowing = 10;
constexpr int32_t kAvatarRequestOtherwise = 1;
constexpr uint32_t kAvatarModeRemove = 3;

// The class the garden budget counts a bud as, which SpaceCheck2 is asked about too.
constexpr int32_t kClassBud = 7;

// The bud's function table (0x83EDF408) and whether bifPartGroupBudClassFuncInit has filled it (the byte at
// 0x83EDF4D0).
ClassFuncTable<bifPartGroupFunc_s>& BudFuncTable() {
  static ClassFuncTable<bifPartGroupFunc_s> table{New<bifPartGroupFunc_s>(), false};
  return table;
}

// The bud's constructor, destructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartGroupBud_meInstConstruct(AsPart<bifPartGroupBudInst_s>(inst), reinterpret_cast<const bifPartGroupBudParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  bifPartGroupBud_meInstDestruct(AsPart<bifPartGroupBudInst_s>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartGroupBud_meInstMessage(AsBifPart(inst), msg);
  return 0;
}

bifPartInst_s* Part(bifPartGroupBudInst_s* bud) {
  return &bud->__bifPartGroup.__bifPart;
}

// The stream 0 of a mixer, null when it plays nothing.
anim::animCtrl_s* FirstStream(const anim::animMixer_s* mixer) {
  return mixer->streamUnits[0].anCtrl;
}

// The bud avatar's links back to the bud: its locator, owner, bud, data and mode 2.
void LinkBudAvatar(bifPartGroupBudInst_s* bud) {
  *entity::entityAvatarPinataBudGetLocator(bud->budAvatar) = bud->locator;
  *entity::entityAvatarPinataBudGetOwner(bud->budAvatar) = Part(bud)->owner;
  *entity::entityAvatarPinataBudGetBud(bud->budAvatar) = bud;
  avatar::avatarInst_s* avatar = bud->budAvatar;
  *entity::entityAvatarPinataBudGetBudData(avatar) = bud->budData;
  *entity::entityAvatarPinataBudGetMode(avatar) = kAvatarModeGrowing;
}

// The bud avatar's first stream paused (its pause count raised when it plays) and its mixer told, as the bud's modes
// inline it.
void PauseBudAvatarAnim(avatar::avatarInst_s* avatar) {
  anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(avatar);
  if (mixer == nullptr) {
    return;
  }
  RaisePauseCount(FirstStream(mixer));
  MixerSetDirty(mixer);
}

}  // namespace

// bifPartGroupBud_meGetSize(size): the bud's instance and parameter sizes (248 and 216 bytes on the guest).
void bifPartGroupBud_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartGroupBudInst_s);
  size->parameters = sizeof(bifPartGroupBudParams_s);
}
DETIP_NATIVE(sub_822B5FC0, bifPartGroupBud_meGetSize);

// bifPartGroupBudClassFuncGet(): the bud's function table, filled on the first call.
obj::objFunc_s* bifPartGroupBudClassFuncGet() {
  return ClassFuncGet(BudFuncTable(), bifPartGroupBudClassFuncInit);
}
DETIP_NATIVE(sub_822B5FD8, bifPartGroupBudClassFuncGet);

// bifPartGroupBudClassFuncInit(): the group's table with the bud's slots over it (its create net sync sets
// the net module's, as the guest fills them).
void bifPartGroupBudClassFuncInit() {
  bifPartGroupFunc_s* funcs = BudFuncTable().funcs;
  bifPartGroupClassFuncInit(funcs);
  bifPartFunc_s& part = funcs->__bifPartFunc;
  part.__objFunc.getSize = bifPartGroupBud_meGetSize;
  part.__objFunc.constructor = Construct;
  part.__objFunc.destructor = Destruct;
  part.__objFunc.message = Message;
  part.tick = bifPartGroupBud_meInstTick;
  part.stateRestore = _bifPartGroupBudInstStateRestore;
  part.stateDump = _bifPartGroupBudInstStateDump;
  funcs->tickChildren = bifPartGroupBud_meTickChildren;
  net::netSyncBifSetClassCreateNetSync(&part.__objFunc, 93, {net::_netSyncBifBudPackCreate, net::_netSyncBifBudUnpackCreate, net::_netSyncBifBudGetCreateSize, net::_netSyncBifBudCreateExecute}, {net::_netSyncBifDOV1BudPackCreate, net::_netSyncBifDOV1BudUnpackCreate, net::_netSyncBifDOV1BudGetCreateSize, net::_netSyncBifDOV1BudCreateExecute}, {net::_netSyncBifDOV2BudPackCreate, net::_netSyncBifDOV2BudUnpackCreate, net::_netSyncBifDOV2BudGetCreateSize, net::_netSyncBifDOV2BudCreateExecute});
}
DETIP_NATIVE(sub_822B6038, bifPartGroupBudClassFuncInit);

// bifPartGroupBud_meInstConstruct(bud, params, fromStream): a new bud has no modes, catalyst or progress and starts in
// mode 1; any bud finds its locator and takes its tag, data and catalyst fields from the params. Returns 1.
int32_t bifPartGroupBud_meInstConstruct(bifPartGroupBudInst_s* bud, const bifPartGroupBudParams_s* params, int32_t fromStream) {
  avatar::avatarInst_s* owner = Part(bud)->owner;
  if (fromStream == 0) {
    bud->patchupTask = nullptr;
    bud->receivedCatalyst = 0;
    bud->mode = 0;
    bud->prevMode = 0;
    bud->parentAnimCycleProgress = 0.0f;
    bifPartGroupBudInstSetMode(bud, kBudModeStart);
  }
  bud->locator = avatar::avatarModelLocatorGetFirst(owner, params->locatorId);
  bud->budAvatar = nullptr;
  bud->locatorId = params->locatorId;
  bud->tag = params->tag;
  bud->awaitsCatalyst = params->awaitsCatalyst;
  bud->budData = params->budData;
  bud->catalystMask = params->catalystMask;
  return 1;
}
DETIP_NATIVE(sub_822B6170, bifPartGroupBud_meInstConstruct);

// bifPartGroupBud_meInstDestruct(bud): its bud avatar destroyed.
void bifPartGroupBud_meInstDestruct(bifPartGroupBudInst_s* bud) {
  bifPartGroupBud_meDestroyBudAvatar(bud);
}
DETIP_NATIVE(sub_822B6200, bifPartGroupBud_meInstDestruct);

// bifPartGroupBud_meInstTick(part): an unhappy bud keeps its avatar's stream paused until the owner is happy again
// (then growing and unpaused); a growing bud on the host loses its mode when it has no avatar, unpauses the avatar,
// turns unhappy with its owner and scales its avatar with the parent's progress. Then its children are ticked.
void bifPartGroupBud_meInstTick(bifPartInst_s* part) {
  bifPartGroupBudInst_s* bud = AsPart<bifPartGroupBudInst_s>(part);
  const int32_t mode = bud->mode;
  if (mode == kBudModeUnhappy) {
    avatar::avatarInst_s* avatar = bud->budAvatar;
    avatar::avatarInst_s* owner = part->owner;
    if (avatar != nullptr) {
      anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(avatar);
      if (mixer != nullptr) {
        const anim::animCtrl_s* stream = FirstStream(mixer);
        if (stream == nullptr || stream->paused == 0) {
          RaisePauseCount(FirstStream(mixer));
          MixerSetDirty(mixer);
        }
      }
      if (support::supportPinataMsg_Send_IsHappy(owner) != 0) {
        avatar::avatarInst_s* grown = bud->budAvatar;
        bud->mode = kBudModeGrowing;
        anim::animMixer_s* grownMixer = avatar::avatarInstGetAnimMixer(grown);
        if (grownMixer != nullptr) {
          LowerPauseCount(FirstStream(grownMixer));
          MixerSetDirty(grownMixer);
        }
      }
    }
  } else if (mode == kBudModeGrowing) {
    bifPartInst_s* parent = part->parent;
    avatar::avatarInst_s* owner = part->owner;
    avatar::avatarInst_s* avatar = bud->budAvatar;
    const bool client = IsClient();
    if (!client || avatar != nullptr) {
      if (avatar == nullptr) {
        bifPartGroupBudInstSetMode(bud, kBudModeNoAvatar);
      } else {
        anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(avatar);
        if (mixer != nullptr && FirstStream(mixer) != nullptr && FirstStream(mixer)->paused != 0) {
          LowerPauseCount(FirstStream(mixer));
          MixerSetDirty(mixer);
        }
        if (support::supportPinataMsg_Send_IsHappy(owner) == 0) {
          bifPartGroupBudInstSetMode(bud, kBudModeUnhappy);
        }
        const float progress = PartFuncs(parent)->calculateProgress(parent);
        if (!(bud->parentAnimCycleProgress == progress)) {
          bud->parentAnimCycleProgress = progress;
          entity::entityAvatarPinataBudInstSetBudScale(bud->budAvatar, progress);
        }
      }
    }
  }
  GroupFuncs(part)->tickChildren(part);
}
DETIP_NATIVE(sub_822B6208, bifPartGroupBud_meInstTick);

// _bifPartGroupBudInstCreateBudAvatar(bud, scene, setMode): the bud avatar created in the bud's scene (or the given one,
// or the owner's) at the locator's position and rotation, at the owner's bud scale, linked back to the bud, and set to
// mode 2 when asked.
void _bifPartGroupBudInstCreateBudAvatar(bifPartGroupBudInst_s* bud, app::appScene_s* scene, uint32_t setMode) {
  app::appScene_s* target = bud->scene;
  avatar::avatarInst_s* owner = Part(bud)->owner;
  if (target == nullptr) {
    target = scene;
    if (scene == nullptr) {
      target = avatar::avatarInstGetScene(owner);
    }
  }
  model::modelInst_s* model = avatar::avatarInstGetModel(owner);
  const db::dbLocatorUnit_s* locator = bud->locator;
  anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec position;
  db::dbLocatorGetPosition(locator, avatar::avatarInstGetMtx(owner), pose, &position);
  ml::mlRot_s rotation;
  avatar::avatarModelLocatorGetRotation(owner, bud->locator, &rotation);
  bud->budAvatar = spawn::spawn_supportPinataCreateGeneral(target, &position, &rotation, owner->scale.z, bud->tag, 0.0f, 0u);
  LinkBudAvatar(bud);
  if (setMode != 0) {
    entity::_entityAvatarPinataBudInstSetMode(bud->budAvatar, kAvatarModeGrowing);
  }
}
DETIP_NATIVE(sub_822B7388, _bifPartGroupBudInstCreateBudAvatar);

// bifPartGroupBud_meDestroyBudAvatar(bud): the bud avatar taken out of its scene (unless already removed) and the patch
// up task for it cancelled.
void bifPartGroupBud_meDestroyBudAvatar(bifPartGroupBudInst_s* bud) {
  avatar::avatarInst_s* avatar = bud->budAvatar;
  if (avatar != nullptr) {
    if (avatar::avatarInstGetIsRemoved(avatar) == 0) {
      scene::meRecursiveRemove(avatar::avatarInstGetSceneParent(avatar), avatar);
      scene::meRemoveInst(avatar);
    }
    bud->budAvatar = nullptr;
  }
  game::gameIdPatchupTask_s* task = bud->patchupTask;
  if (task != nullptr) {
    game::gameIdPatchupCancelTask(task);
    bud->patchupTask = nullptr;
  }
}
DETIP_NATIVE(sub_822B7470, bifPartGroupBud_meDestroyBudAvatar);

// bifPartGroupBud_meTickChildren(part): the children ticked through their classes once the bud (or its previous mode)
// is open.
void bifPartGroupBud_meTickChildren(bifPartInst_s* part) {
  const bifPartGroupBudInst_s* bud = AsPart<bifPartGroupBudInst_s>(part);
  const int32_t mode = bud->mode;
  const int32_t prevMode = bud->prevMode;
  if (mode != kBudModeOpen && prevMode != kBudModeOpen && mode != kBudModeOpenB && prevMode != kBudModeOpenB) {
    return;
  }
  for (uint32_t list = 0; list < kChildLists; ++list) {
    bifPartInst_s* child = PartFuncs(part)->getFirstChild(part, list);
    while (child != nullptr) {
      PartFuncs(child)->tick(child);
      child = PartFuncs(part)->getNextChild(part, child);
    }
  }
}
DETIP_NATIVE(sub_822B74D0, bifPartGroupBud_meTickChildren);

// bifPartGroupBudInstSetMode(bud, mode): the mode stored, then: growing (2) asks the garden whether a bud of its tag
// fits (on the host) and creates its bud avatar, or opens straight away (5) when it does not; losing the avatar (3)
// pauses and removes it and tells the owner the part is stunted; an unhappy owner (4) pauses the avatar; opening (5)
// tells the owner the bud finished sprouting (and is fully grown) and, on the host, the other boxes.
void bifPartGroupBudInstSetMode(bifPartGroupBudInst_s* bud, int32_t mode) {
  bud->mode = mode;
  bifPartInst_s* part = Part(bud);
  switch (mode) {
    case kBudModeGrowing:
      if (IsClient()) {
        return;
      }
      // The original inlines the space check for the bud here (budget::CheckTag runs its rules).
      if (garden::SpaceCheck2(kClassBud) == 0 && budget::CheckTag(bud->tag, kClassBud, budget::CheckFrom::kSpaceCheck) != 0) {
        _bifPartGroupBudInstCreateBudAvatar(bud, nullptr, 0);
        return;
      }
      bifPartGroupBudInstSetMode(bud, kBudModeOpen);
      return;
    case kBudModeNoAvatar: {
      avatar::avatarInst_s* avatar = bud->budAvatar;
      if (avatar != nullptr) {
        *entity::entityAvatarPinataBudGetModeRequest(avatar) = entity::entityAvatarPinataBudGetCurrentMode(avatar) == kAvatarModeGrowing ? kAvatarRequestWhileGrowing : kAvatarRequestOtherwise;
        PauseBudAvatarAnim(avatar);
        entity::_entityAvatarPinataBudInstSetMode(avatar, kAvatarModeRemove);
        bud->budAvatar = nullptr;
      }
      _bifPartInstNotifyOwnerIsStunted(part);
      return;
    }
    case kBudModeUnhappy: {
      // Retail quirk: the bud avatar is not checked for null here.
      avatar::avatarInst_s* avatar = bud->budAvatar;
      uint32_t* pauses = entity::entityAvatarPinataBudGetPauseCount(avatar);
      ++*pauses;
      PauseBudAvatarAnim(avatar);
      return;
    }
    case kBudModeOpen:
      if (part->isStunted != 0) {
        return;
      }
      support::supportPinataMsg_Send_BifPartBudFinishedSprouting(part, 0, 0);
      if (part->isFullyGrown == 0) {
        _bifPartInstNotifyOwnerIsFullyGrown(part);
      }
      if (!IsClient()) {
        entity::entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting(part->owner, part->uid, 0);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822B6E30, bifPartGroupBudInstSetMode);

namespace {

// The messages the bud answers before passing every one on to the part group (names proposed from what it does; the
// message table's names in brackets).
constexpr uint32_t kMsgAvatarRemoved = 160;      // bifMsgReply_s: the avatar removed
constexpr uint32_t kMsgSprout = 372;             // arg 0 force, arg 1 keep stunted: it opens
constexpr uint32_t kMsgStop = 373;               // stop growing, unless grown or stunted
constexpr uint32_t kMsgDestroyAvatar = 381;      // (Pinata_Die)
constexpr uint32_t kMsgGiveAvatarToOwner = 386;  // the growth stage set, sent on to the owner; not passed on
constexpr uint32_t kMsgPauseGrowth = 390;        // value: paused
constexpr uint32_t kMsgStageReached = 393;
constexpr uint32_t kMsgGetLocator = 396;         // bifMsgLocator_s
constexpr uint32_t kMsgCatalyst = 398;           // bifMsgCatalyst_s
constexpr uint32_t kMsgCount = 412;              // arg 0 and arg 1 counted
constexpr uint32_t kMsgScaleBudData = 416;       // arg 0 the factor, or passed to the avatar
constexpr uint32_t kMsgToAvatarOpen = 417;       // passed to the avatar; arg 0 3: the avatar is gone, it opens
constexpr uint32_t kMsgPauseAvatar = 420;        // pass nonzero: the avatar's anim paused
constexpr uint32_t kMsgKill = 422;               // arg 0 7 with pass 0, or a growing bud: it dies, the others told
constexpr uint32_t kMsgToAvatar = 424;           // passed to the avatar
constexpr uint32_t kMsgStuntOrOpen = 429;        // arg 0 0: a catalysed bud stops, else it opens
constexpr uint32_t kMsgSetGrowthPaused = 435;    // arg 0 paused: the avatar shown at 0.4 alpha, else 1

constexpr int32_t kKillAlways = 7;
constexpr float kPausedAlpha = 0.4f;  // 0x820C9F6C

bool NotGrownOrStunted(const bifPartGroupBudInst_s* bud) {
  const bifPartInst_s& part = bud->__bifPartGroup.__bifPart;
  return part.isFullyGrown == 0 && part.isStunted == 0;
}

// Message 398: a catalyst reaches a bud that awaits one and has none yet, not grown, and not stunted on a local owner;
// for its stage (the owner's current one on a local owner, else the message's, which must be the bud's) and a mask the
// bud takes (none set means any), a remote owner's bud starts again unstunted, and the bud takes the scene, grows (mode
// 2) and remembers it received it.
void TakeCatalyst(bifPartGroupBudInst_s* bud, avatar::avatarInst_s* owner, bifMsgCatalyst_s* msg) {
  bifPartInst_s* part = Part(bud);
  if (bud->awaitsCatalyst == 0 || bud->receivedCatalyst != 0 || part->isFullyGrown != 0) {
    return;
  }
  if (part->isStunted != 0 && IsLocal(owner)) {
    return;
  }
  const int32_t stage = part->growthStage;
  const bool currentStage = stage == support::supportPinataMsg_Send_GetCurrentGrowthStage(owner) && IsLocal(owner);
  if (!currentStage) {
    const int32_t wanted = msg->stage;
    if (part->growthStage != wanted || wanted < 0) {
      return;
    }
  }
  const uint32_t mask = msg->mask;
  if ((mask & bud->catalystMask) == 0 && mask != 0) {
    return;
  }
  if (!IsLocal(owner)) {
    bud->mode = kBudModeStart;
    part->isStunted = 0;
  }
  bud->scene = msg->scene;
  bifPartGroupBudInstSetMode(bud, kBudModeGrowing);
  bud->receivedCatalyst = 1;
  msg->mask = bud->catalystMask;
}

// The bud's own handling of a message; false when the message must not go on to the part group.
bool HandleBudMessage(bifPartGroupBudInst_s* bud, obj::objMsg_s* header) {
  bifMsg_s* msg = AsBifMsg(header);
  bifPartInst_s* part = Part(bud);
  avatar::avatarInst_s* owner = part->owner;
  avatar::avatarInst_s* avatar = bud->budAvatar;
  switch (header->id) {
    case kMsgStageReached:
      if ((bud->mode == kBudModeStart || bud->prevMode == kBudModeStart) && bud->awaitsCatalyst == 0) {
        bifPartGroupBudInstSetMode(bud, kBudModeGrowing);
      }
      return true;
    case kMsgSprout:
      if (bud->mode == kBudModeGrowing || msg->arg[0].i != 0) {
        if (!IsLocal(owner) && msg->arg[1].i == 0) {
          part->isStunted = 0;
        }
        msg->arg[0].u = 0;
        bifPartGroupBudInstSetMode(bud, kBudModeOpen);
      }
      return true;
    case kMsgAvatarRemoved:
      if (bud->budAvatar == AsMsg<bifMsgReply_s<avatar::avatarInst_s>>(header)->reply) {
        bud->budAvatar = nullptr;
        if (!IsClient() && part->isFullyGrown == 0) {
          bifPartGroupBudInstSetMode(bud, kBudModeNoAvatar);
        }
      }
      return true;
    case kMsgGetLocator:
      AsMsg<bifMsgLocator_s>(header)->locatorId = bud->locatorId;
      return true;
    case kMsgStop:
      if (NotGrownOrStunted(bud)) {
        if (bud->awaitsCatalyst == 0 || bud->mode == kBudModeStart) {
          bifPartGroupBudInstSetMode(bud, kBudModeNoAvatar);
        } else {
          _bifPartInstNotifyOwnerIsFullyGrown(part);
        }
      }
      return true;
    case kMsgPartStunted:
      if (NotGrownOrStunted(bud)) {
        bifPartGroupBudInstSetMode(bud, kBudModeNoAvatar);
      }
      return true;
    case kMsgDestroyAvatar:
      bifPartGroupBud_meDestroyBudAvatar(bud);
      return true;
    case kMsgGiveAvatarToOwner:
      msg->growthStage.i = part->growthStage;
      SendObjMessage(owner, msg);
      scene::sceneAvatarRemoveInstX(bud->budAvatar);
      bud->budAvatar = nullptr;
      return false;
    case kMsgPauseGrowth:
      if (avatar != nullptr) {
        entity::entityAvatarPinataBudPauseGrowth(avatar, msg->value.u);
      }
      return true;
    case kMsgCatalyst:
      TakeCatalyst(bud, owner, AsMsg<bifMsgCatalyst_s>(header));
      return true;
    case kMsgCount:
      if (avatar != nullptr) {
        const uint32_t first = msg->arg[0].u + 1;
        ++msg->arg[1].u;
        msg->arg[0].u = first;
      }
      return true;
    case kMsgScaleBudData:
      if (avatar != nullptr) {
        SendObjMessage(avatar, msg);
      } else {
        bud->budData *= msg->arg[0].f;
      }
      return true;
    case kMsgToAvatarOpen:
      if (avatar != nullptr) {
        SendObjMessage(avatar, msg);
      }
      if (msg->arg[0].i == 3) {
        bud->budAvatar = nullptr;
        bifPartGroupBudInstSetMode(bud, kBudModeOpen);
      }
      return true;
    case kMsgPauseAvatar:
      if (msg->pass != 0 && avatar != nullptr) {
        uint32_t* pauses = entity::entityAvatarPinataBudGetPauseCount(avatar);
        ++*pauses;
        PauseBudAvatarAnim(avatar);
      }
      return true;
    case kMsgKill:
      if (avatar == nullptr || IsClient()) {
        return true;
      }
      if (msg->arg[0].i == kKillAlways ? msg->pass == 0 : NotGrownOrStunted(bud)) {
        bifPartGroupBudInstSetMode(bud, kBudModeNoAvatar);
        entity::entityAvatarPinataBifTreeNetSyncSendBudDied(part->owner, part);
      }
      return true;
    case kMsgToAvatar:
      if (avatar != nullptr) {
        SendObjMessage(avatar, msg);
      }
      return true;
    case kMsgStuntOrOpen:
      if (part->isStunted != 0) {
        return true;
      }
      if (bud->awaitsCatalyst != 0 && msg->arg[0].i == 0) {
        bifPartGroupBudInstSetMode(bud, kBudModeNoAvatar);
      } else {
        bifPartGroupBudInstSetMode(bud, kBudModeOpen);
      }
      return true;
    case kMsgSetGrowthPaused:
      if (avatar != nullptr) {
        const float alpha = msg->arg[0].i != 0 ? kPausedAlpha : 1.0f;
        avatar::avatarInstGetJuice(avatar)->colour.persistentAlphaScalar = alpha;
        entity::entityAvatarPinataBudPauseGrowth(bud->budAvatar, msg->arg[0].u);
      }
      return true;
    default:
      return true;
  }
}

}  // namespace

// bifPartGroupBud_meInstMessage(part, msg): the bud's growth, catalyst, avatar and pause messages (above), then the
// part group's handling of every message but 386, which hands the bud avatar over to the owner.
void bifPartGroupBud_meInstMessage(bifPartInst_s* part, obj::objMsg_s* msg) {
  if (HandleBudMessage(AsPart<bifPartGroupBudInst_s>(part), msg)) {
    bifPartGroupInstMessage(part, msg);
  }
}
DETIP_NATIVE(sub_822B63E8, bifPartGroupBud_meInstMessage);

// bifPartGroupBudInst_Serialise(stream, bud): a bud (248 bytes): mode and prevMode (their results not kept), budAvatar,
// receivedCatalyst, parentAnimCycleProgress and scene. Always 1.
int32_t bifPartGroupBudInst_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBudInst_s* bud) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartGroupBudInst_s)));
  RWIntLeaveSuccess(stream, &bud->mode, "mode");
  RWIntLeaveSuccess(stream, &bud->prevMode, "prevMode");
  RWPointer(stream, &bud->budAvatar, "budAvatar");
  RWBool(stream, &bud->receivedCatalyst, "receivedCatalyst");
  RWFloat(stream, &bud->parentAnimCycleProgress, "parentAnimCycleProgress");
  RWPointer(stream, &bud->scene, "scene");
  return 1;
}
DETIP_NATIVE(sub_822B7580, bifPartGroupBudInst_Serialise);

}  // namespace detip::native::bif
