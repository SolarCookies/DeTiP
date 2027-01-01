// entity_avatar_pinata_biftree_message, native: what a tree does with its messages: scene inserts, anim events, water,
// impacts, catalysts and its growth stage groups, the value it is worth, and the message handler that hands every
// message to them.
//
// The messages are the guest's layouts with host values: the bif parts' numeric messages are bif::bifMsg_s, the rest
// are laid out below by what they carry (as the plant's message file lays them out). The live messages of other boxes
// the handler takes are unpacked by the net sync file's functions.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_actor_fields.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_pending.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

// The message layouts the tree reads (guest offsets in the comments).
struct AvatarMsg {  // an avatar at +4 (160 removed, 317 packed, 319 unpacked, 320 unmarked)
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

struct SceneMsg {  // 44: the scene at +4
  obj::objMsg_s head;
  Ptr<app::appScene_s> scene;
};

struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

struct TextMsg {  // 261: a buffer and its size
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

template <typename T>
struct ReplyMsg {  // an address answered at +4 (395, 462, 463)
  obj::objMsg_s head;
  Ptr<T> reply;
};

struct AidMsg {  // 397: the bif spec aid answered at +8
  obj::objMsg_s head;
  uint32_t value;
  uint8_t aid[avatar::kAidSize];
};

struct WaterMsg {  // 264: where the water falls, its reach, its kind, the player watering and the cursor
  obj::objMsg_s head;
  ml::mlVec pos;
  float range;
  uint32_t kind;
  Ptr<player::playerInst_s> player;
  Ptr<cursor::cursorInst_s> cursor;
};

struct WaterFromRemoteMsg {  // 439: a level, for good, rain, the key and the cursor
  obj::objMsg_s head;
  float level;
  uint32_t forGood;
  uint32_t rain;
  uint8_t key;
  uint8_t unknown_11[3];
  Ptr<cursor::cursorInst_s> cursor;
};

struct ImpactMsg {  // 455
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> maker;   // +0x04
  Ptr<const ml::mlVec> pos;          // +0x08
  Ptr<avatar::avatarInst_s> part;    // +0x0C
  uint32_t kind;                     // +0x10
  uint32_t taken;                    // +0x14
  uint32_t flags;                    // +0x18 bit 0: hit whatever
};

struct CatalystMsg {  // 398: the catalyst kind and its flags, the stage it waits for, the cursor
  obj::objMsg_s head;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  uint32_t kind;                     // +0x10
  uint32_t flags;                    // +0x14 bit 0 a catalyst, bit 1 a boost fertiliser
  Ptr<app::appScene_s> scene;        // +0x18
  int32_t stage;                     // +0x1C
  uint32_t mask;                     // +0x20
  Ptr<cursor::cursorInst_s> cursor;  // +0x24
};

struct CanBePlacedMsg {  // 479
  obj::objMsg_s head;
  uint32_t blocked;                  // +0x04
  uint32_t placed;                   // +0x08
  uint32_t placedA;                  // +0x0C
  uint32_t placedB;                  // +0x10
  Ptr<app::appScene_s> scene;        // +0x14
  uint32_t notify;                   // +0x18
  Ptr<ds::dsList2_s> blockers;       // +0x1C
  Ptr<const ds::dsList2_s> ignore;   // +0x20
};

struct PerchPathMsg {  // 630: the perch's branch path and the climb path it hangs from
  obj::objMsg_s head;
  int32_t branch;
  int32_t climb;
};

// An anim event record the tree reacts to (a raw asset record, the installed anim events fill it): the common head,
// the event's strength or time (+16) and its cue token (+20).
struct TreeAnimEvent_s {
  anim::animEvent_Common_Structure_s common;
  uint8_t unknown_0C[4];
  float strength;
  uint32_t cue;
};

// avatarAnimEvent ids.
constexpr uint32_t kEventShake = 50;
constexpr uint32_t kEventShakeStop = 51;
constexpr uint32_t kEventSound = 63;

constexpr uint32_t kMsgNewGroup = 415;
constexpr uint32_t kMsgHasFruit = 412;
constexpr uint32_t kMsgShakeAttachedObject = 513;
constexpr uint32_t kMsgUpdateNetSyncMode = 374;

constexpr float kNewGroupDelay = std::bit_cast<float>(0x3D4CCCCDu);       // 0x820CC434: 0.05
constexpr float kInsertAnimDuration = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434: 0.05
constexpr float kRemoteAnimDuration = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434: 0.05
constexpr float kMaxRandomCatalysts = 4.0f;                               // 0x8216118C
constexpr float kHitDelay = 2.0f;                                         // 0x820E6F80
constexpr float kDrySideScale = std::bit_cast<float>(0x3F59999Au);        // 0x82BF7BF8: 0.85

constexpr uint32_t kColourGrowing = 3;
constexpr uint32_t kCylinderMask = 1031;
constexpr uint32_t kVolumeWater = 4096;
constexpr uint32_t kNoKey = 0xFFFFFFFEu;  // -2: no player's key
constexpr uint32_t kWaterSourceTopUp = 1;  // a player of these permissions (the starter stage) fills no further than the top up level

obj::objInst_s* Manager(entityAvatarPinataBifTreeInst_s* tree) {
  return tree->collaboration.get() != nullptr ? &tree->collaboration->inst : nullptr;
}

avatar::avatarInst_s* ManagerAvatar(entityAvatarPinataBifTreeInst_s* tree) {
  return avatar_support::AsAvatar(Manager(tree));
}

// The parts of a growth stage group: from the group's list node to the head (back along the previous links), then the
// nodes after it.
int32_t CountGroupParts(entityAvatarPinataBifPlantGrowthStage_s* group) {
  int32_t count = 0;
  for (ds::dsLinkedListNode_s* node = ListHead(&group->members)->nextPtr; node != nullptr; node = node->nextPtr) {
    ++count;
  }
  return count;
}

// A catalyst (glMemAlloc'd) waiting for a growth stage, put on the end of the tree's list.
void AppendCatalyst(entityAvatarPinataBifTreeInst_s* tree, uint32_t catalyst, int32_t stage) {
  auto* node = static_cast<entityAvatarPinataBifPlantCatalyst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantCatalyst_s))));
  node->growthStage = stage;
  node->catalyst = catalyst;
  ds::dsLinkedListNode_s* last = &tree->catalystsWaitingToBeAddedList;
  if (tree->catalystsWaitingToBeAddedList.nextPtr != nullptr) {
    do {
      last = last->nextPtr;
    } while (last->nextPtr != nullptr);
  }
  last->nextPtr = &node->node;
  node->node.prevPtr = last;
  node->node.nextPtr = nullptr;
}

// The ideal middle of the water meter: half way from its ideal low to its ideal high.
float IdealMiddle(const bif::bifWatermeter_s* meter) {
  const float low = meter->spec.levels[2];
  return (meter->spec.levels[3] - low) * 0.5f + low;
}

