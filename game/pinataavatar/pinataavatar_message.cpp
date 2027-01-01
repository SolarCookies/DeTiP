// pinataavatar_message, native: a pinata avatar's messages: its message handler, what happens when it is put into a
// scene (its path object, A star occupancy, targets, drink sources and the ground moulded under it) and the animation
// sync its message asks for.
//
// The live message case (124) hands each message of the avatar's copy on the other box to the module that owns it.
// Those modules type the message as live::liveMsg_s or platform::online::liveMsg_s (two names of the same received
// message until the live layer has one), so it is passed on through a cast.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/anim/anim.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif_watermeter/bif_watermeter_netsync.h"
#include "game/app/app_access.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_region_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_gates.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/pinataavatar/pinataavatar_pending.h"
#include "game/pinataavatar/pinataavatar_support.h"
#include "game/pinataobj/pinataobj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/scene/scene_types.h"
#include "game/asset/asset.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::pinataavatar {

namespace {

constexpr float kKeepTween = 0.5f;      // 0x820CC70C: an anim table entry's tween time meaning "the requested one"
constexpr char kDefaultAnim[] = "default";  // 0x82115BCC

// The owners whose avatars keep the A star and the ground as they are.
constexpr int32_t kOwnerPlayer = 1;
constexpr int32_t kOwnerShop = 11;
constexpr int32_t kOwnerTwelve = 12;
constexpr int32_t kOwnerCrate = 15;

// The juice's properties: 0x8 the ground is not moulded on insertion (and the avatar counts as held when moved),
// 0x100 set for a changed property.
constexpr uint32_t kPropNoMould = 0x8;
constexpr uint32_t kPropChanged = 0x100;

// The juice's owner once it is placed, and the drop flags (the word the juice keeps at +804): 0x1 dropped, 0x2 forced.
constexpr int32_t kJuiceOwnerPlaced = 8;
constexpr uint32_t kDropped = 0x1;
constexpr uint32_t kDropForced = 0x2;

// The path object a pinata avatar registers: static, or moving when its owner keeps the A star, with the node list
// callbacks of the scene when its stats ask for an occupancy model.
constexpr uint32_t kPathKindStatic = 1;
constexpr uint32_t kPathKindMoving = 9;
constexpr uint32_t kPathObjectKept = 0x40;

// The ground the brushes level.
constexpr uint32_t kBrushFlatten = 3;
constexpr uint32_t kGrassMode = 3;
constexpr uint32_t kGrassMask = 2;
constexpr uint32_t kClassPinataBg = 23;

// Tag classes and tags the handler tells apart.
constexpr int32_t kClassHome = 18;
constexpr int32_t kClassGateKeeper = 13;
constexpr int32_t kClassRolling = 27;
constexpr int32_t kClassPlayer = 2;
constexpr int32_t kTrampleFirst = 390;  // the tags the ruffians trample (390 to 393)
constexpr int32_t kTrampleLast = 393;
constexpr int32_t kTagNeverDeflected = 402;
constexpr int32_t kCalloutInstantDestruction = 104;
constexpr uint16_t kAnimEventDeflectChanged = 50;
constexpr int32_t kImpactFight = 7;
constexpr uint32_t kGameIdBits = 21;
constexpr uint32_t kPackSweetColour = 0x1D0;  // the pinata packs' colour pack (0x83DBE370 + 464)
constexpr uint32_t kDefaultDeflectPriority = 100;

// The messages it handles.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgDeflected = 19;
constexpr uint32_t kMsgModelChanged = 37;
constexpr uint32_t kMsgInserted = 44;
constexpr uint32_t kMsgGetStatsAid = 48;
constexpr uint32_t kMsgAnimSync = 52;
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarMoved = 160;
constexpr uint32_t kMsgRemoved = 167;
constexpr uint32_t kMsgPropertyChanged = 189;
constexpr uint32_t kMsgPlaced = 260;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgDropped = 279;
constexpr uint32_t kMsgPartitionMoved = 319;
constexpr uint32_t kMsgThrown = 321;
constexpr uint32_t kMsgGetHitPoints = 349;
constexpr uint32_t kMsgImpact = 455;
constexpr uint32_t kMsgGetMovePosRot = 459;
constexpr uint32_t kMsgProjectileHit = 467;
constexpr uint32_t kMsgGetOutOfMyWay = 573;
constexpr uint32_t kMsgGetTargetGroup = 622;
constexpr uint32_t kMsgIgnoredNotice = 513;  // to every avatar on the ignore list
constexpr uint32_t kMsgHide = 368;           // the hide flag from the live game

// The live messages (pinataavatarMsgLive_s.liveId) the handler hands on.
constexpr uint16_t kLiveWaterLevel = 163;
constexpr uint16_t kLiveExplode = 178;
constexpr uint16_t kLiveFenceRequest = 188;
constexpr uint16_t kLiveFenceSwing = 189;
constexpr uint16_t kLiveMoneyCollectRequest = 190;
constexpr uint16_t kLiveMoneyCollect = 191;
constexpr uint16_t kLiveInstantDestruction = 193;
constexpr uint16_t kLiveGolfShot = 201;
constexpr uint16_t kLiveHitPoints = 202;
constexpr uint16_t kLiveSellability = 207;
constexpr uint16_t kLiveForcePositionAndLand = 213;
constexpr uint16_t kLiveCrateAvatarPacked = 215;
constexpr uint16_t kLiveCrateUnmarked = 217;
constexpr uint16_t kLiveHide = 227;
constexpr uint16_t kLiveNetCorrect = 228;
constexpr uint16_t kLiveHideFlag = 229;
constexpr uint16_t kLiveExtraValues = 238;
constexpr uint16_t kLiveSweetColour = 239;
constexpr uint16_t kLiveImpactSfx = 241;
constexpr uint16_t kLiveFlick = 247;

// 124: a live message of the avatar's copy on the other box (as pinataactorMsgLive_s).
struct pinataavatarMsgLive_s {
  obj::objMsg_s head;
  Ptr<live::liveMsg_s> msg;
  uint32_t offset;  // the bit the message's data starts at
  const void* sender;  // the address of the box that sent it
  uint16_t liveId;  // gameLiveMessageId
  uint8_t unknown_12[2];
};

// 48: the aid of the avatar's stats asset, answered at +8.
struct pinataavatarMsgStatsAid_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint8_t aid[obj::kAidSize];
};

