// entity_avatar_pinata_houseblock, native: the house block, the building site a pinata home is built on: its class, its
// construction, the house it turns into (and the dummy house shown while it is being built), its modes, its tick, its
// messages and its save.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_builder.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/home_sites.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_builder_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace houseblock;
namespace fpu = ml::fpu;

namespace {

using Block = entityAvatarPinataHouseBlockInst_s;
using Stats = stats::statsAvatarHouseBlock_s;

// The messages the block reads (guest offsets in the comments).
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

struct AvatarMsg {  // 160: an avatar removed at +4
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

struct WordsMsg {  // 260, 265, 267, 357: words at +4, +8 and +12 (266, 287, 288 and 289 have their own layouts)
  obj::objMsg_s head;
  uint32_t word04;
  uint32_t word08;
  uint32_t word0C;
};

template <typename T>
struct ReplyMsg {  // 360, 361: an address answered at +4
  obj::objMsg_s head;
  Ptr<T> reply;
};

struct ImpactMsg {  // 455: the shake's kind at +16
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> maker;   // +0x04
  Ptr<avatar::avatarInst_s> source;  // +0x08
  Ptr<avatar::avatarInst_s> part;    // +0x0C
  uint32_t kind;                     // +0x10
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
  uint32_t unknown_24;               // +0x24
};

// The messages the block handles.
constexpr uint32_t kMsgSetScene = 44;
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgBeginLoad = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneInsertDone = 173;
constexpr uint32_t kMsgScenePostLoaded = 174;
constexpr uint32_t kMsgHide = 253;
constexpr uint32_t kMsgJuiceChanged = 260;
constexpr uint32_t kMsgOpenDoor = 265;
constexpr uint32_t kMsgDoorState = 266;
constexpr uint32_t kMsgCloseDoor = 267;
constexpr uint32_t kMsgStartBuilding = 270;
constexpr uint32_t kMsgExplode = 271;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kMsgOccupy = 287;
constexpr uint32_t kMsgVacate = 288;
constexpr uint32_t kMsgIsVacant = 289;
constexpr uint32_t kMsgApprove = 356;
constexpr uint32_t kMsgIsApproved = 357;
constexpr uint32_t kMsgGetEntrance = 360;
constexpr uint32_t kMsgGetQueue = 361;
constexpr uint32_t kMsgShake = 455;
constexpr uint32_t kMsgCanBePlaced = 479;
constexpr uint16_t kLiveMode = 199;     // the block's mode, packed after the 21 bit game id
constexpr uint16_t kLiveApprove = 200;

// House 528 is built as tag 2221. (A block's house is tags::HomeOfSite: its tag less 951, or a mod's own.)
constexpr int32_t kHouseOddTag = 528;
constexpr int32_t kHouseOddTagBuilt = 2221;
constexpr uint32_t kCreateDummyFlags = 11;

constexpr uint32_t kOwnerGarden = 12;
constexpr uint32_t kOwnerGardenToo = 15;
constexpr uint32_t kSwitchBuilding = 50;
constexpr uint32_t kSwitchRoof = 51;
constexpr uint32_t kAbilityPlace = 65;
constexpr uint32_t kApprovedHitPoints = 60;
constexpr uint8_t kFadeBuilding = 180;
constexpr uint8_t kFadeShown = 255;

// What clearing the block's place reads: the volumes it tests and the hits' mask. The cleared ones explode with the
// common burst (ExplodePartsSetBurst).
constexpr uint32_t kVolumeMask = 4;
constexpr uint32_t kHitMask = 1028;
constexpr int32_t kJuiceOwnerCarried = 11;
constexpr int32_t kTagClassSelfDestructs = 29;
constexpr float kDieTime = -2.0f;       // 0x82161104

// The build counter: its texture, its XUI scene and classes, and the build seconds printed into a shared buffer
// (0x83E9F4B0, 2048 bytes).
constexpr char kCounterTextureName[] = "buildertext_0";
constexpr char16_t kCounterClassName[] = u"BuilderHouseblockCounter";  // 0x8212DD0C
constexpr char16_t kXuiSceneClassName[] = u"XuiScene";
constexpr char16_t kCounterFormat[] = u"%i";
constexpr uint32_t kXuiCounterScene = 47;
constexpr uint32_t kCounterTextChars = 2048 / sizeof(char16_t);

// The building animations one of which starts at random, and the timer's range (the pole heights' third, 0x8210A9F4)
// and base.
constexpr const char* kBuildAnims[] = {"drill", "hammer", "saw", "sand", "grind"};
constexpr float kAnimPick = -5.0f;      // 0x821611B4: a draw times it is minus the index
constexpr float kAnimTimerRange = 10.0f;
constexpr float kAnimTimerBase = 5.0f;  // 0x820E6E90

constexpr float kQuarterTurn = 1.5707964f;  // 0x82161234: pi / 2
constexpr float kAutoCloseTime = 6.0f;  // 0x821319B0
constexpr float kSmokeScale = 3.0f;     // 0x8212B3DC
constexpr double kTwoPiDouble = 6.2831854820251465;  // 0x821612B0
constexpr float kTurnRate = 4.712389f;  // 0x82161470: 3 pi / 2

// The player slot the block raises the cursor camera for, of the nine.
constexpr uint32_t kPlayerSlots = 9;
constexpr uint32_t kPlayerSlotHouseCamera = 4;

// The fx run time's flags: a position and a scale.
constexpr uint32_t kRunTimePosAndScale = avatar::kRunTimeHasWp | avatar::kRunTimeHasScale;

// The classes the counter's set up finds the first time (0x83D1FA5C and 0x83D1FA58).
ui::uiXuiClass_s* g_counterClass = nullptr;
ui::uiXuiClass_s* g_xuiSceneClass = nullptr;

// The counter's XUI scene: its render texture goes on the block's model, its count label shows the seconds left.
ui::uiBuilderHouseblockCounter_s* CounterOf(void* counter) {
  return static_cast<ui::uiBuilderHouseblockCounter_s*>(counter);
}

// The stats data of the block's juice (null without one), the code's `juice && juice->stats ? juice->stats->data : 0`.
const Stats* JuiceStats(avatarInst_s* block) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(block);
  if (juice != nullptr && juice->statsUnit.get() != nullptr) {
    return reinterpret_cast<const Stats*>(juice->statsUnit->common.get());
  }
  return nullptr;
}

// The juice owners a block can be built on.
bool IsBuildOwner(int32_t owner) {
  return owner == 1 || owner == 15 || owner == 8 || owner == 11;
}

// The juice's owner. Retail quirk: without a juice the original reads guest address 28; a native block always has one.
int32_t JuiceOwner(avatarInst_s* block) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(block);
  return juice != nullptr ? juice->owner : 0;
}

// The house of the block's tag, made in the block's scene at its interact position on the floor, turned as the block
// plus the stats' yaw. Returns it.
avatarInst_s* CreateHouseAt(avatarInst_s* block, uint32_t flags) {
  const Stats* stats = HouseBlockStats(block);
  const int32_t house = tags::HomeOfSite(block->_pinata.tag);
  ml::mlRot_s pyr;
  ml::mlVec pos;
  float radius;
  avatar::avatarRotGetPYR(block, &pyr);
  support::supportPinataAvatarGetInteractPosAndRadius(block, &pos, &radius, 1u);
  pyr.y += stats->yaw;
  pos.y = 0.0f;
  const int32_t tag = house == kHouseOddTag ? kHouseOddTagBuilt : house;
  return spawn::spawn_supportPinataCreateGeneralEx(block->scene, &pos, &pyr, tag, block, flags, 1.0f, 1.0f);
}