// The bif part manager asked how many produce points the tree has (message 412, the answer at +20); its answer to the
// message in *answer.
int32_t CountProdPoints(entityAvatarPinataBifTreeInst_s* tree, uint32_t* answer) {
  bif::bifMsg_s query{};
  obj::objMsgInit(&query.header, kMsgHasFruit);
  query.value.i = -1;
  query.pass = 1;
  query.growthStage.i = -1;
  query.arg[0].u = 0;
  query.arg[1].u = 0;
  *answer = SendMsg(Manager(tree), &query.header);
  return query.arg[1].i;
}

}  // namespace

// meCalculateTreeValue(inst): the tree's juice is worth its value, scaled by its stats' old value at maturity 8.
void meCalculateTreeValue(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const StatsTree* stats = BifTreeStats(inst);
  const int32_t stage = tree->maturity;
  int32_t value;
  if (stage != 2 && stage != 4 && stage == 8) {
    const float base = static_cast<float>(tree->value);
    value = fpu::ConvertToInt32TowardZero(base * stats->bifcommon.value.old);
  } else {
    value = tree->value;
  }
  pinatajuice::pinatajuiceSetBasicValue(JuiceOf(inst), value);
}
DETIP_NATIVE(sub_82318318, meCalculateTreeValue);

// entityAvatarPinataBifTree_meHandleAnimEventMsg(inst, msg): an anim event: a shake starts (where the tree stands, at
// the event's strength) or stops, or a sound event plays its sound once.
void entityAvatarPinataBifTree_meHandleAnimEventMsg(avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  auto* animMsg = reinterpret_cast<avatar::avatarAnimEventMsg_s*>(msg);
  const auto* event = reinterpret_cast<const TreeAnimEvent_s*>(animMsg->event.get());
  const uint32_t id = event->common.eventId;
  if (id == kEventShake) {
    const uint32_t phase = animMsg->phase;
    if (phase < 1) {
      avatar::avatarPosGet(inst, &tree->vibration.rest);
      tree->vibration.target = event->strength;
    } else if (phase == 1) {
      tree->vibration.target = 0.0f;
    }
    return;
  }
  if (id == kEventShakeStop || id != kEventSound) {
    return;
  }
  const uint32_t* cue = &event->cue;
  if (cue != nullptr && *cue != 0) {
    scene::sceneSfxOneShotHash(inst->scene, cue, nullptr, nullptr, 1.0f);
  }
}
DETIP_NATIVE(sub_82318730, entityAvatarPinataBifTree_meHandleAnimEventMsg);

// _entityAvatarPinataBifTreeAddDelayCatalysts(inst, stage): the delayed catalysts waiting for `stage` are given to the
// tree now (and on the host sent to the session), each then unlinked and freed.
void _entityAvatarPinataBifTreeAddDelayCatalysts(avatar::avatarInst_s* inst, int32_t stage) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  auto* node = reinterpret_cast<entityAvatarPinataBifPlantCatalyst_s*>(ListHead(&tree->catalystsWaitingToBeAddedList)->nextPtr.get());
  while (node != nullptr) {
    if (node->growthStage != stage) {
      node = NextCatalyst(node);
      continue;
    }
    support::supportPinataMsg_Send_Catalyst(inst, node->catalyst, 1u, inst->scene, stage);
    if (IsHosting()) {
      net::netSyncBifSendCatalystMsg(inst, node->catalyst, stage);
    }
    entityAvatarPinataBifPlantCatalyst_s* next = NextCatalyst(node);
    Unlink(&node->node);
    gl::glMemFree(node);
    node = next;
  }
}
DETIP_NATIVE(sub_823183A8, _entityAvatarPinataBifTreeAddDelayCatalysts);

// entityAvatarPinataBifTree_meUpdateTreeAndGrowthStageGroup(tree, stage): the count of bif parts still growing counted
// down; one more part of a growth stage grown (up to the parts it has). Once the current group is all grown the tree
// moves to the next (adding its delayed catalysts), and with its cheat flag set the bif parts hear of the group
// (message 415).
void entityAvatarPinataBifTree_meUpdateTreeAndGrowthStageGroup(avatar::avatarInst_s* tree, int32_t stage) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  if (part->growingBifPartCount != 0) {
    --part->growingBifPartCount;
  }
  if (stage < 0) {
    return;
  }
  entityAvatarPinataBifPlantGrowthStage_s* group = &part->partGrowthStages.get()[stage];
  if (group->finishedGrowing < CountGroupParts(group)) {
    ++group->finishedGrowing;
  }
  const int32_t current = part->curGrowthStage;
  if (stage != current) {
    return;
  }
  group = &part->partGrowthStages.get()[stage];
  if (group->finishedGrowing != CountGroupParts(group)) {
    return;
  }
  const int32_t next = current + 1;
  if (next < part->numGrowthStages) {
    part->curGrowthStage = next;
    _entityAvatarPinataBifTreeAddDelayCatalysts(tree, next);
  }
  if ((part->cheatFlags & kBifTreeCheatTellGroups) == 0) {
    return;
  }
  bif::bifMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgNewGroup);
  msg.arg[1].i = part->curGrowthStage;
  msg.value.i = -1;
  msg.pass = 1;
  msg.growthStage.i = -1;
  msg.arg[0].f = kNewGroupDelay;
  SendMsg(Manager(part), &msg.header);
}
DETIP_NATIVE(sub_82318F40, entityAvatarPinataBifTree_meUpdateTreeAndGrowthStageGroup);