// 52: the anim table entry to sync to, the stream and the cycle to start at (as actor_body_anim.cpp sends it).
struct pinataavatarMsgAnimSync_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<const anim::animTableEntry_s> entry;
  uint32_t stream;
  float cycle;
};

// 459: the carried avatar's move query (as cursorMarkerMove sends it): the avatar, the move's five arguments, the
// answer.
struct pinataavatarMsgGetMovePosRot_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  Ptr<void> args[5];
  uint32_t result;
};

// The move query the class keeps at +0xC0 (pinataavatar_class.cpp).
using MoveFunc = uint32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, ml::mlVec* outPos, const ml::mlRot_s* rot, ml::mlRot_s* outRot, uint32_t keep);

const live::liveMsg_s* LiveOf(const pinataavatarMsgLive_s* live) {
  return live->msg;
}

platform::online::liveMsg_s* OnlineOf(const pinataavatarMsgLive_s* live) {
  return reinterpret_cast<platform::online::liveMsg_s*>(live->msg.get());
}

// The live message's data unpacked into the static receive buffer, which is returned.
uint8_t* UnpackLiveMsg(const pinataavatarMsgLive_s* live) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(live->msg.get()), nullptr, buffer, nullptr, live->offset);
  return buffer;
}

// Whether the owner of the avatar keeps the ground and the A star as they are.
bool OwnerKeepsGround(int32_t owner) {
  return owner == kOwnerPlayer || owner == kOwnerShop || owner == kOwnerTwelve || owner == kOwnerCrate;
}

// The carrier's id half word the juice keeps at +2972 of the avatar (pickup.pickedUpBy.id): set while it is carried.
bool Carried(const pinatajuice::pinatajuiceInst_s* juice) {
  uint16_t half = 0;
  std::memcpy(&half, &juice->pickup.pickedUpBy.id, sizeof(half));
  return half != 0;
}

// The juice's drop flags (+804 of the juice, the speech events' last word).
uint32_t& DropFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