// The mixer's first controller unpaused once when an animation plays and it is paused, or paused once when none plays
// and it is not; the mixer marked changed when it changes.
void SetAnimPaused(avatarInst_s* block, bool pause) {
  anim::animMixer_s* mixer = block->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* ctrl = mixer->streamUnits.get()[0].anCtrl;
  const bool paused = ctrl != nullptr && ctrl->paused != 0;
  if (pause == paused) {
    return;
  }
  if (ctrl != nullptr) {
    ctrl->paused = static_cast<uint8_t>(ctrl->paused + (pause ? 1 : 255));
  }
  mixer->blendThresholdIsDirty = 1u;
  mixer->dirty = 1u;
}

// Whether a model asset has parts to explode into: its scene graph's extended joints (+92 of the scene graph its data
// holds at +48).
bool HasExplodeParts(const db::dbModel_s* model) {
  const scenegraph::dbScenegraph_s* graph = model->runtime->scenegraph;
  return graph != nullptr && graph->numExtendedJoints != 0;
}

// The avatar's explode parts made, when its model has them.
void MakeExplodeParts(avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr || !HasExplodeParts(model)) {
    return;
  }
  void* room = AllocateCleared(entityAvatarFxExplodePartsParamsSize());
  auto* params = static_cast<entityAvatarFxExplodePartsParams_s*>(room);
  entityAvatarFxExplodePartsParamsInit(params, avatar);
  ExplodePartsSetBurst(params, avatar->_model.scale.z);
  obj::objFactoryNewInstX(static_cast<obj::objParams_s*>(room));
  Free(room);
}

// One avatar in the block's place cleared: one that may be ignored, or is carried, stays (a carried avatar ends the
// search of this volume, returned true); a block of tag class 29 dies itself instead; else the avatar explodes into its
// parts when it has them and is removed from the scene.
bool ClearAvatar(avatarInst_s* block, avatarInst_s* avatar) {
  if (support::supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(avatar) == 0) {
    return false;
  }
  pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
  if (juice != nullptr && juice->owner == kJuiceOwnerCarried) {
    return false;
  }
  if (cursor::cursorMainGetCursorCarryingAvatar(avatar) != nullptr) {
    return true;
  }
  if (static_cast<int32_t>(block->_pinata.tagClass) == kTagClassSelfDestructs) {
    support::supportPinataMsg_Send_Die(block, 0u, kDieTime);
    return false;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);  // the original keeps it, unused
  MakeExplodeParts(avatar);
  if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  return false;
}

// The emitter of an fx handle: its page (bits 8 to 15) and slot (bits 0 to 7) in the scene's emitter lists.
fx::fxNextGenEmitter_s* FxEmitter(fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t page = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  return workspace->lists[page]->slots.get()[slot];
}

}  // namespace

// entityAvatarPinataHouseBlock_meGetSize(sizeInfo): a house block's instance and parameter sizes (4504 and 744 bytes on
// the guest).
void entityAvatarPinataHouseBlock_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<Block>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataHouseBlockParams_s>();
}
DETIP_NATIVE(sub_82349A98, entityAvatarPinataHouseBlock_meGetSize);

// entityAvatarPinataHouseBlockClassFuncGet() (IDA: entityAvatarPinataHouseBlock_ClassFuncInit): the house block's
// function table, the pinata avatar's with the block's own functions over it, filled on the first call (the init is
// inlined): its size, constructor, destructor, draw, messages, tick and the create net sync set.
obj::objFunc_s* entityAvatarPinataHouseBlockClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<Block>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataHouseBlock_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataHouseBlock_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataHouseBlock_meInstDestruct>;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataHouseBlock_meInstMessage>;
    funcs->avatar.tickX = entityAvatarPinataHouseBlock_meInstTick;
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataHouseBlockNetSyncPackCreate, _entityAvatarPinataHouseBlockNetSyncUnpackCreate, _entityAvatarPinataHouseBlockNetSyncGetCreateSize, entityAvatarPinataHouseBlockNetSyncGetCreateParamsSize, _entityAvatarPinataHouseBlockNetSyncCreateExecute);
  });
}
DETIP_NATIVE(sub_82349AB0, entityAvatarPinataHouseBlockClassFuncGet);

// entityAvatarPinataHouseBlock_meInstConstruct(block, params, loading): the block's timers and flags (it builds on the
// juice owners 1, 8, 11 and 15, mode 0 there, mode 2 elsewhere), its explosion fx, the juice's impact and A star
// callbacks and its counter; a new block (not loading) also starts unripe with its entrance and queue lists.
// Returns 1.
uint32_t entityAvatarPinataHouseBlock_meInstConstruct(avatarInst_s* block, const obj::objParams_s* params, int32_t loading) {
  Block* part = HouseBlockOf(block);
  if (loading == 0) {
    block->_pinata.isMature = 0;
    pinataavatar::pinataavatarInstSetMature(block, 0u);
  }
  const Stats* stats = JuiceStats(block);
  part->canBePlaced = 1;
  // Retail quirk: without stats the build time is read at guest address 840; a native block always has them.
  part->buildCompleteTimer = static_cast<float>(stats != nullptr ? stats->buildingTime : 0);
  const bool onBuildFloor = IsBuildOwner(JuiceOwner(block));
  part->doorOpen = 0;
  part->completed = 0;
  part->onBuildFloor = onBuildFloor ? 1u : 0u;
  part->approved = 0;
  part->sceneEnding = 0;
  part->angle = 0.0f;
  std::memcpy(part->fxExplodeAid, HouseBlockParamsOf(params)->fxExplodeAid, sizeof(part->fxExplodeAid));
  part->waitingForHouseBundleLoaded = 0;
  part->animStarted = 0;
  part->cameraRaised = 0;
  block->_draw.colour.a = kFadeBuilding;
  pinatajuice::pinatajuiceInst_s* owner = Juice(block);
  if (owner != nullptr) {
    pinatajuice::pinatajuiceInstSetImpactReply(owner, entityAvatarPinataHouseBlock_meOnImpact);
    pinatajuice::pinatajuiceInstSetHardImpactReply(owner, entityAvatarPinataHouseBlock_meOnImpact);
    pinatajuice::pinatajuiceInstSetAdjustOccupancy(owner, entityAvatarPinataHouseBlock_meAffectAStar);
  }
  entityAvatarPinataHouseBlockSetMode(block, part->onBuildFloor != 0 ? kHouseBlockModeInit : kHouseBlockModeWaitingForBuilder);
  entityAvatarPinataHouseBlock_meSetUpCounter(block);
  if (loading == 0) {
    part->entrance.avatar = block;
    ds::dsList2ConstructX(&part->entrance.inUse, static_cast<int32_t>(sizeof(support::supportPinataEntranceEntry_s)), 10, 0);
    ds::dsList2ConstructX(&part->queue, static_cast<int32_t>(sizeof(support::supportPinataQueueEntry_s)), 8, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_82349B88, entityAvatarPinataHouseBlock_meInstConstruct);

// entityAvatarPinataHouseBlock_meInstDestruct(block): the dummy house removed, the entrance (and its path object) and
// queue lists freed, the counter's texture override let go and the house bundles freed.
void entityAvatarPinataHouseBlock_meInstDestruct(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse(block);
  ds::dsList2Destruct(&part->entrance.inUse);
  if (part->entrance.pathObject.get() != nullptr) {
    scene::scenePathObjectFree(part->entrance.pathObject);
    part->entrance.pathObject = nullptr;
  }
  ds::dsList2Destruct(&part->queue);
  gl::glModelTexOverride_s* texOverride = part->counterOverride;
  if (texOverride != nullptr) {
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0u);
    gl::glMemFree(texOverride);
  }
  part->counterOverride = nullptr;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
}
DETIP_NATIVE(sub_82349D28, entityAvatarPinataHouseBlock_meInstDestruct);

// entityAvatarPinataHouseBlock_meLoadHouseBundles(block, forceSync): the bundles of the block's house (its tag less
// 951) loaded into the block's load unit.
void entityAvatarPinataHouseBlock_meLoadHouseBundles(avatarInst_s* block, uint32_t forceSync) {
  char name[stats::kAidTextSize];
  alignas(8) uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tags::HomeOfSite(block->_pinata.tag), name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadUnit_s* unit = &HouseBlockOf(block)->loadUnit.unit;
  asset::assetDbPackageManagerInitLoadUnit(unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, forceSync, 0);
}
DETIP_NATIVE(sub_82349DA8, entityAvatarPinataHouseBlock_meLoadHouseBundles);

// entityAvatarPinataHouseBlock_meCreateHouse(block, real): the house made over the block (flags 11 for a real one, 0
// otherwise), the house bundles freed; a house that is not real also unlocks the house's journal entry. Returns it.
avatarInst_s* entityAvatarPinataHouseBlock_meCreateHouse(avatarInst_s* block, uint32_t real) {
  avatarInst_s* house = CreateHouseAt(block, real != 0 ? kCreateDummyFlags : 0u);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&HouseBlockOf(block)->loadUnit.unit);
  if (real == 0) {
    support::supportPinataMsg_Send_JournalEntryUnlock(tags::HomeOfSite(block->_pinata.tag));
  }
  return house;
}
DETIP_NATIVE(sub_8234B270, entityAvatarPinataHouseBlock_meCreateHouse);