namespace {

// The message ids _entityAvatarPinataBifTreeMessageHandler answers (the retail numbering, named as the plant's handler
// names them, or after the beta's objMsg_e where the two line up).
constexpr uint32_t kMsgAnimationEvent = 11;
constexpr uint32_t kMsgModelSet = 37;
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgLiveMessageReceived = 124;
constexpr uint32_t kMsgSceneAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgScenePostLoaded = 174;
constexpr uint32_t kMsgGetAge = 255;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgGetPoliteName = 261;
constexpr uint32_t kMsgWater = 264;
constexpr uint32_t kMsgGetIsTooDry = 280;
constexpr uint32_t kMsgGetIsTooWet = 281;
constexpr uint32_t kMsgGetWarningDry = 282;
constexpr uint32_t kMsgGetWarningWet = 283;
constexpr uint32_t kMsgAbilityModify = 293;
constexpr uint32_t kMsgAvatarPacked = 317;
constexpr uint32_t kMsgAvatarUnpacked = 319;
constexpr uint32_t kMsgAvatarUnmarked = 320;
constexpr uint32_t kMsgBifPartHasFinishedAnimating = 373;
constexpr uint32_t kMsgDie = 381;
constexpr uint32_t kMsgGetBifBranchFromAnim = 382;
constexpr uint32_t kMsgGetBifBranchFromVertexPathUid = 383;
constexpr uint32_t kMsgBifPartFullyGrown = 386;
constexpr uint32_t kMsgBifPartStunted = 387;
constexpr uint32_t kMsgPauseBifParts = 388;
constexpr uint32_t kMsgGetBifPartLargestProgress = 391;
constexpr uint32_t kMsgCheckIfBranchesCatchingUp = 392;
constexpr uint32_t kMsgGetWaterMeter = 395;
constexpr uint32_t kMsgGetBifSpecAid = 397;
constexpr uint32_t kMsgCatalyst = 398;
constexpr uint32_t kMsgDelayedCatalyst = 399;
constexpr uint32_t kMsgGetNumGrowthStages = 400;
constexpr uint32_t kMsgGetCurrentGrowthStage = 401;
constexpr uint32_t kMsgGetAnimBlendMode = 402;
constexpr uint32_t kMsgSetPreferredSurfaces = 404;
constexpr uint32_t kMsgAddToOwnersValue = 405;
constexpr uint32_t kMsgNotifyOwnerToExposePerchPath = 406;
constexpr uint32_t kMsgGetNumProdPoints = 412;
constexpr uint32_t kMsgSetAnimDuration = 416;
constexpr uint32_t kMsgWaterMeterInDangerLevels = 417;
constexpr uint32_t kMsgNotifyOwnerOfNewProduce = 418;
constexpr uint32_t kMsgGetNumProduceProduced = 419;
constexpr uint32_t kMsgProdPointSpent = 421;
constexpr uint32_t kMsgSetProduceWillFallNext = 424;
constexpr uint32_t kMsgAttachedToTree = 426;
constexpr uint32_t kMsgAttachToTree = 427;
constexpr uint32_t kMsgGetBifPartByUid = 428;
constexpr uint32_t kMsgSetFullyGrown = 429;
constexpr uint32_t kMsgGetJournalData = 432;
constexpr uint32_t kMsgVisionCardCheats = 438;
constexpr uint32_t kMsgWaterFromRemote = 439;
constexpr uint32_t kMsgImpact = 455;
constexpr uint32_t kMsgIsHappy = 461;
constexpr uint32_t kMsgGetBifFactory = 462;
constexpr uint32_t kMsgGetBifTrunk = 463;
constexpr uint32_t kMsgBifPartImpact = 467;
constexpr uint32_t kMsgCanBePlaced = 479;
constexpr uint32_t kMsgAddPerchPath = 630;
constexpr uint32_t kMsgGetMaturity = 641;
constexpr uint32_t kMsgSetMarkedForSale = 679;

// The tree's live messages (the id of message 124).
constexpr uint32_t kLiveCatalyst = 162;
constexpr uint32_t kLiveWateredForGood = 165;
constexpr uint32_t kLiveImpact = 166;
constexpr uint32_t kLiveBudFinishedSprouting = 174;
constexpr uint32_t kLiveMode = 175;
constexpr uint32_t kLiveBudDied = 176;

constexpr int32_t kAbilityModifyBlocked = 10;

// What every message the tree does not keep to itself ends in: the pinata avatar's handling, whose answer it returns.
uint32_t PassOn(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(tree, msg);
}

// The message passed on to the tree's bif part manager, and the same only when the tree has one.
void ForwardToManager(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  SendMsg(Manager(BifTreeOf(tree)), msg);
}

void ForwardToManagerIfAny(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  obj::objInst_s* manager = Manager(BifTreeOf(tree));
  if (manager != nullptr) {
    SendMsg(manager, msg);
  }
}

// meStoreMode, inlined: the mode the tree goes back to is the one it is in, and a tree tolerating an excluded surface
// also keeps the one it stood for as the mode it wants.
void StoreMode(entityAvatarPinataBifTreeInst_s* tree) {
  const int32_t mode = tree->mode;
  if (mode == kBifTreeModeTolerateExcludedSurface) {
    tree->wantedMode = tree->prevMode;
  }
  tree->prevMode = mode;
}

// The tree's target group marked enabled or not (its handle's group).
void SetInPlay(avatar::avatarInst_s* tree, uint32_t inPlay) {
  ds::dsHandleUnit_s* handle = pinataavatar::pinataavatarInstGetTargetGroup(tree)->get();
  if (handle == nullptr) {
    return;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
  if (group != nullptr) {
    group->isEnabled = static_cast<int32_t>(inPlay);
  }
}

// Every avatar on the tree told with message 513 (ShakeAttachedObject); an empty slot is dropped from the list, as the
// original only does when the list's base is null. Returns whether any avatar was told, and the last answer in *result.
bool ShakeAttachedAvatars(avatar::avatarInst_s* tree, uint32_t* result) {
  ds::dsList_s* list = tree->_deflect.ignoreList;
  if (list == nullptr) {
    return false;
  }
  bool told = false;
  uint8_t* first = list->base;
  uint8_t* top = list->top;
  obj::objMsg_s shake{};
  obj::objMsgInit(&shake, kMsgShakeAttachedObject);
  for (uint8_t* slot = first; slot < top; slot += sizeof(Ptr<avatar::avatarInst_s>)) {
    avatar::avatarInst_s* avatar = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot);
    if (avatar != nullptr) {
      *result = SendMsg(avatar, &shake);
      told = true;
    } else if (first == nullptr) {
      // Retail quirk: the slot is only dropped when the list's base is null, and the end is not read again.
      ds::dsListRemoveBlockQuick(list, slot);
      slot -= sizeof(Ptr<avatar::avatarInst_s>);
    }
  }
  return told;
}

// The growth stage group of the stage at the message's +12.
entityAvatarPinataBifPlantGrowthStage_s* StageGroupOf(entityAvatarPinataBifTreeInst_s* tree, obj::objMsg_s* msg) {
  return &tree->partGrowthStages.get()[reinterpret_cast<bif::bifMsg_s*>(msg)->growthStage.u];
}

// Message 37 (meSetupClimbPath, inlined after the pinata avatar's handling): every vertex path branch is closed.
void CloseBranches(avatar::avatarInst_s* tree) {
  avatar::avatarVertexPath_s& path = tree->_vertexPath;
  const int32_t count = path.maxBranchId;
  for (int32_t i = 0; i < count; ++i) {
    path.branch.get()[i].isDisabled = 1;
  }
}

// Message 260: the tree's new owner state: a tree of juice owner 12 or 15 given to no one is told whether it is fully
// grown once it has grown (its cheat flag), else goes back to Young; states 1, 11, 12 and 15 make it a decoy.
void HandleSetOwner(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  switch (reinterpret_cast<bif::bifMsg_s*>(msg)->value.u) {
    case 0: {
      // Retail quirk: a tree without juice reads the owner at guest address 28; a native tree has its juice.
      const int32_t owner = JuiceOf(tree)->owner;
      if (owner != 12 && owner != 15) {
        break;
      }
      const uint32_t flags = part->cheatFlags;
      if ((flags & kBifTreeCheatGrown) == 0) {
        _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeYoung);
        break;
      }
      support::supportPinataMsg_Send_SetFullyGrown(tree, (flags & (kBifTreeCheatThreeCatalysts | kBifTreeCheatRandomCatalysts)) != 0 ? 1u : 0u);
      break;
    }
    case 1:
    case 11:
    case 12:
    case 15:
      _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeDecoy);
      break;
    default:
      break;
  }
}