// The garden's diggable surface the avatar's scene has (the pinata workspace's garden, its scene's first background,
// a pinatabg), null when there is none.
diggablesurface::diggablesurfaceInst_s* GardenSurface(const avatar::avatarInst_s* avatar) {
  const app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  const garden::gardenMain_s* garden = scene->game->garden;
  if (garden == nullptr) {
    return nullptr;
  }
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden->scene);
  if (background == nullptr || background->objectInstance.defId != kClassPinataBg) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace

// pinataavatar_meMoldGeometryApply(avatar, apply): unless the avatar's owner is a player, a shop, owner 12 or a crate,
// the garden's ground moulded to the avatar's mould geometry (apply), or flattened under it: dug flat and its grass
// cleared in its cylinder's radius, here and on the other boxes.
void pinataavatar_meMoldGeometryApply(avatar::avatarInst_s* avatar, int32_t apply) {
  if (OwnerKeepsGround(support::supportPinataMsg_Send_GetOwner(avatar))) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(avatar);
  // The model's mould geometry (its runtime's +20 unit).
  const db::dbModel_s* model = surface != nullptr ? static_cast<const db::dbModel_s*>(avatar->_model.model) : nullptr;
  const auto* mould = model != nullptr ? static_cast<const db::dbMoldGeometry_s*>(static_cast<void*>(model->runtime->unit19)) : nullptr;
  if (mould == nullptr) {
    return;
  }
  if (apply != 0) {
    avatar::avatarMtxBuild(avatar);
    diggablesurface::diggablesurfaceInstApplyMoldGeometry(surface, mould, &avatar->_mtx.basis, avatar, 0);
    return;
  }
  const avatar::avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;
  const float radius = std::fabs(cylinder.radius * avatar->scale.z);
  const float x = cylinder.base.x;
  const float z = cylinder.base.z;
  const ml::mlVec pos = {x, cylinder.base.y, z};
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &pos, radius, 0.0f, 0.0f, kBrushFlatten, 0, 0, 0, 1, 1);
  diggablesurface::meApplyGrassBrush(surface, x, z, radius, kGrassMode, kGrassMask, 1, 0);
  diggablesurface::meApplyGrassRemoteBrush(x, z, radius, kGrassMode, kGrassMask, 1);
  surface->tagCountCacheInvalid = 1;
}
DETIP_NATIVE(sub_82514ED0, pinataavatar_meMoldGeometryApply);

// pinataavatarInstRunInsertionStuff(avatar): the avatar put into its scene: its vertex path, its path object registered
// when it may occupy the A star (static, or moving when its owner keeps the A star), the juice told, the A star
// affected, its targets added, its drink sources made, and the ground moulded under it unless its juice says not to.
void pinataavatarInstRunInsertionStuff(avatar::avatarInst_s* avatar) {
  pinataavatarInst_s* part = PartOf(avatar);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  const stats::statsCommon_s* stats = StatsOf(juice);
  bool affectAStar = juice != nullptr ? juice->dontAffectAStarUponInsert == 0 : true;
  pinataavatarSetupVertexPath(avatar);
  const int32_t owner = support::supportPinataMsg_Send_GetOwner(avatar);
  if (owner == kOwnerPlayer || owner == kOwnerShop || owner == kOwnerCrate) {
    affectAStar = false;
  }
  scene::scenePathObject_s* pathObject = nullptr;
  if (part->canHaveAStarOccupancy != 0 || (stats != nullptr && stats->hasPathObjectButNoAStarOccupancy != 0)) {
    // Retail quirk: an avatar that may occupy the A star without stats reads them from address 0; natively it
    // registers with no occupancy settings.
    const auto word = [stats](int32_t stats::statsCommon_s::* member) { return stats != nullptr ? static_cast<uint32_t>(stats->*member) : 0u; };
    const bool releases = word(&stats::statsCommon_s::canConstrainAStarFreeSpace) != 0;
    const scene::scenePathObjectCallback preRelease = releases ? scene::sceneMainPinataAStarPathObjectNodeListPreRelease : nullptr;
    const scene::scenePathObjectCallback postRelease = releases ? scene::sceneMainPinataAStarPathObjectNodeListUpdated : nullptr;
    pathObject = avatar::avatarPathObjectRegister(avatar, affectAStar ? kPathKindStatic : kPathKindMoving, 0, 1, word(&stats::statsCommon_s::aStarOccupancyModel), stats != nullptr ? stats->aStarVolumeMask : 0u, word(&stats::statsCommon_s::aStarRepresentation), preRelease, postRelease);
    if (word(&stats::statsCommon_s::hasPathObjectButNoAStarOccupancy) != 0) {
      pinataAvatarAdjustOccupancy(avatar, 0, word(&stats::statsCommon_s::canConstrainAStarFreeSpace));
    }
  }
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstOnSceneInsert(juice);
  }
  if (affectAStar) {
    pinataobj::pinataobjAffectAStar(avatar, 1);
  }
  if (pathObject != nullptr) {
    pathObject->flags |= kPathObjectKept;
  }
  support::supportPinataTargetHandle_s* group = TargetGroupOf(avatar);
  if (*group == nullptr) {
    support::supportPinataTargetAddAll(avatar->scene, avatar, 0, group);
  }
  support::supportPinataAvatarDrinkGenerateDrinkSources(avatar);
  // Retail quirk: without a juice the properties are read from address 460; natively the ground is moulded then.
  if (juice == nullptr || (juice->props & kPropNoMould) == 0) {
    pinataavatar_meMoldGeometryApply(avatar, 1);
  }
}
DETIP_NATIVE(sub_82514CE8, pinataavatarInstRunInsertionStuff);