// entityAvatarPinataHouseBlock_meCreateDummyPinataHouse(block): the house shown while the block builds: not synced
// (bit 0 of its net sync properties, then its can sync answer kept), and pointing back at the block from its juice
// (the object told on scene insert).
void entityAvatarPinataHouseBlock_meCreateDummyPinataHouse(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  avatarInst_s* house = CreateHouseAt(block, kCreateDummyFlags);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
  part->dummyHouse = house;
  obj::objNetSyncInst_s& netsync = house->objectInstance._netsync;
  netsync.properties |= 1u;
  netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&house->objectInstance);
  Juice(part->dummyHouse)->objToNotifyOnSceneInsert = block;
}
DETIP_NATIVE(sub_8234B348, entityAvatarPinataHouseBlock_meCreateDummyPinataHouse);

// entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse(block): the dummy house taken out of its scene (unless it is
// already in the delete list) and forgotten.
void entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  avatarInst_s* house = part->dummyHouse;
  if (house == nullptr) {
    return;
  }
  if (house->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(house->tickTreeNode.childPtr, house);
    scene::meRemoveInst(house);
  }
  part->dummyHouse = nullptr;
}
DETIP_NATIVE(sub_8234B428, entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse);

// entityAvatarPinataHouseBlock_meOnImpact(block): a completed block goes when hit (not on a client box), and the
// session is told. Returns 1.
uint32_t entityAvatarPinataHouseBlock_meOnImpact(avatarInst_s* block) {
  if (!IsClient() && HouseBlockOf(block)->completed != 0) {
    entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeGone);
    entityAvatarPinataHouseBlockNetSyncSendMode(block);
  }
  return 1;
}
DETIP_NATIVE(sub_8234B490, entityAvatarPinataHouseBlock_meOnImpact);

// entityAvatarPinataHouseBlockSetMode(block, mode): the block's new mode (none once it has gone) and what starts with
// it: 1 turns it a quarter, 2 shows it fully, 3 resets the rumble and opens the door (to close after 6 seconds), 4
// closes it, 5 starts the building animation, 7 completes it (open, completed, ripe), 10 builds the real house (on the
// host, for a completed block) and blows the block up in smoke.
void entityAvatarPinataHouseBlockSetMode(avatarInst_s* block, uint32_t mode) {
  Block* part = HouseBlockOf(block);
  const int32_t current = part->mode;
  if (current == static_cast<int32_t>(mode) || current == kHouseBlockModeGone) {
    return;
  }
  part->mode = static_cast<int32_t>(mode);
  switch (mode) {
    case kHouseBlockModeInitRotate:
      part->angle += kQuarterTurn;
      break;
    case kHouseBlockModeWaitingForBuilder:
      block->_draw.colour.a = kFadeShown;
      break;
    case kHouseBlockModeOpenDoor:
      pad::padHardwareRumbleReset();
      if (block->_anim.table.get() != nullptr) {
        PlayBlockAnim(block, "open");
      }
      part->overrideAutoCloseTimer = kAutoCloseTime;
      break;
    case kHouseBlockModeCloseDoor:
      if (block->_anim.table.get() != nullptr) {
        PlayBlockAnim(block, "close");
      }
      break;
    case kHouseBlockModeBuilding:
      avatar::avatarModelSetSwitchState(block, kSwitchBuilding, 0u);
      part->animStarted = 1;
      entityAvatarPinataHouseBlock_meStartAnimation(block);
      break;
    case kHouseBlockModeFinished:
      entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeOpenDoor);
      part->completed = 1;
      block->_pinata.isMature = 1;
      pinataavatar::pinataavatarInstSetMature(block, 1u);
      break;
    case kHouseBlockModeGone: {
      if (!IsClient() && part->completed != 0) {
        pinataobj::pinataobjAffectAStar(block, 0u);
        entityAvatarPinataHouseBlock_meCreateHouse(block, 0u);
        entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse(block);
      }
      ml::mlVec pos;
      avatar::avatarPosGet(block, &pos);
      entityAvatarPinataHouseBlock_meSpawnSmoke(block, part->fxExplodeAid, &pos);
      if (block->_anim.table.get() != nullptr) {
        PlayBlockAnim(block, "explode");
      }
      ui::uiGameAvatarRefreshDisplay(block);
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_8234B4F0, entityAvatarPinataHouseBlockSetMode);

// entityAvatarPinataHouseBlock_meSpawnSmoke(avatar, aid, pos): the explosion fx of a 128 byte asset id played in the
// avatar's scene at pos, scaled by three times the avatar's size (3 for a size up to 1), its emitter kept alive.
void entityAvatarPinataHouseBlock_meSpawnSmoke(avatarInst_s* avatar, const char* aid, const ml::mlVec* pos) {
  if (std::memcmp(aid, "aid_", 4) != 0) {
    return;
  }
  alignas(8) uint8_t shortAid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, shortAid);
  if (asset::assetDbExists(shortAid) == 0) {
    return;
  }
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return;
  }
  // The shared run time (0x83EA04C0): the position, then the scale with its flags.
  avatar::dbOpCodeRunTime_s runTime{};
  runTime.flags = avatar::kRunTimeHasWp;
  runTime.wp = *pos;
  float scale = avatar->_model.scale.z * avatar->scale.z;
  runTime.flags = kRunTimePosAndScale;
  if (!(scale > 1.0f)) {
    scale = kSmokeScale;
  } else {
    scale *= kSmokeScale;
  }
  runTime.scale = scale;
  alignas(8) uint8_t fxAid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, fxAid);
  const int32_t handle = fx::fxNextGenSceneExecAsset(&scene->fxNextGen, fxAid, &runTime);
  if (handle == -1) {
    return;
  }
  fx::fxNextGenEmitter_s* emitter = FxEmitter(&scene->fxNextGen, handle);
  emitter->flags |= 8u;
}
DETIP_NATIVE(sub_8234BAF8, entityAvatarPinataHouseBlock_meSpawnSmoke);