// Message 282: how far a mature tree's level has sunk below the point the dry warning starts, towards too dry: 0 to 1,
// 0 above it.
void HandleWarningDry(entityAvatarPinataBifTreeInst_s* tree, obj::objMsg_s* msg) {
  if (tree->mode != kBifTreeModeMature) {
    return;
  }
  const bif::bifWatermeter_s* meter = &tree->watermeter;
  float level = meter->level;
  float warning = 0.0f;
  if (meter->spec.levels[0] > level) {
    const float dry = meter->spec.levels[1];
    const float low = meter->spec.levels[2];
    level = std::max(level, dry);
    warning = (low - level) / (low - dry);
  }
  reinterpret_cast<bif::bifMsg_s*>(msg)->value.f = warning;
}

// Message 283: how far a growing tree's level is above the ideal high, towards too wet: 0 to 1.
void HandleWarningWet(entityAvatarPinataBifTreeInst_s* tree, obj::objMsg_s* msg) {
  if (tree->maturity != 2) {
    return;
  }
  const bif::bifWatermeter_s* meter = &tree->watermeter;
  const float high = meter->spec.levels[3];
  float level = meter->level;
  float warning = 0.0f;
  if (high < level) {
    const float wet = meter->spec.levels[4];
    level = std::min(level, wet);
    warning = (level - high) / (wet - high);
  }
  reinterpret_cast<bif::bifMsg_s*>(msg)->value.f = warning;
}

// Message 317: this tree was packed: it keeps the mode to go back to, takes MarkedForPacking, shakes off the avatars on
// it and is out of play.
void HandleAvatarPacked(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  if (reinterpret_cast<AvatarMsg*>(msg)->avatar.get() != tree) {
    return;
  }
  StoreMode(BifTreeOf(tree));
  _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeMarkedForPacking);
  uint32_t ignored = 0;
  ShakeAttachedAvatars(tree, &ignored);
  SetInPlay(tree, 0u);
}

// Message 374: a tree not in NetSync takes it; one in it passes a fresh message 374 on to its bif part manager.
void HandleUpdateNetSyncMode(avatar::avatarInst_s* tree) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  if (part->mode != kBifTreeModeNetSync) {
    _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeNetSync);
    return;
  }
  obj::objMsg_s update{};
  obj::objMsgInit(&update, kMsgUpdateNetSyncMode);
  SendMsg(Manager(part), &update);
}

// Message 438: a vision card's cheats: the message's +4, +8, +12, +16, +24 and +28 into cheat flag bits 31, 30, 29, 28,
// 26 and 27 (stored one by one), and +20 into the lifespan's never ages bit.
void HandleVisionCardCheats(entityAvatarPinataBifTreeInst_s* tree, obj::objMsg_s* msg) {
  struct CheatBit {
    uint32_t word;  // the message's word after its id
    uint32_t bit;
  };
  constexpr uint32_t kNeverAges = 0x80000000u;
  const auto* cheats = reinterpret_cast<const bif::bifMsg_s*>(msg);
  const uint32_t words[] = {cheats->value.u, cheats->pass, cheats->growthStage.u, cheats->arg[0].u, cheats->arg[1].u, cheats->arg[2].u, cheats->arg[3].u};
  constexpr CheatBit kBits[] = {{0, 31}, {1, 30}, {2, 29}, {3, 28}, {5, 26}, {6, 27}};
  uint32_t flags = tree->cheatFlags;
  for (const CheatBit& cheat : kBits) {
    flags = (flags & ~(1u << cheat.bit)) | ((words[cheat.word] & 1u) << cheat.bit);
    tree->cheatFlags = flags;
  }
  const uint32_t never = words[4];
  tree->lifespan.cheatFlags = (tree->lifespan.cheatFlags & ~kNeverAges) | (never << 31);
}

// Message 439: a watering from another box: for good (happy for good at the ideal middle, the colour turned to Growing
// when it was warning, the local player rewarded with action 3), rain (the ideal high), or a level (the local player
// rewarded with action 2 when that brought a tree below the ideal high from under the dry side of the ideal middle).
// The tree is being watered after each.
void HandleWaterFromRemote(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  auto* water = reinterpret_cast<WaterFromRemoteMsg*>(msg);
  bif::bifWatermeter_s* meter = &part->watermeter;
  if (water->forGood != 0) {
    part->isPermanentlyHappy = 1;
    bif::bifWatermeterSetLevel(meter, IdealMiddle(meter));
    if (part->wasWarningAboutWater != 0) {
      plant::SetColourTarget(&part->colourDisp, kColourGrowing);
    }
    const uint32_t key = water->key;
    if (live::liveSessionInstIsUserLocal(0u, key) != 0) {
      support::supportPinataRewardPlayerForAction(3u, key, water->cursor, tree, 1u);
    }
  } else if (water->rain != 0) {
    bif::bifWatermeterSetLevel(meter, meter->spec.levels[3]);
  } else {
    bif::bifWatermeterSetLevel(meter, water->level);
    const uint32_t key = water->key;
    if (live::liveSessionInstIsUserLocal(0u, key) != 0 && meter->level < meter->spec.levels[3]) {
      const float drySide = IdealMiddle(meter) * kDrySideScale;
      if (meter->prevLevel < drySide) {
        support::supportPinataRewardPlayerForAction(2u, key, water->cursor, tree, 1u);
      }
    }
  }
  part->isBeingWatered = 1;
}

// Message 479: whether the tree can be placed here (copied to two more answers): a tree that can be planted asks the
// cursor; when it cannot, the blocked answer is set and the avatars it would intersect are listed.
void HandleCanBePlaced(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
  if (entityAvatarPinataBifTreeInstGetCanBePlanted(tree) != 0) {
    place->placed = support::supportPinataCursorCanBePlaced(tree, place->scene, 1u);
  } else {
    place->placed = 0;
  }
  const uint32_t placed = place->placed;
  place->placedA = placed;
  place->placedB = placed;
  if (placed != 0) {
    return;
  }
  place->blocked = 1;
  pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(tree, place->scene, place->notify, place->blockers, place->ignore);
}