// pinataavatar_meAnimSync(avatar, msg): the avatar's animation set to the entry its anim table has for the message's
// entry's label, or its default: the entry's stream params with its event table, the message's start cycle, and the
// entry's tween time, or the message entry's own when the found one says 0.5 and the two differ.
void pinataavatar_meAnimSync(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  anim::animTable_s* table = avatar->_anim.table;
  if (table == nullptr) {
    return;
  }
  const auto* sync = reinterpret_cast<const pinataavatarMsgAnimSync_s*>(msg);
  const anim::animTableEntry_s* anim = sync->entry;
  const anim::animTableEntry_s* entry = anim::animTableFindEntry(table, anim->label);
  if (entry == nullptr) {
    entry = anim::animTableFindEntry(table, kDefaultAnim);
    if (entry == nullptr) {
      return;
    }
  }
  anim::animMixerStreamParams_s params;
  anim::animTableEntryInitialiseStreamParams(table, anim, &params, 0, 0);
  std::memcpy(params.eventTableAid, entry->eventTableName, sizeof(params.eventTableAid));
  params.dataPtr = entry;
  params.startCycle = sync->cycle;
  params.tweenTime = entry->tweenTime;
  const float requested = anim->tweenTime;
  const float tween = entry->tweenTime;
  if (!(requested == tween) && tween == kKeepTween) {
    params.tweenTime = requested;
  }
  avatar::avatarAnimSetAnim(avatar, sync->stream, &params, entry->animName);
}
DETIP_NATIVE(sub_825150F0, pinataavatar_meAnimSync);