// entityAvatarPinataHouseBlock_meAffectAStar(block, affect): the entrance's A star cells and the block's occupancy (its
// stats' occupancy) set or cleared. The original returns what pinataAvatarAdjustOccupancy leaves.
void entityAvatarPinataHouseBlock_meAffectAStar(avatarInst_s* block, uint32_t affect) {
  support::supportPinataEntranceAffectAStar(&HouseBlockOf(block)->entrance, affect);
  const Stats* stats = JuiceStats(block);
  const uint32_t occupancy = stats != nullptr ? stats->avatarCommon.common.canConstrainAStarFreeSpace : 0u;
  pinataavatar::pinataAvatarAdjustOccupancy(block, affect, occupancy);
}
DETIP_NATIVE(sub_8234BC08, entityAvatarPinataHouseBlock_meAffectAStar);

// entityAvatarPinataHouseBlock_meSetUpCounter(block): the build counter: a texture override on the block's model, the
// counter's XUI scene opened for the block, and its texture put on the override.
void entityAvatarPinataHouseBlock_meSetUpCounter(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  part->counterOverride = gl::glModelTexOverrideAlloc(block->_model.draw, kCounterTextureName);
  ui::uiXuiSystem_s* xui = ui::uiSystemInstGetXuiSystem();
  const uint32_t scene = ui::uiXuiSystemOpenScene(xui, kXuiCounterScene, nullptr, ui::uiSystemInstGetUserIndex(), block, 0u, 0xFFFFFFFFu, 0u, 0u, 1u, 0u);
  const uint32_t handle = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(xui), scene);
  if (g_counterClass == nullptr) {
    g_counterClass = ui::uiXuiFindClass(kCounterClassName);
    g_xuiSceneClass = ui::uiXuiFindClass(kXuiSceneClassName);
  }
  void* counter = nullptr;
  ui::uiXuiObjectFromHandle(handle, &counter);
  part->counter = counter;
  gl::glModelTexOverrideReplaceTexture(part->counterOverride, CounterOf(counter)->scene.scene.dbTexture.get(), 0u);
}
DETIP_NATIVE(sub_8234BC80, entityAvatarPinataHouseBlock_meSetUpCounter);

// entityAvatarPinataHouseBlockInst_Serialise(stream, block): a house block: buildCompleteTimer, animationTimer,
// canBePlaced, doorOpen, completed, explode, occupied, approved, sceneEnding, waitingForHouseBundleLoaded, mode, angle,
// overrideAutoCloseTimer, fxExplodeAid, dummyHouse, entrance, queue. Returns 1.
int32_t entityAvatarPinataHouseBlockInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* block) {
  using namespace serialise;
  constexpr uint32_t kNodeAssetIdText = 1001;
  constexpr uint32_t kNodeEntrance = 0xFFFFB402u;  // -19454
  constexpr uint32_t kNodeQueue = 0xFFFFB406u;     // -19450
  Block* part = HouseBlockOf(block);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<Block>());
  RWFloat(stream, &part->buildCompleteTimer, "buildCompleteTimer");
  RWFloat(stream, &part->animationTimer, "animationTimer");
  RWBool(stream, &part->canBePlaced, "canBePlaced");
  RWBool(stream, &part->doorOpen, "doorOpen");
  RWBool(stream, &part->completed, "completed");
  RWBool(stream, &part->explode, "explode");
  RWBool(stream, &part->occupied, "occupied");
  RWBool(stream, &part->approved, "approved");
  RWBool(stream, &part->sceneEnding, "sceneEnding");
  RWBool(stream, &part->waitingForHouseBundleLoaded, "waitingForHouseBundleLoaded");
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWFloat(stream, &part->angle, "angle");
  RWFloat(stream, &part->overrideAutoCloseTimer, "overrideAutoCloseTimer");
  RWStructure(stream, part->fxExplodeAid, "fxExplodeAid", kNodeAssetIdText, 1u, audio::assetIdText_Serialise);
  RWPointer(stream, &part->dummyHouse, "dummyHouse");
  RWStructure(stream, &part->entrance, "entrance", kNodeEntrance, 1u, support::supportPinataEntrance_Serialise);
  RWStructure(stream, &part->queue, "queue", kNodeQueue, 1u, support::supportPinataQueue_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8234C1A8, entityAvatarPinataHouseBlockInst_Serialise);

// entityAvatarPinataHouseBlock_meStartAnimation(block): one of the five building animations at random ("drill",
// "hammer", "saw", "sand" or "grind"), the animation unpaused when it plays and paused when it does not, and the
// block's animation timer set to 5 to 15 at random.
void entityAvatarPinataHouseBlock_meStartAnimation(avatarInst_s* block) {
  const float draw = ml::RandomUnit();
  const anim::animTableEntry_s* entry = nullptr;
  if (block->_anim.table.get() != nullptr) {
    const int32_t index = static_cast<int32_t>(draw * kAnimPick);
    const char* name = kBuildAnims[-index];
    entry = avatar::avatarAnimTableGetAnimTableEntry(block, name, nullptr);
    if (entry != nullptr) {
      avatar::avatarAnimTableSetAnimFromExternTableEntry(block, block->_anim.table, entry);
    }
  }
  SetAnimPaused(block, entry == nullptr);
  const float timerDraw = ml::RandomUnit();
  HouseBlockOf(block)->animationTimer = timerDraw * kAnimTimerRange + kAnimTimerBase;
}
DETIP_NATIVE(sub_8234B768, entityAvatarPinataHouseBlock_meStartAnimation);

// entityAvatarPinataHouseBlock_meSetSwitches(block): each of the model's first 27 switches it has shown in its stats'
// mask (mask word -1) or hidden (its two bits set to 1, mask word 0), then the model marked to redraw its switches.
void entityAvatarPinataHouseBlock_meSetSwitches(avatarInst_s* block) {
  constexpr int32_t kSwitchCount = 27;
  // Retail quirk: without stats the mask is read from guest address 844; a native block always has them.
  const Stats* stats = HouseBlockStats(block);
  const uint32_t mask = stats != nullptr ? stats->switchMask : 0u;
  for (int32_t i = 0; i < kSwitchCount; ++i) {
    model::modelInst_s* model = block->_model.draw;
    if (model == nullptr) {
      continue;
    }
    const uint32_t index = static_cast<uint32_t>(i) & 0xFFu;
    if (!db::dbModelSwitchesHas(db::dbModelGetSwitches(gl::glModelGetDbModel(model)), index)) {
      continue;
    }
    uint32_t* state = &gl::glModelGetMaskWords(model)[i];
    *state = 0u;
    if ((mask & (1u << i)) != 0) {
      *state = 0xFFFFFFFFu;
      continue;
    }
    const uint32_t bit = (index << 1) & 0x1FEu;
    uint8_t* bits = gl::glModelGetSwitchStates(model) + (bit >> 3);
    const uint32_t shift = bit & 7;
    *bits = static_cast<uint8_t>((*bits & ~(3u << shift)) | (1u << shift));
    *state = 0u;
  }
  model::modelInst_s* model = block->_model.draw;
  if (model != nullptr) {
    uint8_t* flags = gl::glModelGetSwitchFlags(model);
    *flags = static_cast<uint8_t>((*flags & 0x3Fu) | 0x40u);
    *flags = static_cast<uint8_t>((*flags & ~0x30u) | 0x10u);
  }
}
DETIP_NATIVE(sub_8234B960, entityAvatarPinataHouseBlock_meSetSwitches);