// Message 124: a live message from another box, by its id. Every one then goes on to the pinata avatar.
void HandleLiveMessage(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  auto* live = reinterpret_cast<LiveMsg*>(msg);
  switch (live->id) {
    case kLiveCatalyst:
      net::netSyncBifHandleCatalystMsg(tree, live->msg, live->offset);
      break;
    case kLiveWateredForGood:
      support::supportPinataMsg_Send_WaterFromRemote(tree, 0.0f, 1u, 0u, kNoKey, nullptr);
      support::supportPinataMsg_Send_SetAnimDuration(tree, kRemoteAnimDuration, 0u);
      BifTreeOf(tree)->growingBifPartCount = 0;
      break;
    case kLiveImpact:
      entityAvatarPinataBifTreeNetSyncHandleImpact(tree, live->msg, live->offset);
      break;
    case kLiveBudFinishedSprouting:
      entityAvatarPinataBifTreeSyncHandleBudFinishedSprouting(tree, live->msg, live->offset);
      break;
    case kLiveMode:
      entityAvatarPinataBifTreeNetSyncHandleMode(tree, live->msg, live->offset);
      break;
    case kLiveBudDied:
      entityAvatarPinataBifTreeNetSyncHandleBudDied(tree, live->msg, live->offset);
      break;
    default:
      break;
  }
}

}  // namespace

// entityAvatarPinataBifTree_meHandleSceneInsertMsg(tree, msg): the tree goes into a scene. Its cheat flags may set the
// bif parts' anim duration and, for a tree not grown, give it delayed catalysts (all three, or 0 to 3 at random). The
// animated cylinder is set, a tree that cannot be placed there is sent to Delete once (host only), and the pinata
// avatar handles the message. A tree whose juice status is not locked then takes its owner state's mode: given to no
// one, a tree marked for packing stays so, a grown one is told whether it is fully grown, and any other takes the mode
// it wanted; owner states 1, 11, 12 and 15 make it a decoy. Returns the bif part manager's answer to the message.
uint32_t entityAvatarPinataBifTree_meHandleSceneInsertMsg(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  auto* insert = reinterpret_cast<SceneMsg*>(msg);
  // Retail quirk: a tree without juice reads its flags at guest addresses; a native tree has its juice.
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(tree);
  if ((part->cheatFlags & kBifTreeCheatSpedUp) != 0) {
    support::supportPinataMsg_Send_SetAnimDuration(ManagerAvatar(part), kInsertAnimDuration, 0u);
  }
  const uint32_t flags = part->cheatFlags;
  if ((flags & kBifTreeCheatGrown) == 0 && (flags & (kBifTreeCheatThreeCatalysts | kBifTreeCheatRandomCatalysts)) != 0) {
    int32_t count = 3;
    if ((flags & kBifTreeCheatThreeCatalysts) == 0) {
      uint32_t* seed = ml::mlRndGetGlobalPtr();
      const uint32_t next = *seed * 1664525u + 1013904223u;
      *seed = next;
      const float unit = std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
      count = fpu::ConvertToInt32TowardZero(unit * kMaxRandomCatalysts);
    }
    entityAvatarPinataBifTree_meAddDelayCatalysts(tree, count, insert->scene);
  }
  // The original tests the volume's word after clearing it, so the cylinder is always set.
  part->volume = 0;
  avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(tree, kCylinderMask);
  part->volume = 1;
  if (support::supportPinataCursorCanBePlaced(tree, insert->scene, 1u) == 0 && part->mode != kBifTreeModeMarkedForPacking && juice->dontAffectAStarUponInsert == 0 && !IsClient()) {
    juice->dontAffectAStarUponInsert = 1;
    part->wantedMode = kBifTreeModeDelete;
  }
  PassOn(tree, msg);
  if (JuiceOf(tree)->speechevents.statusLocked == 0) {
    switch (juice->owner) {
      case 0: {
        if (part->mode == kBifTreeModeMarkedForPacking) {
          _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeMarkedForPacking);
          break;
        }
        const uint32_t cheats = part->cheatFlags;
        if ((cheats & kBifTreeCheatGrown) == 0) {
          _entityAvatarPinataBifTreeInstSetMode(tree, static_cast<uint32_t>(part->wantedMode));
          break;
        }
        support::supportPinataMsg_Send_SetFullyGrown(tree, (cheats & (kBifTreeCheatThreeCatalysts | kBifTreeCheatRandomCatalysts)) != 0 ? 1u : 0u);
        break;
      }
      case 1:
      case 11:
      case 12:
      case 15:
        _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeDecoy);
        break;
      default:
        break;
    }
  }
  return SendMsg(Manager(part), msg);
}
DETIP_NATIVE(sub_823184D8, entityAvatarPinataBifTree_meHandleSceneInsertMsg);

namespace {

// The water message's work for a growing tree: within the reach of the tree's water volume, on the host, a tree not
// waiting after its last watering and not happy for good takes it (a starter stage player only below the full level): a dose,
// the ideal middle, the ideal middle for good (rewarding the player) or rain (up to the ideal high), the host sending
// the level on; then the wait starts.
void WaterGrowingTree(avatar::avatarInst_s* tree, const StatsTree* stats, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  auto* water = reinterpret_cast<WaterMsg*>(msg);
  ml::mlVec pos;
  avatar::avatarPosGet(tree, &pos);
  const float distance = DistanceXZ(pos, water->pos);
  const auto* volume = reinterpret_cast<const avatar::avatarVolumeUnitSphere_s*>(avatar::avatarVolumeGetFirstVolumeUnitMatching(tree, kVolumeWater, 0u, 0xFFFFFFFFu, 0u));
  const bool inReach = distance < volume->radius + water->range;
  if (IsClient() || !inReach) {
    return;
  }
  if (!(part->waitForWaterTimer == 0.0f) || part->isPermanentlyHappy != 0) {
    return;
  }
  bif::bifWatermeter_s* meter = &part->watermeter;
  const player::playerInst_s* waterer = water->player;
  if (waterer != nullptr && waterer->permissions == kWaterSourceTopUp && !(meter->level < meter->spec.levels[5])) {
    return;
  }
  cursor::cursorInst_s* cursor = water->cursor;
  const uint32_t key = cursor != nullptr ? static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(cursor::cursorInstGetKey(cursor)))) : kNoKey;
  switch (water->kind) {
    case 0:
      bif::bifWatermeterAddWater(meter);
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(tree, meter->waterAddedThisTickCount + meter->level, 0u, 0u, key);
      }
      break;
    case 1:
      bif::bifWatermeterSetLevel(meter, IdealMiddle(meter));
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(tree, meter->level, 0u, 0u, key);
      }
      break;
    case 2:
      bif::bifWatermeterSetLevel(meter, IdealMiddle(meter));
      part->isPermanentlyHappy = 1;
      if (part->wasWarningAboutWater != 0) {
        plant::SetColourTarget(&part->colourDisp, kColourGrowing);
      }
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(tree, 0.0f, 1u, 0u, key);
      }
      support::supportPinataRewardPlayerForAction(3u, key, water->cursor, tree, 0u);
      break;
    case 3: {
      const float high = meter->spec.levels[3];
      if (!(high > meter->level)) {
        break;
      }
      bif::bifWatermeterSetLevel(meter, high);
      if (IsHosting()) {
        bif::bifWatermeterNetSyncSendWaterLevel(tree, meter->level, 0u, 1u, kNoKey);
      }
      break;
    }
    default:
      break;
  }
  part->waitForWaterTimer = stats->bifcommon.waitForWaterTime;
}