namespace {

// 124: the live messages by their id, each handed to its module; others go to the avatar's own handler. Void handlers
// answer 0.
uint32_t HandleLiveMessage(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  const auto* live = reinterpret_cast<const pinataavatarMsgLive_s*>(msg);
  const uint32_t offset = live->offset;
  switch (live->liveId) {
    case kLiveWaterLevel:
      bif::bifWatermeterNetSyncHandleWaterLevel(avatar, OnlineOf(live), offset);
      return 0;
    case kLiveExplode:
      support::supportPinataImpactNetSyncHandleExplode(avatar, live->msg, offset);
      return 0;
    case kLiveFenceRequest:
      entity::entityAvatarPinataFenceNetSyncHandleRequest(avatar, OnlineOf(live), offset);
      return 0;
    case kLiveFenceSwing:
      entity::entityAvatarPinataFenceNetSyncHandleSwing(avatar, OnlineOf(live), offset);
      return 0;
    case kLiveMoneyCollectRequest:
      // The original also passes the message's third word, which the handler does not read.
      entity::entityAvatarPinataMoneyNetSyncHandleCollectRequest(avatar, OnlineOf(live), offset);
      return 0;
    case kLiveMoneyCollect:
      entity::entityAvatarPinataMoneyNetSyncHandleCollect(avatar, OnlineOf(live), offset);
      return 0;
    case kLiveInstantDestruction:
      pinataavatarNetSyncHandleImpactInstantDestruction(avatar, LiveOf(live), offset);
      return 0;
    case kLiveGolfShot: {
      auto* sweet = static_cast<support::supportPinataAvatarSweet_s*>(support::supportPinataMsg_Send_GetSweetData(avatar));
      if (sweet == nullptr) {
        return 0;
      }
      support::supportPinataAvatarSweetNetSyncHandleGolfShot(avatar, sweet, live->msg, offset);
      return 0;
    }
    case kLiveHitPoints: {
      const uint32_t source = support::supportPinataImpactNetSyncHandleHitPoints(avatar, live->msg, offset);
      pinataavatarImpactSetHitPointsFromLive(avatar, source, -1.0f);
      return 0;
    }
    case kLiveSellability:
      pinataavatarNetSyncHandleModifySellabilityBasedOnFoodSource(avatar, LiveOf(live), offset);
      return 0;
    case kLiveForcePositionAndLand:
      DropFlags(JuiceOf(avatar)) |= kDropForced;
      support::supportPinataAvatarNetSyncHandleForcePositionAndLand(avatar, LiveOf(live), offset);
      return 0;
    case kLiveCrateAvatarPacked:
      return entity::entityAvatarPinataCrateNetSyncHandleAvatarPacked(avatar, OnlineOf(live), offset);
    case kLiveCrateUnmarked:
      return entity::entityAvatarPinataCrateNetSyncHandleUnmarked(avatar, OnlineOf(live), offset);
    case kLiveHide:
      support::supportPinataAvatarHideHandleMessage(avatar, LiveOf(live), offset);
      return 0;
    case kLiveNetCorrect:
      entity::scenecontrol::entitySceneControlPinataNetCorrectHandleAvatarMsg(avatar, live->msg, offset);
      return 0;
    case kLiveHideFlag: {
      // The hide flag unpacked and handed to the avatar as message 368.
      uint8_t* buffer = UnpackLiveMsg(live);
      uint32_t hide = 0;
      net::netPackPinataCompressBoolFrom(buffer, &hide, kGameIdBits);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      support::supportPinataMsgWord_s notice;
      obj::objMsgInit(&notice.head, kMsgHide);
      notice.value = hide;
      return SendMsg(avatar, &notice.head);
    }
    case kLiveExtraValues:
      return pinatajuice::pinatajuiceNetSyncHandleExtraValues(JuiceOf(avatar), live->msg, offset);
    case kLiveSweetColour: {
      // The sweet's colour unpacked and applied (while the avatar is in a scene).
      if (support::supportPinataMsg_Send_GetSweetData(avatar) == nullptr) {
        return 0;
      }
      auto* sweet = static_cast<support::supportPinataAvatarSweet_s*>(support::supportPinataMsg_Send_GetSweetData(avatar));
      if (avatar->scene == nullptr) {
        return 0;
      }
      uint8_t* buffer = UnpackLiveMsg(live);
      uint32_t colour = 0;
      net::netPackInstCompressFrom(net::netPackPinataGetPack(kPackSweetColour), buffer, &colour, 0, kGameIdBits);
      sweet->golfPar = static_cast<uint8_t>(colour);
      support::supportPinataAvatarSweetApplyColour(avatar, sweet);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveImpactSfx:
      support::supportPinataImpactNetSyncHandleImpactSfx(avatar, live->msg, offset);
      return 0;
    case kLiveFlick: {
      auto* sweet = static_cast<support::supportPinataAvatarSweet_s*>(support::supportPinataMsg_Send_GetSweetData(avatar));
      if (sweet == nullptr) {
        return 0;
      }
      support::supportPinataAvatarSweetNetSyncHandleFlick(avatar, sweet, live->msg, offset);
      return 0;
    }
    default:
      return avatar::_avatarMessageHandler(avatar, msg);
  }
}

// 11: an animation event 50 (the avatar's hits changed) told to every avatar on its deflect ignore list (513). Retail
// quirk: an empty slot is only removed when the list's first block is null, which it never is while walking it.
void TellIgnoredAvatars(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  const auto* event = reinterpret_cast<const avatar::avatarAnimEventMsg_s*>(msg);
  if (event->event->eventId != kAnimEventDeflectChanged) {
    return;
  }
  ds::dsList_s* list = avatar->_deflect.ignoreList;
  if (list == nullptr) {
    return;
  }
  uint8_t* first = list->base;
  const uint8_t* end = list->top;
  support::supportPinataMsgEmpty_s notice;
  obj::objMsgInit(&notice.head, kMsgIgnoredNotice);
  for (uint8_t* entry = first; entry < end; entry += list->blockSize) {
    avatar::avatarInst_s* other = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
    if (other != nullptr) {
      SendMsg(other, &notice.head);
    } else if (first == nullptr) {
      ds::dsListRemoveBlockQuick(list, entry);
      entry -= list->blockSize;
    }
  }
}

// 19: another avatar broke through this one: the ruffians' trampled tags are trampled, tag 402 is left alone,
// anything else destroys this avatar at once (its callout run, and the host tells the other boxes).
void BreakThrough(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  const auto* deflected = reinterpret_cast<const avatar::avatarMsgDeflected_s*>(msg);
  avatar::avatarInst_s* other = deflected->other;
  if (support::supportPinataAvatarCanBreakThroughObstruction(other, avatar) == 0) {
    return;
  }
  const ml::mlVec* pos = &deflected->normal;  // +20, the hit's normal, passed as the impact's position
  const int32_t tag = other->_pinata.tag;
  if (tag >= kTrampleFirst) {
    if (!(tag > kTrampleLast)) {
      entity::scenecontrol::entitySceneControlPinataRuffiansGetTrampleAvatar(other, avatar);
      return;
    }
    if (tag == kTagNeverDeflected) {
      return;
    }
  }
  support::supportPinataMsg_Send_ImpactInstantDestruction(avatar, other, pos);
  avatar::avatarCalloutExec(&avatar->_callout, kCalloutInstantDestruction, nullptr, nullptr, avatar, avatar);
  if (live::liveSessionInstIsHosting(0) != 0) {
    pinataavatarNetSyncSendImpactInstantDestruction(other, avatar, pos);
  }
}

// 160: the avatar moved; the ground is moulded under it when its juice asks for that (unless a rolling avatar's stats
// say not to), or when it is held and not carried.
void MouldAfterMove(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  if (reinterpret_cast<const pinataavatarMsgAvatar_s*>(msg)->avatar != avatar) {
    return;
  }
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice != nullptr && juice->isAffectingDiggableSurface != 0) {
    if (static_cast<int32_t>(avatar->_pinata.tagClass) == kClassRolling) {
      // Retail quirk: without stats the flag is read from address 856; natively it is taken as clear.
      const stats::statsCommon_s* stats = StatsOf(juice);
      if (stats != nullptr && stats::StatsAs<stats::statsAvatarProp_s>(stats)->isGardenJunk != 0) {
        return;
      }
    }
    pinataavatar_meMoldGeometryApply(avatar, 0);
    return;
  }
  if ((juice->props & kPropNoMould) == 0 || Carried(juice)) {
    return;
  }
  pinataavatar_meMoldGeometryApply(avatar, 0);
}

// 573: a player asking a gate keeper (with gate stats) to get out of its way: the keeper's gate opens in the player's
// mind and the answer is 1.
void OpenGate(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  auto* ask = reinterpret_cast<support::supportPinataMsgGetOutOfMyWay_s*>(msg);
  ask->moved = 0;
  if (static_cast<int32_t>(avatar->_pinata.tagClass) != kClassGateKeeper) {
    return;
  }
  // Retail quirk: without stats the flags below are read from addresses 844 and 1648; natively they are clear.
  const stats::statsCommon_s* stats = StatsOf(JuiceOf(avatar));
  if (stats == nullptr || stats::StatsAs<stats::statsAvatarFence_s>(stats)->isAGate == 0) {
    return;
  }
  avatar::avatarInst_s* asking = ask->actor;
  if (asking == nullptr || static_cast<int32_t>(asking->_pinata.tagClass) != kClassPlayer) {
    return;
  }
  const stats::statsCommon_s* askingStats = StatsOf(JuiceOf(asking));
  if (askingStats == nullptr || stats::StatsAs<stats::statsActorHelper_s>(askingStats)->canPathThroughGates == 0) {
    return;
  }
  // The player's mind (its actor part's +0x96C).
  const actor::actorInst_s* actorPart = entity::avatar_support::AvatarPartOf<actor::actorInst_s>(asking);
  auto* mind = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(actorPart->mind.get());
  entity::entityMindPinataAnimal_meSetGateToOpenOrClose(mind, avatar, 0);
  ask->moved = 1;
}

}  // namespace