// entityAvatarPinataHouseBlock_meDestroyAllHitContacts(block, scene, dummy): everything the block's volumes touch (but
// the block and its dummy house) cleared away (ClearAvatar), volume by volume; the hit workspace unlocked after.
void entityAvatarPinataHouseBlock_meDestroyAllHitContacts(avatarInst_s* block, app::appScene_s* scene, avatarInst_s* dummy) {
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(&scene->objhit);
  *static_cast<Ptr<avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList)) = block;
  if (dummy != nullptr) {
    *static_cast<Ptr<avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList)) = dummy;
  }
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(block, kVolumeMask, 0u, 0xFFFFFFFFu, 1u);
  for (; volume != nullptr; volume = reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::avatarVolumeFindUnit(block, volume, kVolumeMask, 0u, 0xFFFFFFFFu))) {
    ml::mlVec sphere;
    anim::animPose_s* pose = avatar::avatarModelGetPose(block);
    const float radius = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &block->_mtx.basis, pose, &sphere);
    const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, &sphere, radius, kHitMask);
    for (int32_t i = 0; i < count; ++i) {
      if (ClearAvatar(block, hits->contacts[i].avatar)) {
        break;
      }
    }
  }
  scene::sceneObjHitUnlock(hits);
}
DETIP_NATIVE(sub_8234BD58, entityAvatarPinataHouseBlock_meDestroyAllHitContacts);

namespace {

// A timer counted down by the avatar's time step and held at 0 (the fsel the original inlines; a NaN stays). True once
// it is 0.
bool CountDown(avatarInst_s* block, float* timer) {
  const float left = *timer - block->_timer.secs;
  const float held = std::max(left, 0.0f);
  *timer = held;
  return held == 0.0f;
}

// A float's bits are not 0 (the original tests the word before counting a timer down).
bool IsSet(const float* timer) {
  uint32_t bits;
  std::memcpy(&bits, timer, sizeof(bits));
  return bits != 0;
}

// Mode 1: the block turned towards its angle (wrapped into one turn) at its turn rate; once it faces it, mode 0.
void TickTurning(avatarInst_s* block) {
  if (IsClient()) {
    return;
  }
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(block, &pyr);
  const float yaw = pyr.y;
  const float turns = HouseBlockOf(block)->angle * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns));
  const float target = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPiDouble);
  if (yaw == target) {
    entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeInit);
    return;
  }
  pyr.y = ml::mlAngleMoveTowards(yaw, target, kTurnRate, block->_timer.secs);
  avatar::avatarRotSetPYR(block, &pyr);
  avatar::avatarMtxBuild(block);
}

// The building animation timer counted down (while it runs); a new building animation starts each time it runs out.
void TickAnimationTimer(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  if (!IsSet(&part->animationTimer)) {
    return;
  }
  if (CountDown(block, &part->animationTimer)) {
    entityAvatarPinataHouseBlock_meStartAnimation(block);
  }
}

// Mode 5, building: the build timer counted down; when it is done the host waits for the house's bundles (mode 8).
// A timer whose bits are 0 is not counted and does not finish by itself (it counts as done).
void TickBuilding(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  bool built = part->buildCompleteTimer == 0.0f;
  if (!built && IsSet(&part->buildCompleteTimer)) {
    built = CountDown(block, &part->buildCompleteTimer);
  }
  if (built && !IsClient()) {
    entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeWaitingForBundle);
    entityAvatarPinataHouseBlockNetSyncSendMode(block);
  }
  TickAnimationTimer(block);
}

// The host moving the block on once its door animation (mode 3 or 4) has run: into `next`, the door then `doorOpen`.
void FinishDoor(avatarInst_s* block, uint32_t next, uint32_t doorOpen) {
  if (IsClient() || avatar::avatarAnimIsStreamAtEnd(block, 0u) == 0) {
    return;
  }
  entityAvatarPinataHouseBlockSetMode(block, next);
  entityAvatarPinataHouseBlockNetSyncSendMode(block);
  HouseBlockOf(block)->doorOpen = doorOpen;
}

// The dummy house set at the block's interact position on the floor, turned as the block plus the stats' yaw.
void FollowBlock(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  const Stats* stats = HouseBlockStats(block);
  ml::mlRot_s pyr;
  ml::mlVec pos;
  float radius;
  avatar::avatarRotGetPYR(block, &pyr);
  support::supportPinataAvatarGetInteractPosAndRadius(block, &pos, &radius, 1u);
  avatarInst_s* dummy = part->dummyHouse;
  pos.y = 0.0f;
  pyr.y += stats->yaw;
  if (dummy != nullptr) {
    avatar::avatarPosSet(dummy, &pos);
    avatar::avatarRotSetPYR(part->dummyHouse, &pyr);
    avatar::avatarMtxBuild(part->dummyHouse);
  }
}

}  // namespace

// entityAvatarPinataHouseBlock_meInstTick(block): whether the juice's owner lets the block be built (a block that
// cannot loses its dummy house); the counter shows the build time left; the dummy house appears once the house's
// bundles are in. Then its mode: turning into place, the door closing itself after a while (host), the door
// animations running out (host), building, the bundles of the finished house, the explosion when asked (host) and the
// block removed once it has blown up. The dummy house follows the block, and it ticks as a pinata avatar.
void entityAvatarPinataHouseBlock_meInstTick(avatarInst_s* block) {
  static char16_t counterText[kCounterTextChars];  // the shared buffer (0x83E9F4B0)
  Block* part = HouseBlockOf(block);
  const uint32_t onBuildFloor = IsBuildOwner(JuiceOwner(block)) ? 1u : 0u;
  part->onBuildFloor = onBuildFloor;
  if (onBuildFloor == 0) {
    entityAvatarPinataHouseBlock_meRemoveDummyPinataHouse(block);
  }
  gl::glModelTexOverrideUpdate(part->counterOverride, block->_timer.secs);
  const int32_t secondsLeft = fpu::ConvertToInt32TowardZero(part->buildCompleteTimer);
  gl::glStringUnicodePrintf(counterText, kCounterTextChars, kCounterFormat, secondsLeft);
  ui::XuiTextElementSetText(&CounterOf(part->counter)->count, counterText);
  if (part->waitingForHouseBundleLoaded != 0 && asset::assetDbPackageManagerIsUnitLoaded(&part->loadUnit.unit) != 0) {
    entityAvatarPinataHouseBlock_meCreateDummyPinataHouse(block);
    part->waitingForHouseBundleLoaded = 0;
  }
  switch (part->mode) {
    case kHouseBlockModeInitRotate:
      TickTurning(block);
      break;
    case kHouseBlockModeWaitingForBuilder:
      if (!IsClient() && IsSet(&part->overrideAutoCloseTimer)) {
        if (CountDown(block, &part->overrideAutoCloseTimer) && part->doorOpen != 0) {
          entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeCloseDoor);
          entityAvatarPinataHouseBlockNetSyncSendMode(block);
        }
      }
      break;
    case kHouseBlockModeOpenDoor:
      FinishDoor(block, kHouseBlockModeWaitingForBuilder, 1u);
      break;
    case kHouseBlockModeCloseDoor:
      FinishDoor(block, kHouseBlockModeWaitingForExplode, 0u);
      break;
    case kHouseBlockModeBuilding:
      TickBuilding(block);
      break;
    case kHouseBlockModeWaitingForBundle:
      if (asset::assetDbPackageManagerIsUnitLoaded(&part->loadUnit.unit) != 0) {
        entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeFinished);
      }
      break;
    case kHouseBlockModeWaitingForExplode:
      if (!IsClient() && part->explode != 0) {
        entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeGone);
        entityAvatarPinataHouseBlockNetSyncSendMode(block);
      }
      break;
    case kHouseBlockModeGone:
      if (avatar::avatarAnimIsStreamAtEnd(block, 0u) != 0) {
        scene::sceneAvatarRemoveInstX(block);
      }
      break;
    default:
      break;
  }
  if (part->dummyHouse.get() != nullptr) {
    FollowBlock(block);
  }
  pinataavatar::pinataavatarInstTick(block);
}
DETIP_NATIVE(sub_82349E18, entityAvatarPinataHouseBlock_meInstTick);