// The callout the impact's maker (the tree itself without one) runs on the tree.
uint32_t ImpactCallout(avatar::avatarInst_s* tree, const ImpactMsg* impact, int32_t id) {
  avatar::avatarInst_s* maker = impact->maker.get() != nullptr ? impact->maker.get() : tree;
  return static_cast<uint32_t>(avatar::avatarCalloutExec(&tree->_callout, id, nullptr, nullptr, tree, maker));
}

// The rewards of a catalyst that moved the tree on: the auto player stat, the callout of its stage, and the player
// whose cursor gave it (when the cursor takes rewards).
void RewardCatalyst(avatar::avatarInst_s* tree, const CatalystMsg* catalyst, uint32_t stat, int32_t callout) {
  constexpr uint32_t kRewardCatalyst = 12;
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(stat, tree->_pinata.tag, 1);
  avatar::avatarCalloutExec(&tree->_callout, callout, nullptr, nullptr, tree, tree);
  cursor::cursorInst_s* cursor = catalyst->cursor;
  if (cursor == nullptr || cursor::cursorInstGetTutorialFlag(cursor) == 0) {
    return;
  }
  support::supportPinataRewardPlayerForAction(kRewardCatalyst, cursor::cursorInstGetKey(cursor) & 0xFFu, cursor, tree, 0u);
}

}  // namespace

// entityAvatarPinataBifTree_meHandleWaterMsg(tree, stats, msg): water poured near a growing tree (maturity 2): the
// growing tree's watering, then it is being watered.
void entityAvatarPinataBifTree_meHandleWaterMsg(avatar::avatarInst_s* tree, const StatsTree* stats, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  if (part->maturity != 2) {
    return;
  }
  WaterGrowingTree(tree, stats, msg);
  part->isBeingWatered = 1;
}
DETIP_NATIVE(sub_82318808, entityAvatarPinataBifTree_meHandleWaterMsg);

// entityAvatarPinataBifTree_meHandleImpactMsg(tree, msg): in a scene, the host first shakes off every avatar on the
// tree (message 513). A bif part's impact (467) on this tree outside its hit delay: a killer pinata (its thrower of kind
// 2 and mind 1198) knocks all the produce off and the tree explodes; else a tree with produce points drops some and the
// hit delay starts. An impact (455): a tap (kind 9) drops produce on the host when nothing was shaken off (a tree
// waiting for old age is then old), the host sends it, and the tap callout runs. A hit (kinds 1 to 8 but 7) does the
// same and deals its damage; when that kills the tree or its flags ask for it, the tree explodes with a loud noise and
// the spade sound, else the hit callout runs; the host sends the hit. Returns what the original leaves in r3: 1 outside
// a scene (the tree), else the last call's result.
uint32_t entityAvatarPinataBifTree_meHandleImpactMsg(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  constexpr char kSpadeImpactCue[] = "XACT_CUE_SPADE_IMPACT";  // 0x8212C96C
  constexpr uint32_t kCueBytes = 128;
  constexpr uint32_t kKindTap = 9;
  constexpr uint32_t kKindNone = 7;
  constexpr int32_t kCalloutTap = 135;
  constexpr int32_t kCalloutHit = 131;
  constexpr uint32_t kKnockKiller = 8;
  constexpr uint32_t kKnockBifPart = 7;
  constexpr uint32_t kSendTap = 9;
  constexpr uint32_t kSendHit = 8;
  constexpr int32_t kStrategyIdKiller = 1198;
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  auto* impact = reinterpret_cast<ImpactMsg*>(msg);
  if (tree->scene.get() == nullptr) {
    return 1;
  }
  bool shook = false;
  uint32_t result = IsClient() ? 1u : 0u;
  if (result == 0) {
    shook = ShakeAttachedAvatars(tree, &result);
  }

  const uint32_t id = msg->id;
  if (id == kMsgBifPartImpact) {
    if (part->projectileHitDelayTimer > 0.0f) {
      return result;
    }
    const auto* hit = reinterpret_cast<const support::supportPinataMsgProjectileHit_s*>(msg);
    if (hit->target != tree) {
      return result;
    }
    // Another box's hit (entityAvatarPinataBifTreeNetSyncHandleImpact) comes without its projectile.
    avatar::avatarInst_s* projectile = hit->projectile;
    avatar::avatarInst_s* holder = projectile != nullptr ? JuiceOf(projectile)->creator.get() : nullptr;
    if (holder != nullptr && holder->_pinata.tagClass == 2 && entityActorGetStrategyId(holder) == kStrategyIdKiller) {
      support::supportPinataMsg_Send_KnockProduceOff(ManagerAvatar(part), kKnockKiller, 1u);
      _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeExplode);
      return result;
    }
    if (CountProdPoints(part, &result) <= 0) {
      return result;
    }
    result = support::supportPinataMsg_Send_KnockProduceOff(ManagerAvatar(part), kKnockBifPart, 1u);
    part->projectileHitDelayTimer = kHitDelay;
    return result;
  }
  if (id != kMsgImpact) {
    return result;
  }

  const uint32_t kind = impact->kind;
  if (kind - 1u > 8u || kind == kKindNone) {
    return result;
  }
  if (kind == kKindTap) {
    if (!IsClient()) {
      uint32_t knocked = 0;
      if (CountProdPoints(part, &result) != 0 && !shook) {
        knocked = 2;
        support::supportPinataMsg_Send_KnockProduceOff(ManagerAvatar(part), impact->kind, 0u);
        if (part->mode == kBifTreeModeWaitForOldAge) {
          _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeOldAged);
        }
      }
      if (IsHosting()) {
        entityAvatarPinataBifTreeNetSyncSendImpact(tree, kSendTap, knocked);
      }
    }
    return ImpactCallout(tree, impact, kCalloutTap);
  }

  uint32_t sent = 0;
  bool killed = false;
  if (!IsClient()) {
    bool knock = false;
    if (CountProdPoints(part, &result) != 0 && !shook) {
      knock = true;
      sent = 2;
    }
    const uint32_t strength = pinataavatar::pinataavatarImpactGetHitStrength(tree, impact->kind);
    const int32_t health = static_cast<int32_t>(pinataavatar::pinataavatarImpactInflictDamage(tree, strength, 1u));
    if (knock) {
      support::supportPinataMsg_Send_KnockProduceOff(ManagerAvatar(part), impact->kind, 1u);
      if (part->mode == kBifTreeModeWaitForOldAge) {
        _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeOldAged);
      }
    }
    killed = health <= 0;
  }
  if (!killed && (impact->flags & 1u) == 0) {
    ImpactCallout(tree, impact, kCalloutHit);
  } else {
    char cue[kCueBytes] = {};
    std::memcpy(cue, kSpadeImpactCue, sizeof(kSpadeImpactCue));
    ml::mlVec pos;
    avatar::avatarPosGet(tree, &pos);
    support::supportPinataMsg_Send_LoudNoise(&pos, tree->scene);
    _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeExplode);
    sent |= 1u;
    app::appScene_s* scene = tree->scene;
    const uint32_t token = audio::audioCueIdGetToken(cue);
    scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
  }
  result = IsHosting() ? 1u : 0u;
  if (result != 0) {
    result = entityAvatarPinataBifTreeNetSyncSendImpact(tree, kSendHit, sent);
  }
  return result;
}
DETIP_NATIVE(sub_82318AA8, entityAvatarPinataBifTree_meHandleImpactMsg);