// _pinataavatarMessageHandler(avatar, msg): the pinata avatar's messages, after its juice's handler saw them: hits,
// deflection, model changes, insertion into a scene, stats, anim sync, the live messages, moves, removal, property
// changes, placing, picking up and dropping (the ground moulded), the partition, throwing, impacts, move queries and
// gates; most are then handed to the avatar's own handler, whose answer is returned.
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  pinataavatarInst_s* part = PartOf(avatar);
  if (JuiceOf(avatar) != nullptr) {
    pinatajuice::pinatajuiceInstMessageHandler(JuiceOf(avatar), msg);
  }
  auto* words = reinterpret_cast<pinataavatarMsgWords_s*>(msg);
  switch (msg->id) {
    case kMsgAnimEvent:
      TellIgnoredAvatars(avatar, msg);
      break;
    case kMsgDeflected:
      BreakThrough(avatar, msg);
      break;
    case kMsgModelChanged: {
      avatar->_hit.hitMask = 0;
      avatar::avatarHit_meInitialiseHits(avatar);
      avatar::avatarExtentReset(avatar);
      avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, 0xFFFFFFFFu);
      part->juice.modelVersionId = pinatajuice::pinatajuiceSetModelVersion(avatar::avatarModelGetDbModelAid(avatar));
      pinataavatarSetupVertexPath(avatar);
      break;
    }
    case kMsgInserted: {
      const uint32_t handled = avatar::_avatarMessageHandler(avatar, msg);
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      // Retail quirk: the properties are read before the juice is tested; natively a missing juice is tested first.
      if (juice == nullptr || (juice->props & kPropNoMould) == 0 || juice->owner != kJuiceOwnerPlaced) {
        pinataavatarInstRunInsertionStuff(avatar);
        return 0;
      }
      support::supportPinataTargetHandle_s* group = TargetGroupOf(avatar);
      if (static_cast<int32_t>(avatar->_pinata.tagClass) != kClassHome || *group != nullptr) {
        return handled;
      }
      support::supportPinataTargetAddAll(avatar->scene, avatar, 0, group);
      return 0;
    }
    case kMsgGetStatsAid: {
      char name[stats::kAidTextSize * 2 + 32];
      stats::statsCommonGetStatsAidFromTag(avatar->_pinata.tag, name);
      asset::statsCommonGetStatsAidFromTag(name, reinterpret_cast<pinataavatarMsgStatsAid_s*>(msg)->aid);
      break;
    }
    case kMsgAnimSync:
      pinataavatar_meAnimSync(avatar, msg);
      break;
    case kMsgLive:
      return HandleLiveMessage(avatar, msg);
    case kMsgAvatarMoved:
      MouldAfterMove(avatar, msg);
      break;
    case kMsgRemoved: {
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      if (juice != nullptr && juice->isAffectingAStar != 0) {
        pinataobj::pinataobjAffectAStar(avatar, 0);
      }
      support::supportPinataTargetRemoveAll(&avatar->scene->game->targets, TargetGroupOf(avatar));
      break;
    }
    case kMsgPropertyChanged: {
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(reinterpret_cast<pinataavatarMsgAvatar_s*>(msg)->avatar);
      const uint32_t flags = juice->props;
      const uint32_t changed = flags | kPropChanged;
      if (changed == flags) {
        break;
      }
      juice->props = changed;
      if (live::liveSessionInstIsHosting(0) == 0) {
        break;
      }
      avatar::avatarInst_s* owner = juice->avatar;
      if (owner->scene == nullptr) {
        break;
      }
      pinatajuice::pinatajuiceNetSyncSendProperty(owner, changed);
      break;
    }
    case kMsgPlaced:
      if (words->arg[0] == 0) {
        pinataavatar_meMoldGeometryApply(avatar, 1);
        if (avatar->_deflect.priority != kDefaultDeflectPriority) {
          support::supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(avatar);
          avatar->_deflect.priority = kDefaultDeflectPriority;
        }
      }
      break;
    case kMsgPickedUp: {
      if (avatar->scene == nullptr && JuiceOf(avatar) != nullptr) {
        JuiceOf(avatar)->dontAffectAStarUponInsert = 1;
      }
      pinataavatar_meMoldGeometryApply(avatar, 0);
      DropFlags(JuiceOf(avatar)) &= ~(kDropped | kDropForced);
      break;
    }
    case kMsgDropped:
      pinataavatar_meMoldGeometryApply(avatar, 1);
      DropFlags(JuiceOf(avatar)) |= kDropped;
      break;
    case kMsgPartitionMoved:
      if (reinterpret_cast<pinataavatarMsgAvatar_s*>(msg)->avatar == avatar) {
        avatar::avatarPartitionUpdateOccupancy(avatar, 1);
      }
      break;
    case kMsgThrown:
      if (reinterpret_cast<pinataavatarMsgAvatar_s*>(msg)->avatar == avatar) {
        const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
        if (juice != nullptr && juice->isAffectingDiggableSurface != 0) {
          pinataavatar_meMoldGeometryApply(avatar, 0);
        }
        support::supportPinataAvatarDrinkDisableDrinkSources(avatar);
      }
      break;
    case kMsgGetHitPoints: {
      uint8_t points = static_cast<uint8_t>(part->impact.hitPoints);
      std::memcpy(&words->arg[0], &points, sizeof(points));
      break;
    }
    case kMsgImpact: {
      const auto* impact = reinterpret_cast<const support::supportPinataMsgImpact_s*>(msg);
      pinataavatarImpactHandleImpact(avatar, &part->impact, static_cast<int32_t>(impact->c), impact->flag, impact->cursor);
      break;
    }
    case kMsgGetMovePosRot: {
      auto* query = reinterpret_cast<pinataavatarMsgGetMovePosRot_s*>(msg);
      if (avatar->scene != nullptr) {
        // The original calls the class's +0xC0 slot with the message's six words; the first is the receiver's address
        // (cursorMarkerMove sends it to the avatar it names), so the receiver is passed.
        const auto* funcs = reinterpret_cast<const pinataavatarFunc_s*>(avatar->objectInstance.func.get());
        const auto move = reinterpret_cast<MoveFunc>(reinterpret_cast<void (*)()>(static_cast<pinataavatarExtraFunc>(funcs->extra)));
        const uint32_t keep = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(query->args[4].get()));
        query->result = move(avatar, static_cast<const ml::mlVec*>(query->args[0].get()), static_cast<ml::mlVec*>(query->args[1].get()), static_cast<const ml::mlRot_s*>(query->args[2].get()), static_cast<ml::mlRot_s*>(query->args[3].get()), keep);
      } else {
        query->result = 0;
      }
      break;
    }
    case kMsgProjectileHit: {
      const auto* hit = reinterpret_cast<const support::supportPinataMsgProjectileHit_s*>(msg);
      if (hit->damages != 0 && hit->target == avatar) {
        pinataavatarImpactHandleImpact(avatar, &part->impact, kImpactFight, -1, nullptr);
      }
      break;
    }
    case kMsgGetOutOfMyWay:
      OpenGate(avatar, msg);
      break;
    case kMsgGetTargetGroup:
      reinterpret_cast<support::supportPinataMsgPointer_s*>(msg)->pointer = TargetGroupOf(avatar)->get();
      return 0;
    default:
      break;
  }
  return avatar::_avatarMessageHandler(avatar, msg);
}
DETIP_NATIVE(sub_82513A08, _pinataavatarMessageHandler);

}  // namespace detip::native::pinataavatar