namespace {

// The local user's session key, -1 without a member of the live user group.
uint32_t LocalSessionKeyRaw() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupGetMember(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, 0u);
}

// The camera of the scene's shown cursor (its partner's when it has one). Retail quirk: without a scene or its pinata
// workspace the original reads the cursor at guest address 0 or 2300; natively there is no camera then.
cursor::cursorCamera_s* PlayerCamera(app::appScene_s* scene) {
  cursor::cursorInst_s* shown = nullptr;
  if (scene != nullptr && scene->game.get() != nullptr) {
    shown = scene->game->cursorTargets.cursorShown;
  }
  if (shown == nullptr) {
    return nullptr;
  }
  if (cursor::cursorInstGetHasPartner(shown) != 0) {
    shown = cursor::cursorInstGetPartnerCursor(shown);
  }
  return cursor::cursorInstGetCamera(shown);
}

// The ground under the block dug out to its interact radius plus its shape's dig radius and, on the host, its mould
// pressed in (the block set on the ground first).
void DigOutGround(avatarInst_s* block, diggablesurface::diggablesurfaceInst_s* surface) {
  ml::mlVec pos;
  float radius;
  avatar::avatarPosGet(block, &pos);
  pos.y = 0.0f;
  avatar::avatarPosSet(block, &pos);
  avatar::avatarMtxBuild(block);
  support::supportPinataAvatarGetInteractPosAndRadius(block, &pos, &radius, 1u);
  const Stats* shapeStats = JuiceStats(block);
  // The dig radius goes through a 64 bit integer, of which the low word is taken as unsigned. Retail quirk: the
  // original reads the block's build time word as the float a home's soil skirt radius is (the same place), and
  // without stats reads it at guest address 840.
  const float digRadius = shapeStats != nullptr ? std::bit_cast<float>(shapeStats->buildingTime) : 0.0f;
  const uint32_t whole = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(digRadius));
  const float reach = static_cast<float>(whole) + radius;
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &pos, reach, 0.0f, 0.0f, 3u, 1u, 0u, 0u, 1u, 1u);
  if (IsClient()) {
    return;
  }
  const db::dbModel_s* model = block->_model.model;
  if (model == nullptr) {
    return;
  }
  const auto* mold = static_cast<const db::dbMoldGeometry_s*>(model->runtime->unit19.get());
  if (mold != nullptr) {
    diggablesurface::diggablesurfaceInstApplyMoldGeometry(surface, mold, &block->_mtx.basis, block, 0u);
  }
}

}  // namespace