// entityAvatarPinataBifTree_meHandleCatalystMsg(tree, stats, msg): a catalyst for a later growth stage waits on the
// tree's list (5). One for now, taken by a growing tree (modes 1 and 2) with fewer than three that wants it, is passed
// to the bif part manager; when that adds it, the tree's catalyst count goes up and the first, second and third reward
// their stat, callout and player (1 to 3). A catalyst not taken runs the refused callout, and the host sends it (0). A
// boost fertiliser the tree has not had sets the manager's anim duration from the stats (4). Returns what became of
// it.
int32_t entityAvatarPinataBifTree_meHandleCatalystMsg(avatar::avatarInst_s* tree, [[maybe_unused]] const StatsTree* stats, obj::objMsg_s* msg) {
  constexpr int32_t kCatalystDelayed = 5;
  constexpr int32_t kCatalystBoosted = 4;
  constexpr int32_t kCalloutRefused = 97;
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  auto* catalyst = reinterpret_cast<CatalystMsg*>(msg);
  const uint32_t flags = catalyst->flags;
  if ((flags & 1u) == 0) {
    if ((flags & 2u) == 0 || part->receivedBoostFertiliser != 0) {
      return 0;
    }
    support::supportPinataMsg_Send_SetAnimDuration(ManagerAvatar(part), BifTreeStats(tree)->bifcommon.seedHoleGrowthScale, 1u);
    part->receivedBoostFertiliser = 1;
    return kCatalystBoosted;
  }
  const int32_t stage = catalyst->stage;
  if (stage >= 0 && part->curGrowthStage < stage) {
    AppendCatalyst(part, catalyst->kind, catalyst->stage);
    return kCatalystDelayed;
  }
  const int32_t mode = part->mode;
  const int32_t before = part->numCatalystsAdded;
  if (mode > 0 && mode <= 2 && before < 3 && (part->catalystMask & catalyst->kind) != 0) {
    // The catalyst's last argument is the stage the original still holds in r7.
    const uint32_t added = support::supportPinataMsg_Send_Catalyst(ManagerAvatar(part), catalyst->kind, 1u, tree->scene, stage);
    const int32_t count = (added != 0 ? 1 : 0) + part->numCatalystsAdded;
    part->numCatalystsAdded = count;
    if (before != count) {
      switch (count) {
        case 1:
          RewardCatalyst(tree, catalyst, 18u, 98);
          return 1;
        case 2:
          RewardCatalyst(tree, catalyst, 19u, 10);
          return 2;
        case 3:
          RewardCatalyst(tree, catalyst, 20u, 11);
          return 3;
        default:
          return 0;
      }
    }
  }
  if (IsClient()) {
    return 0;
  }
  avatar::avatarCalloutExec(&tree->_callout, kCalloutRefused, nullptr, nullptr, tree, tree);
  support::supportPinataAvatarNetSyncCalloutExec(tree, static_cast<uint32_t>(kCalloutRefused));
  return 0;
}
DETIP_NATIVE(sub_823190D0, entityAvatarPinataBifTree_meHandleCatalystMsg);