// entityAvatarPinataHouseBlock_mePutDownHouseBlock(block): the block put down in its garden: the ground under it dug
// out (when its juice leads to a garden with a diggable surface), everything in its place cleared away, and a camera
// in mode 1 eased back to its resting distance and height (its view told too).
void entityAvatarPinataHouseBlock_mePutDownHouseBlock(avatarInst_s* block) {
  cursor::cursorCamera_s* camera = PlayerCamera(block->scene);
  pinatajuice::pinatajuiceInst_s* juice = Juice(block);
  if (juice == nullptr || juice->garden.get() == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(juice->garden);
  if (surface != nullptr) {
    DigOutGround(block, surface);
  }
  entityAvatarPinataHouseBlock_meDestroyAllHitContacts(block, block->scene, HouseBlockOf(block)->dummyHouse);
  if (camera == nullptr || cursor::cursorCameraGetMode(camera) != 1) {
    return;
  }
  // The original tests the addresses of the two rest values against 0, which they never are.
  const float distance = *cursor::cursorCameraGetDistanceRest(camera);
  *cursor::cursorCameraGetDistance(camera) = distance;
  *cursor::cursorCameraGetViewDistance(camera) = distance;
  const float height = *cursor::cursorCameraGetHeightRest(camera);
  *cursor::cursorCameraGetHeight(camera) = height;
  *cursor::cursorCameraGetViewHeight(camera) = height;
}
DETIP_NATIVE(sub_8234BFB0, entityAvatarPinataHouseBlock_mePutDownHouseBlock);

namespace {

// Message 44: the block set into the scene: the entrance told, the model's switches set, its cylinder from every
// volume, the block put on the ground with its pivot at its interact position and its matrix rebuilt. For the player in
// slot 4 a block on a build floor raises the cursor's camera by the block's height (the old height kept). A client
// shows the building and finished switches as they are.
void OnSetScene(avatarInst_s* block, SceneMsg* msg) {
  Block* part = HouseBlockOf(block);
  support::supportPinataEntranceOnSceneInsert(&part->entrance, msg->scene);
  entityAvatarPinataHouseBlock_meSetSwitches(block);
  avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(block, 0xFFFFFFFFu);
  ml::mlVec pos;
  ml::mlVec interact;
  float radius;
  avatar::avatarPosGet(block, &pos);
  pos.y = 0.0f;
  avatar::avatarPosSet(block, &pos);
  avatar::avatarMtxBuild(block);
  support::supportPinataAvatarGetInteractPosAndRadius(block, &interact, &radius, 1u);
  const float pivotX = pos.x - interact.x;
  const float pivotZ = pos.z - interact.z;
  block->pivot = {pivotX, 0.0f, pivotZ};
  block->_mtx.isValid = 0;
  avatar::avatarMtxBuild(block);
  const int8_t key = static_cast<int8_t>(LocalSessionKeyRaw());
  const uint8_t* keys = garden::gardenMainGetPlayerKeys();
  uint32_t slot = 0;
  while (slot < kPlayerSlots && static_cast<int8_t>(keys[slot]) != key) {
    ++slot;
  }
  cursor::cursorCamera_s* camera = PlayerCamera(msg->scene);
  if (slot == kPlayerSlotHouseCamera && part->onBuildFloor != 0 && camera != nullptr) {
    const float height = block->_extent.animatedCylinder.above - block->_extent.animatedCylinder.below;
    const float scale = block->scale.y;
    const float current = *cursor::cursorCameraGetHeightTarget(camera);
    *cursor::cursorCameraGetHeightSaved(camera) = current;
    *cursor::cursorCameraGetHeightTarget(camera) = current + scale * height;
    cursor::cursorCamera_s* raised = PlayerCamera(msg->scene);
    const float heightTarget = *cursor::cursorCameraGetHeightTarget(raised);
    const float distanceTarget = *cursor::cursorCameraGetDistanceTarget(raised);
    *cursor::cursorCameraGetHeight(raised) = heightTarget;
    *cursor::cursorCameraGetDistance(raised) = distanceTarget;
    part->cameraRaised = 1;
  }
  if (!IsClient()) {
    return;
  }
  if (part->animStarted != 0) {
    avatar::avatarModelSetSwitchState(block, kSwitchBuilding, 0u);
  }
  if (part->completed != 0) {
    avatar::avatarModelSetSwitchState(block, kSwitchRoof, 0u);
    avatar::avatarModelSetSwitchState(block, kSwitchBuilding, 1u);
  }
}

// Message 160 about the block itself: a block in its garden that was neither finished, blown up nor ending with its
// scene is replaced by one that blows up at once, in smoke.
void ReplaceRemovedBlock(avatarInst_s* block) {
  Block* part = HouseBlockOf(block);
  pinatajuice::pinatajuiceInst_s* juice = Juice(block);
  if (juice == nullptr || juice->owner != 0 || part->completed != 0 || part->explode != 0 || part->sceneEnding != 0) {
    return;
  }
  ml::mlVec pos;
  ml::mlRot_s pyr;
  avatar::avatarPosGet(block, &pos);
  avatar::avatarRotGetPYR(block, &pyr);
  avatarInst_s* replacement = spawn::spawn_supportPinataCreateGeneralEx(block->scene, &pos, &pyr, block->_pinata.tag, block, 0u, 1.0f, 1.0f);
  HouseBlockOf(replacement)->explode = 1;
  entityAvatarPinataHouseBlockSetMode(replacement, kHouseBlockModeWaitingForExplode);
  ml::mlVec smokeAt;  // the original reuses the rotation's room
  avatar::avatarPosGet(block, &smokeAt);
  entityAvatarPinataHouseBlock_meSpawnSmoke(block, part->fxExplodeAid, &smokeAt);
}

// Message 356: the block approved: the finished roof shown, its placing ability taken away, 60 hit points; the display
// refreshed in a scene, and the session told when hosting.
void Approve(avatarInst_s* block) {
  avatar::avatarModelSetSwitchState(block, kSwitchRoof, 0u);
  avatar::avatarModelSetSwitchState(block, kSwitchBuilding, 1u);
  support::supportPinataMsg_Send_AbilityModify(block, kAbilityPlace, 0u);
  HouseBlockOf(block)->approved = 1;
  avatar_support::PinataAvatarOf(block)->impact.hitPoints = kApprovedHitPoints;
  if (block->scene.get() != nullptr) {
    ui::uiGameAvatarRefreshDisplay(block);
  }
  if (IsHosting()) {
    entityAvatarPinataHouseBlockNetSyncSendApproved(block);
  }
}

// Message 455, a shake on the host: a finished and approved block blows up for shakes of kind 1 to 6 and 8 once the
// house's bundles are in; an unfinished one passes the shake on to the garden's builder.
void OnShake(avatarInst_s* block, ImpactMsg* msg) {
  if (IsClient()) {
    return;
  }
  Block* part = HouseBlockOf(block);
  if (part->completed == 0) {
    garden::gardenMain_s* garden = block->scene->game->garden;
    auto* builder = reinterpret_cast<obj::objInst_s*>(garden::gardenMainGetBuilderController(garden)->get());
    builder->func->message(builder, &msg->head);
    return;
  }
  if (part->approved == 0) {
    return;
  }
  const int32_t kind = static_cast<int32_t>(msg->kind);
  if (kind <= 0 || (kind > 6 && kind != 8)) {
    return;
  }
  if (asset::assetDbPackageManagerIsUnitLoaded(&part->loadUnit.unit) != 0) {
    entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeGone);
    entityAvatarPinataHouseBlockNetSyncSendMode(block);
  }
}

// supportPinataMsg_Send_CanBePlaced (82588AF0) as the block sends it: 479 to the dummy house with the scene, the
// placing message's notify and blockers and an ignore list. The native support function types the scene and the two
// lists as words, which cannot hold host pointers, so the message is built here as that function builds it. Returns
// whether it can be placed; the two answers go to first and second.
uint32_t SendCanBePlaced(avatarInst_s* target, app::appScene_s* scene, uint32_t* first, uint32_t* second, uint32_t notify, ds::dsList2_s* blockers, const ds::dsList2_s* ignore) {
  CanBePlacedMsg msg{};
  obj::objMsgInit(&msg.head, kMsgCanBePlaced);
  msg.scene = scene;
  msg.notify = notify;
  msg.placed = 1;
  msg.placedA = 1;
  msg.blocked = 0;
  msg.placedB = 0;
  msg.blockers = blockers;
  msg.ignore = ignore;
  msg.unknown_24 = 0;
  SendMsg(target, &msg.head);
  *first = msg.placedA;
  const uint32_t placeable = msg.placed;
  *second = msg.placedB;
  return placeable;
}

// Whether the builder has still to begin on the block.
bool WaitsForBuilder(const Block* part) {
  return part->completed == 0 && (part->mode == kHouseBlockModeWaitingForBuilder || part->mode == kHouseBlockModeOpenDoor || part->mode == kHouseBlockModeCloseDoor);
}

}  // namespace

// entityAvatarPinataHouseBlock_meInstMessage(block, msg): an avatar removed leaves the queue, the entrance hears every
// message; then the block's own: the scene, its live messages (the mode, the approval), its dummy house or itself
// removed, the house's bundles, the scene ending, hiding the dummy house, the juice's owner putting it down, the door,
// building, the explosion, putting it down, its occupant, the approval, its entrance and queue, shakes and the placing
// check. All but the placing check's refusals end in the pinata avatar's handler.
uint32_t entityAvatarPinataHouseBlock_meInstMessage(avatarInst_s* block, obj::objMsg_s* msg) {
  Block* part = HouseBlockOf(block);
  if (msg->id == kMsgAvatarRemoved) {
    avatarInst_s* avatar = reinterpret_cast<AvatarMsg*>(msg)->avatar;
    auto* end = reinterpret_cast<support::supportPinataQueueEntry_s*>(part->queue.top.get());
    for (auto* entry = reinterpret_cast<support::supportPinataQueueEntry_s*>(part->queue.base.get()); entry < end; ++entry) {
      if (entry->avatar.get() == avatar) {
        ds::dsList2RemoveBlock(&part->queue, entry);
        break;
      }
    }
  }
  support::supportPinataEntranceMessage(&part->entrance, msg);
  auto* words = reinterpret_cast<WordsMsg*>(msg);
  switch (msg->id) {
    case kMsgSetScene:
      OnSetScene(block, reinterpret_cast<SceneMsg*>(msg));
      break;
    case kMsgLive: {
      auto* live = reinterpret_cast<LiveMsg*>(msg);
      if (live->id == kLiveMode) {
        uint8_t* buffer = UnpackLiveMsg(live->msg, live->offset);
        uint32_t mode = 0;
        platform::online::netPackInstCompressFrom(platform::online::netPackPinataHouseBlockGetModePack(), buffer, &mode, 0u, kGameIdBits);
        entityAvatarPinataHouseBlockSetMode(block, mode);
        ReleaseDataBuffer(buffer);
      } else if (live->id == kLiveApprove) {
        obj::objMsg_s approve{};
        obj::objMsgInit(&approve, kMsgApprove);
        SendMsg(block, &approve);
      }
      break;
    }
    case kMsgAvatarRemoved: {
      avatarInst_s* avatar = reinterpret_cast<AvatarMsg*>(msg)->avatar;
      if (avatar == part->dummyHouse.get()) {
        part->dummyHouse = nullptr;
      } else if (avatar == block) {
        ReplaceRemovedBlock(block);
      }
      break;
    }
    case kMsgBeginLoad:
      entityAvatarPinataHouseBlock_meLoadHouseBundles(block, 0u);
      part->waitingForHouseBundleLoaded = 1;
      break;
    case kMsgSceneEnd:
      support::supportPinataEntranceOnSceneEnd(&part->entrance);
      if (part->cameraRaised != 0) {
        cursor::cursorCamera_s* camera = PlayerCamera(block->scene);
        if (camera != nullptr) {  // the original reads a camera at a guest address without one
          *cursor::cursorCameraGetHeightTarget(camera) = *cursor::cursorCameraGetHeightSaved(camera);
          *cursor::cursorCameraGetHeightSaved(camera) = 0.0f;
        }
        part->cameraRaised = 0;
      }
      part->sceneEnding = 1;
      break;
    case kMsgSceneInsertDone:
      entityAvatarPinataHouseBlock_meLoadHouseBundles(block, 1u);
      break;
    case kMsgScenePostLoaded:
      // Native only: the builder forgets a mod's site in a garden played without the mod.
      if (block->_pinata.tag >= tags::kFirstModTag && WaitsForBuilder(part) && block->scene.get() != nullptr) {
        scenecontrol::entitySceneControlPinataBuilderCallBack(block->scene->game->garden, block);
      }
      break;
    case kMsgHide: {
      avatarInst_s* dummy = part->dummyHouse;
      pinataobj::pinataobjAffectAStar(dummy, 0u);
      avatar::avatarDrawRemoveFromLists(part->dummyHouse, 0u);
      part->dummyHouse->_hit.hitMask = 0;
      part->dummyHouse->_deflect.surfaceMask = 0;
      break;
    }
    case kMsgJuiceChanged: {
      const int32_t owner = support::supportPinataMsg_Send_GetOwner(block);
      app::appScene_s* scene = block->scene;
      if ((owner == static_cast<int32_t>(kOwnerGarden) || owner == static_cast<int32_t>(kOwnerGardenToo)) && words->word04 == 0 && scene != nullptr) {
        const uint32_t result = pinataavatar::_pinataavatarMessageHandler(block, msg);
        entityAvatarPinataHouseBlock_mePutDownHouseBlock(block);
        support::supportPinataEntranceOnSceneInsert(&part->entrance, scene);
        // The original returns what the entrance's insert leaves in r3; natively the handler's answer.
        return result;
      }
      break;
    }
    case kMsgOpenDoor:
      if (part->doorOpen == 0 && part->mode != kHouseBlockModeOpenDoor) {
        entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeOpenDoor);
        if (IsHosting()) {
          entityAvatarPinataHouseBlockNetSyncSendMode(block);
        }
      }
      words->word08 = 1;
      break;
    case kMsgDoorState:
      reinterpret_cast<support::supportPinataMsgGetIsOpen_s*>(msg)->open = part->doorOpen;
      break;
    case kMsgCloseDoor:
      if (part->doorOpen != 0 && part->mode != kHouseBlockModeCloseDoor) {
        entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeCloseDoor);
      }
      words->word04 = 1;
      break;
    case kMsgStartBuilding:
      if (!IsClient()) {
        entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeBuilding);
        entityAvatarPinataHouseBlockNetSyncSendMode(block);
      }
      break;
    case kMsgExplode:
      part->explode = 1;
      entityAvatarPinataHouseBlockSetMode(block, kHouseBlockModeWaitingForExplode);
      break;
    case kMsgPutDown: {
      pinatajuice::pinatajuiceInst_s* juice = Juice(block);
      if (juice != nullptr && juice->owner == 0) {
        entityAvatarPinataHouseBlock_mePutDownHouseBlock(block);
      }
      break;
    }
    case kMsgOccupy:
      if (part->occupied == 0) {
        part->occupied = 1;
        reinterpret_cast<support::supportPinataMsgHomeTakeIn_s*>(msg)->answer = 1;
      }
      break;
    case kMsgVacate:
      if (part->occupied != 0) {
        part->occupied = 0;
        reinterpret_cast<support::supportPinataMsgHomeCheckOut_s*>(msg)->hadBed = 1;
      }
      break;
    case kMsgIsVacant:
      reinterpret_cast<support::supportPinataMsgCheckVacancies_s*>(msg)->answer = part->occupied == 0 ? 1u : 0u;
      break;
    case kMsgApprove:
      Approve(block);
      break;
    case kMsgIsApproved:
      words->word04 = part->approved;
      break;
    case kMsgGetEntrance:
      reinterpret_cast<ReplyMsg<support::supportPinataEntrance_s>*>(msg)->reply = &part->entrance;
      break;
    case kMsgGetQueue:
      reinterpret_cast<ReplyMsg<ds::dsList2_s>*>(msg)->reply = &part->queue;
      break;
    case kMsgShake:
      OnShake(block, reinterpret_cast<ImpactMsg*>(msg));
      break;
    case kMsgCanBePlaced: {
      auto* placing = reinterpret_cast<CanBePlacedMsg*>(msg);
      if (placing->placed == 0) {
        break;
      }
      avatarInst_s* dummy = part->dummyHouse;
      if (part->waitingForHouseBundleLoaded != 0 || dummy == nullptr) {
        placing->blocked = 1;
        placing->placed = 0;
        // The original returns what the entrance's handler left in r3, which natively returns nothing.
        return 0;
      }
      const uint32_t pathAllows = support::supportPinataAvatarPathHandleCanBePlacedMsg(block, msg, dummy);
      uint32_t placeAllows = 1;
      if (part->dummyHouse->scene.get() != nullptr) {
        pinatajuice::pinatajuiceInst_s* juice = Juice(block);
        uint32_t second = 0;
        uint32_t first = 0;
        app::appScene_s* scene = block->scene;
        const uint32_t affected = juice != nullptr ? juice->isAffectingAStar : 0u;
        pinataobj::pinataobjAffectAStar(block, 0u);
        ds::dsList2_s ignore{};
        ds::dsList2ConstructX(&ignore, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 1, 0);
        const Ptr<avatarInst_s> self = block;
        ds::dsList2InsertAndSetBlock(&ignore, &self);
        placeAllows = SendCanBePlaced(part->dummyHouse, scene, &first, &second, placing->notify, placing->blockers, &ignore);
        ds::dsList2Destruct(&ignore);
        if (affected != 0) {
          pinataobj::pinataobjAffectAStar(block, 1u);
        }
      }
      if (pathAllows != 0 && placeAllows != 0) {
        break;
      }
      placing->placed = 0;
      placing->placedA = 0;
      placing->blocked = 1;
      // The original returns what its last call left in r3; natively the path check's answer.
      return pathAllows;
    }
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(block, msg);
}
DETIP_NATIVE(sub_8234A240, entityAvatarPinataHouseBlock_meInstMessage);

}  // namespace detip::native::entity