// _entityAvatarPinataBifTreeMessageHandler(tree, msg): the tree's messages, by id: its growth, water, catalysts, owner,
// packing and sale, climb and perch paths, produce and the live messages of other boxes. Almost every message then goes
// on to the pinata avatar's handler, whose answer is returned (message 37 goes there first). Scene insert and impacts
// return their own handler's answer instead, and a blocked ability modify returns what the original leaves in r3 (the
// stats, nonzero when the tree has them) without the pinata avatar hearing of it.
uint32_t _entityAvatarPinataBifTreeMessageHandler(avatar::avatarInst_s* tree, obj::objMsg_s* msg) {
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  // Retail quirk: without juice the original reads its stats at guest address 0 plus the field.
  const StatsTree* stats = JuiceOf(tree) != nullptr ? BifTreeStats(tree) : nullptr;
  auto* words = reinterpret_cast<bif::bifMsg_s*>(msg);
  switch (msg->id) {
    case kMsgAnimationEvent:
      entityAvatarPinataBifTree_meHandleAnimEventMsg(tree, msg);
      break;
    case kMsgModelSet: {
      const uint32_t result = PassOn(tree, msg);
      CloseBranches(tree);
      return result;
    }
    case kMsgSceneInsert:
      return entityAvatarPinataBifTree_meHandleSceneInsertMsg(tree, msg);
    case kMsgLiveMessageReceived:
      HandleLiveMessage(tree, msg);
      break;
    case kMsgSceneAvatarRemoved:
      ForwardToManagerIfAny(tree, msg);
      break;
    case kMsgSceneBegin:
    case kMsgScenePostLoaded:
      if (support::supportPinataObjIsDecoy(tree) == 0) {
        avatar::avatarAnimManagerRegister(tree);
      }
      break;
    case kMsgSceneEnd: {
      // The scene ends: a tree that is no decoy stops blocking the A star, the avatars on it are shaken off and the bif
      // part manager hears of it.
      if (support::supportPinataObjIsDecoy(tree) == 0) {
        pinataobj::pinataobjAffectAStar(tree, 0u);
      }
      uint32_t ignored = 0;
      ShakeAttachedAvatars(tree, &ignored);
      ForwardToManagerIfAny(tree, msg);
      break;
    }
    case kMsgGetAge:
      words->value.f = part->maturity > 2 ? 1.0f : 0.5f;
      break;
    case kMsgSetOwner:
      HandleSetOwner(tree, msg);
      break;
    case kMsgGetPoliteName: {
      auto* text = reinterpret_cast<TextMsg*>(msg);
      std::snprintf(text->buffer, text->size, "%s biftree", AsCommonStats(stats)->name);  // 0x8212C960
      break;
    }
    case kMsgWater:
      entityAvatarPinataBifTree_meHandleWaterMsg(tree, stats, msg);
      break;
    case kMsgGetIsTooDry:
      if (part->mode == kBifTreeModeMature && !(part->watermeter.level > part->watermeter.spec.levels[1])) {
        words->value.u = 1;
      }
      break;
    case kMsgGetIsTooWet:
      if (part->mode == kBifTreeModeMature && !(part->watermeter.level < part->watermeter.spec.levels[4])) {
        words->value.u = 1;
      }
      break;
    case kMsgGetWarningDry:
      HandleWarningDry(part, msg);
      break;
    case kMsgGetWarningWet:
      HandleWarningWet(part, msg);
      break;
    case kMsgAbilityModify:
      if (static_cast<int32_t>(words->pass) == kAbilityModifyBlocked) {
        return stats != nullptr ? 1u : 0u;
      }
      break;
    case kMsgAvatarPacked:
      HandleAvatarPacked(tree, msg);
      break;
    case kMsgAvatarUnpacked:
      if (reinterpret_cast<AvatarMsg*>(msg)->avatar.get() == tree) {
        _entityAvatarPinataBifTreeInstSetMode(tree, static_cast<uint32_t>(part->prevMode));
      }
      break;
    case kMsgAvatarUnmarked:
      if (reinterpret_cast<AvatarMsg*>(msg)->avatar.get() == tree) {
        _entityAvatarPinataBifTreeInstSetMode(tree, static_cast<uint32_t>(part->prevMode));
        SetInPlay(tree, 1u);
      }
      break;
    case kMsgBifPartHasFinishedAnimating: {
      entityAvatarPinataBifPlantGrowthStage_s* group = StageGroupOf(part, msg);
      if (group->hasReceivedFinishedMsg == 0) {
        support::supportPinataBifMsgRelayMessageHandler(group, tree, msg);
      }
      break;
    }
    case kMsgUpdateNetSyncMode:
      HandleUpdateNetSyncMode(tree);
      break;
    case kMsgDie:
      entityAvatarPinataBifTreeBifPartManagerDestroyBifComponents(tree);
      break;
    case kMsgGetBifBranchFromAnim:
    case kMsgGetBifBranchFromVertexPathUid:
    case kMsgGetNumProdPoints:
    case kMsgSetAnimDuration:
    case kMsgWaterMeterInDangerLevels:
    case kMsgSetProduceWillFallNext:
    case kMsgAttachedToTree:
    case kMsgAttachToTree:
    case kMsgGetBifPartByUid:
    case kMsgGetJournalData:
      ForwardToManager(tree, msg);
      break;
    case kMsgBifPartFullyGrown:
    case kMsgBifPartStunted:
      entityAvatarPinataBifTree_meUpdateTreeAndGrowthStageGroup(tree, words->growthStage.i);
      break;
    case kMsgPauseBifParts:
    case kMsgGetBifPartLargestProgress:
    case kMsgCheckIfBranchesCatchingUp:
      support::supportPinataBifMsgRelayMessageHandler(StageGroupOf(part, msg), tree, msg);
      break;
    case kMsgGetWaterMeter:
      reinterpret_cast<ReplyMsg<bif::bifWatermeter_s>*>(msg)->reply = &part->watermeter;
      break;
    case kMsgGetBifSpecAid:
      stats::statsAvatarBifTreeGetSpecAid(stats, reinterpret_cast<AidMsg*>(msg)->aid);
      break;
    case kMsgCatalyst:
      if (entityAvatarPinataBifTree_meHandleCatalystMsg(tree, stats, msg) > 0 && IsHosting() && tree->scene.get() != nullptr) {
        net::netSyncBifSendCatalystMsg(tree, reinterpret_cast<CatalystMsg*>(msg)->kind, part->curGrowthStage);
      }
      break;
    case kMsgDelayedCatalyst:
      // A node (the catalyst and the stage it waits for) on the end of the waiting list.
      AppendCatalyst(part, words->arg[0].u, words->growthStage.i);
      break;
    case kMsgGetNumGrowthStages:
      words->value.i = part->numGrowthStages;
      break;
    case kMsgGetCurrentGrowthStage:
      words->growthStage.i = part->curGrowthStage;
      break;
    case kMsgGetAnimBlendMode:
      words->value.i = part->animBlendMode;
      break;
    case kMsgSetPreferredSurfaces: {
      const uint32_t surfaces = words->value.u;
      if (surfaces != 0) {
        part->preferredSurfaces = surfaces;
      } else {
        entityAvatarPinataBifTreeInstSetPreferredSurfaces(tree);
      }
      break;
    }
    case kMsgAddToOwnersValue:
      part->value += words->value.i;
      meCalculateTreeValue(tree);
      break;
    case kMsgNotifyOwnerToExposePerchPath: {
      const int32_t path = words->value.i;
      if (path >= 0) {
        entityAvatarPinataBifTreeClimbPathSetFullyGrown(tree, path, static_cast<int32_t>(words->pass));
      }
      break;
    }
    case kMsgNotifyOwnerOfNewProduce:
      ++part->numFruitProduced;
      break;
    case kMsgGetNumProduceProduced:
      words->value.i = part->numFruitProduced;
      break;
    case kMsgProdPointSpent:
      _entityAvatarPinataBifTreeInstTrySetOldAge(tree, 0u);
      break;
    case kMsgSetFullyGrown:
      entityAvatarPinataBifTree_meGrowInstantly(tree, msg);
      break;
    case kMsgVisionCardCheats:
      HandleVisionCardCheats(part, msg);
      break;
    case kMsgWaterFromRemote:
      HandleWaterFromRemote(tree, msg);
      break;
    case kMsgImpact:
    case kMsgBifPartImpact:
      return entityAvatarPinataBifTree_meHandleImpactMsg(tree, msg);
    case kMsgIsHappy:
      words->value.u = part->isHappy;
      break;
    case kMsgGetBifFactory:
      reinterpret_cast<ReplyMsg<bif::bifFactory_s>*>(msg)->reply = part->factory;
      break;
    case kMsgGetBifTrunk:
      reinterpret_cast<ReplyMsg<bif::bifPartInst_s>*>(msg)->reply = part->collaboration;
      break;
    case kMsgCanBePlaced:
      HandleCanBePlaced(tree, msg);
      break;
    case kMsgAddPerchPath: {
      // entityAvatarBifTreeClimbPathRegisterPerchBranch, inlined: a perch path link (the branch's path, the climb path).
      const auto* perch = reinterpret_cast<const PerchPathMsg*>(msg);
      const int32_t climb = perch->climb;
      const int32_t branch = perch->branch;
      auto* link = static_cast<perchPathLink_s*>(ds::dsList2Insert(&part->perchPathLinks));
      link->mayaPathId = branch;
      link->branchId = climb;
      break;
    }
    case kMsgGetMaturity:
      words->value.i = part->maturity;
      break;
    case kMsgSetMarkedForSale:
      if (words->value.u != 0) {
        StoreMode(part);
        _entityAvatarPinataBifTreeInstSetMode(tree, kBifTreeModeMarkedForSale);
      } else {
        _entityAvatarPinataBifTreeInstSetMode(tree, static_cast<uint32_t>(part->prevMode));
      }
      break;
    default:
      break;
  }
  return PassOn(tree, msg);
}
DETIP_NATIVE(sub_82316A88, _entityAvatarPinataBifTreeMessageHandler);

}  // namespace detip::native::entity
